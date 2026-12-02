#include "tinyisa/program.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

/* The separate fault-test build replaces only these operations. Avoid
 * redefining standard library names, which may be macros on some targets. */
#ifdef TINYISA_TEST_FAULTS
void *isa_test_realloc(void *ptr, size_t size);
int isa_test_fgetc(FILE *stream);
int isa_test_ferror(FILE *stream);
int isa_test_fclose(FILE *stream);
#define loader_realloc isa_test_realloc
#define loader_getc isa_test_fgetc
#define loader_error isa_test_ferror
#define loader_close isa_test_fclose
#else
#define loader_realloc realloc
#define loader_getc fgetc
#define loader_error ferror
#define loader_close fclose
#endif

/* At most 256 bytes per physical line, excluding the newline. */
enum { MAX_LINE = 256, INITIAL_CAPACITY = 16 };

static isa_load_result result(isa_load_code code, size_t line)
{
    return (isa_load_result){ .code = code, .line = line };
}

void isa_program_destroy(isa_program *program)
{
    if (program != NULL) {
        free(program->words);
        *program = (isa_program){ 0 };
    }
}

static isa_load_code append_word(isa_program *program, uint32_t word)
{
    if (program->length == ISA_MAX_PROGRAM_WORDS) {
        return ISA_LOAD_TOO_LARGE;
    }
    if (program->length == program->capacity) {
        const size_t max_words = ISA_MAX_PROGRAM_WORDS;
        size_t capacity = program->capacity;
        if (capacity == 0u) {
            capacity = INITIAL_CAPACITY;
        } else if (capacity > max_words / 2u) {
            capacity = max_words;
        } else {
            capacity *= 2u;
        }
        if (capacity > SIZE_MAX / sizeof *program->words) {
            return ISA_LOAD_ALLOCATION_ERROR;
        }
        uint32_t *const grown = loader_realloc(program->words,
                                        capacity * sizeof *program->words);
        if (grown == NULL) {
            return ISA_LOAD_ALLOCATION_ERROR;
        }
        program->words = grown;
        program->capacity = capacity;
    }
    program->words[program->length++] = word;
    return ISA_LOAD_OK;
}

static bool space(char c)
{
    return c == ' ' || c == '\t' || c == '\r';
}

/* Tokenize in place, without strtok's hidden global state. */
static char *next_token(char **cursor)
{
    char *p = *cursor;
    while (space(*p)) {
        ++p;
    }
    if (*p == '\0') {
        *cursor = p;
        return NULL;
    }
    char *const token = p;
    while (*p != '\0' && !space(*p)) {
        ++p;
    }
    if (*p != '\0') {
        *p++ = '\0';
    }
    *cursor = p;
    return token;
}

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

/* Require 0x/0X and exactly eight hex digits. Reject signs and suffixes. */
static isa_load_code parse_hex(const char *token, uint32_t *value)
{
    if (token == NULL || token[0] != '0' ||
        (token[1] != 'x' && token[1] != 'X')) {
        return ISA_LOAD_SYNTAX;
    }
    const char *digits = token + 2;
    const size_t count = strlen(digits);
    if (count < 8u) {
        return ISA_LOAD_SYNTAX;
    }
    uint32_t parsed = 0u;
    for (size_t i = 0; i < count; ++i) {
        const int digit = hex_digit(digits[i]);
        if (digit < 0) {
            return ISA_LOAD_SYNTAX;
        }
        if (parsed > (UINT32_MAX - (uint32_t)digit) / 16u) {
            return ISA_LOAD_NUMBER_RANGE;
        }
        parsed = parsed * 16u + (uint32_t)digit;
    }
    if (count != 8u) {
        return ISA_LOAD_SYNTAX;
    }
    *value = parsed;
    return ISA_LOAD_OK;
}

static isa_load_code parse_index(const char *token, uint32_t *value)
{
    if (token == NULL || *token == '\0') {
        return ISA_LOAD_SYNTAX;
    }
    uint32_t parsed = 0u;
    for (const char *p = token; *p != '\0'; ++p) {
        if (*p < '0' || *p > '9') {
            return ISA_LOAD_SYNTAX;
        }
        const uint32_t digit = (uint32_t)(*p - '0');
        if (parsed > (UINT32_MAX - digit) / 10u) {
            return ISA_LOAD_NUMBER_RANGE;
        }
        parsed = parsed * 10u + digit;
    }
    *value = parsed;
    return ISA_LOAD_OK;
}

typedef struct {
    bool registers[ISA_REGISTER_COUNT];
    bool memory[ISA_DATA_WORD_COUNT];
} init_records;

static isa_load_code parse_line(isa_program *program, init_records *seen,
                                char *line)
{
    char *const comment = strchr(line, '#');
    if (comment != NULL) {
        *comment = '\0';
    }
    char *cursor = line;
    const char *const first = next_token(&cursor);
    if (first == NULL) {
        return ISA_LOAD_OK;
    }
    const bool reg = strcmp(first, "reg") == 0;
    const bool mem = strcmp(first, "mem") == 0;
    if (reg || mem) {
        if (program->length != 0u) {
            return ISA_LOAD_LATE_INIT;
        }
        const char *const index_token = next_token(&cursor);
        const char *const value_token = next_token(&cursor);
        if (next_token(&cursor) != NULL) {
            return ISA_LOAD_SYNTAX;
        }
        uint32_t index = 0u;
        uint32_t value = 0u;
        isa_load_code code = parse_index(index_token, &index);
        if (code != ISA_LOAD_OK) {
            return code;
        }
        code = parse_hex(value_token, &value);
        if (code != ISA_LOAD_OK) {
            return code;
        }
        if (index >= (reg ? ISA_REGISTER_COUNT : ISA_DATA_WORD_COUNT)) {
            return ISA_LOAD_INDEX_RANGE;
        }
        bool *const slot = reg ? &seen->registers[index] : &seen->memory[index];
        if (*slot) {
            return ISA_LOAD_DUPLICATE_INIT;
        }
        const isa_machine_result written = reg ?
            isa_machine_write_register(&program->initial_state, index, value) :
            isa_machine_write_memory(&program->initial_state, index, value);
        if (written != ISA_MACHINE_OK) {
            return ISA_LOAD_INDEX_RANGE;
        }
        *slot = true;
        return ISA_LOAD_OK;
    }
    if (next_token(&cursor) != NULL) {
        return ISA_LOAD_SYNTAX;
    }
    uint32_t word = 0u;
    const isa_load_code code = parse_hex(first, &word);
    if (code != ISA_LOAD_OK) {
        return code;
    }
    /* Syntactically valid raw words are accepted. The executor validates ISA
     * semantics when fetched, including invalid opcode and reserved fields. */
    return append_word(program, word);
}

/* The candidate is private and empty. No ownership transfer until success. */
static isa_load_result parse_stream(isa_program *candidate, FILE *stream)
{
    candidate->initial_state = (isa_machine){ .status = ISA_MACHINE_RUNNING };
    init_records seen = { 0 };
    char line[MAX_LINE + 1];
    size_t used = 0u;
    size_t number = 1u;
    if (loader_error(stream)) {
        return result(ISA_LOAD_READ_ERROR, number);
    }
    for (;;) {
        const int ch = loader_getc(stream);
        if (ch == EOF && loader_error(stream)) {
            return result(ISA_LOAD_READ_ERROR, number);
        }
        if (ch == EOF || ch == '\n') {
            line[used] = '\0';
            const isa_load_code code = parse_line(candidate, &seen, line);
            if (code != ISA_LOAD_OK) {
                return result(code, number);
            }
            if (ch == EOF) {
                break;
            }
            if (number == SIZE_MAX) {
                return result(ISA_LOAD_NUMBER_RANGE, number);
            }
            ++number;
            used = 0u;
        } else {
            if (ch == 0 || ch > 127) {
                return result(ISA_LOAD_SYNTAX, number);
            }
            if (used == MAX_LINE) {
                return result(ISA_LOAD_LINE_TOO_LONG, number);
            }
            line[used++] = (char)ch;
        }
    }
    return candidate->length == 0u ? result(ISA_LOAD_EMPTY, 0u) :
                                    result(ISA_LOAD_OK, 0u);
}

static void replace(isa_program *program, isa_program *candidate)
{
    isa_program_destroy(program);
    *program = *candidate; /* Explicit move: the candidate relinquishes ownership. */
    *candidate = (isa_program){ 0 };
}

isa_load_result isa_program_load_stream(isa_program *program, FILE *stream)
{
    if (program == NULL || stream == NULL) {
        return result(ISA_LOAD_NULL_ARGUMENT, 0u);
    }
    isa_program candidate = { 0 };
    const isa_load_result loaded = parse_stream(&candidate, stream);
    if (loaded.code == ISA_LOAD_OK) {
        replace(program, &candidate);
    }
    isa_program_destroy(&candidate);
    return loaded;
}

isa_load_result isa_program_load_file(isa_program *program, const char *path)
{
    if (program == NULL || path == NULL) {
        return result(ISA_LOAD_NULL_ARGUMENT, 0u);
    }
    FILE *const stream = fopen(path, "rb");
    if (stream == NULL) {
        return result(ISA_LOAD_OPEN_ERROR, 0u);
    }
    isa_program candidate = { 0 };
    isa_load_result loaded = parse_stream(&candidate, stream);
    if (loader_close(stream) != 0 && loaded.code == ISA_LOAD_OK) {
        loaded = result(ISA_LOAD_CLOSE_ERROR, 0u);
    }
    if (loaded.code == ISA_LOAD_OK) {
        replace(program, &candidate);
    }
    isa_program_destroy(&candidate);
    return loaded;
}

const char *isa_load_code_name(isa_load_code code)
{
    switch (code) {
    case ISA_LOAD_OK: return "OK";
    case ISA_LOAD_NULL_ARGUMENT: return "NULL_ARGUMENT";
    case ISA_LOAD_OPEN_ERROR: return "OPEN_ERROR";
    case ISA_LOAD_READ_ERROR: return "READ_ERROR";
    case ISA_LOAD_CLOSE_ERROR: return "CLOSE_ERROR";
    case ISA_LOAD_LINE_TOO_LONG: return "LINE_TOO_LONG";
    case ISA_LOAD_SYNTAX: return "SYNTAX";
    case ISA_LOAD_NUMBER_RANGE: return "NUMBER_RANGE";
    case ISA_LOAD_INDEX_RANGE: return "INDEX_RANGE";
    case ISA_LOAD_DUPLICATE_INIT: return "DUPLICATE_INIT";
    case ISA_LOAD_LATE_INIT: return "LATE_INIT";
    case ISA_LOAD_EMPTY: return "EMPTY";
    case ISA_LOAD_TOO_LARGE: return "TOO_LARGE";
    case ISA_LOAD_ALLOCATION_ERROR: return "ALLOCATION_ERROR";
    default: return "UNKNOWN_LOAD_CODE";
    }
}
