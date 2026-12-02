#include "tinyisa/program.h"
#include "tinyisa/execute.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

static unsigned long checks;
static unsigned long failures;

static void expect(bool condition, const char *message)
{
    ++checks;
    if (!condition) {
        ++failures;
        fprintf(stderr, "FAIL: %s\n", message);
    }
}

static bool same_state(const isa_machine *a, const isa_machine *b)
{
    if (a->pc != b->pc || a->status != b->status) {
        return false;
    }
    for (size_t i = 0; i < ISA_REGISTER_COUNT; ++i) {
        if (a->registers[i] != b->registers[i]) {
            return false;
        }
    }
    for (size_t i = 0; i < ISA_DATA_WORD_COUNT; ++i) {
        if (a->memory[i] != b->memory[i]) {
            return false;
        }
    }
    return true;
}

static FILE *new_stream(void)
{
    FILE *const stream = tmpfile();
    if (stream == NULL) {
        fputs("FAIL: tmpfile\n", stderr);
        exit(EXIT_FAILURE);
    }
    return stream;
}

static void require_io(bool success)
{
    if (!success) {
        fputs("FAIL: test fixture I/O\n", stderr);
        exit(EXIT_FAILURE);
    }
}

static isa_load_result load_bytes(isa_program *program, const char *text, size_t size)
{
    FILE *const stream = new_stream();
    require_io(fwrite(text, 1u, size, stream) == size);
    require_io(fseek(stream, 0L, SEEK_SET) == 0);
    const isa_load_result loaded = isa_program_load_stream(program, stream);
    /* The loader borrows the stream; the test remains responsible for closing. */
    require_io(fclose(stream) == 0);
    return loaded;
}

static isa_load_result load_text(isa_program *program, const char *text)
{
    return load_bytes(program, text, strlen(text));
}

static void test_load_and_replace(void)
{
    isa_program program = { 0 };
    const isa_load_result loaded = load_text(&program,
        "# comment\r\n\t\r\nreg 0 0XFFFFFFFF # inline\r\n"
        "reg 31 0x00000001\nmem 255 0x80000000\n"
        "\t0x040000ff\t # LOAD\n0x00000000");
    expect(loaded.code == ISA_LOAD_OK && loaded.line == 0u, "valid input loads");
    expect(program.length == 2u && program.capacity >= program.length, "length and capacity");
    const isa_machine expected = { .registers = { [0] = UINT32_MAX, [31] = 1u },
        .memory = { [255] = UINT32_C(0x80000000) }, .status = ISA_MACHINE_RUNNING };
    expect(same_state(&program.initial_state, &expected), "all initial fields correct");
    if (program.length == 2u && program.words != NULL) {
        expect(program.words[0] == UINT32_C(0x040000ff) && program.words[1] == 0u,
               "exact words and order");
        isa_machine machine = program.initial_state;
        const isa_run_result run = isa_run_program(&machine, program.words, program.length, 2u);
        expect(run.execution.code == ISA_EXEC_OK && run.steps == 2u, "loaded program runs");
        expect(machine.registers[0] == UINT32_C(0x80000000) && machine.pc == 1u &&
               machine.status == ISA_MACHINE_HALTED, "execution uses loaded initial values");
        expect(same_state(&program.initial_state, &expected), "execution preserves snapshot");
    } else {
        expect(false, "valid program storage available");
    }
    const isa_load_result replaced = load_text(&program, "0x00000000\n");
    expect(replaced.code == ISA_LOAD_OK && program.length == 1u, "successful reload replaces");
    const isa_machine zero = { .status = ISA_MACHINE_RUNNING };
    expect(same_state(&program.initial_state, &zero), "reload clears old init records");
    isa_program_destroy(&program);
    expect(program.words == NULL && program.length == 0u && program.capacity == 0u &&
           same_state(&program.initial_state, &zero), "destroy resets owner");
    isa_program_destroy(&program);
    isa_program_destroy(NULL);
    expect(program.words == NULL, "repeated destroy safe");
    expect(load_text(&program, "0x00000000").code == ISA_LOAD_OK, "destroyed owner reusable");
    isa_program_destroy(&program);
}

static void test_errors(void)
{
    static const struct {
        const char *text;
        isa_load_code code;
        size_t line;
    } cases[] = {
        { "", ISA_LOAD_EMPTY, 0u },
        { "# only a comment\n\t\n", ISA_LOAD_EMPTY, 0u },
        { "mem 0 0x00000001\n", ISA_LOAD_EMPTY, 0u },
        { "0x00000000\n\nnope\n", ISA_LOAD_SYNTAX, 3u },
        { "0x00000000 trailing", ISA_LOAD_SYNTAX, 1u },
        { "0x00000000 0x00000000", ISA_LOAD_SYNTAX, 1u },
        { "0", ISA_LOAD_SYNTAX, 1u },
        { "0x", ISA_LOAD_SYNTAX, 1u },
        { "0x0", ISA_LOAD_SYNTAX, 1u },
        { "00000000", ISA_LOAD_SYNTAX, 1u },
        { "-0x00000000", ISA_LOAD_SYNTAX, 1u },
        { "+0x00000000", ISA_LOAD_SYNTAX, 1u },
        { "0x0000000g", ISA_LOAD_SYNTAX, 1u },
        { "0x00000000u", ISA_LOAD_SYNTAX, 1u },
        { "0x000000000", ISA_LOAD_SYNTAX, 1u },
        { "0x100000000", ISA_LOAD_NUMBER_RANGE, 1u },
        { "reg", ISA_LOAD_SYNTAX, 1u },
        { "reg 0", ISA_LOAD_SYNTAX, 1u },
        { "mem 0 0x00000001 extra", ISA_LOAD_SYNTAX, 1u },
        { "reg -1 0x00000000", ISA_LOAD_SYNTAX, 1u },
        { "reg 0x1 0x00000000", ISA_LOAD_SYNTAX, 1u },
        { "reg 4294967296 0x00000000", ISA_LOAD_NUMBER_RANGE, 1u },
        { "reg 32 0x00000000", ISA_LOAD_INDEX_RANGE, 1u },
        { "mem 256 0x00000000", ISA_LOAD_INDEX_RANGE, 1u },
        { "mem 4294967295 0x00000000", ISA_LOAD_INDEX_RANGE, 1u },
        { "reg 0 0x100000000", ISA_LOAD_NUMBER_RANGE, 1u },
        { "reg 0 0x00000000\nreg 00 0x00000001", ISA_LOAD_DUPLICATE_INIT, 2u },
        { "mem 255 0x00000000\nmem 255 0x00000001", ISA_LOAD_DUPLICATE_INIT, 2u },
        { "0x00000000\nreg 0 0x00000000", ISA_LOAD_LATE_INIT, 2u },
        { "0x00000000\nmem 0 0x00000000", ISA_LOAD_LATE_INIT, 2u }
    };
    isa_program program = { 0 };
    if (load_text(&program, "reg 0 0x12345678\n0x00000000").code != ISA_LOAD_OK) {
        expect(false, "baseline loads");
        isa_program_destroy(&program);
        return;
    }
    const uint32_t *const before_words = program.words;
    const size_t before_length = program.length;
    const size_t before_capacity = program.capacity;
    const isa_machine before_state = program.initial_state;
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        const isa_load_result loaded = load_text(&program, cases[i].text);
        expect(loaded.code == cases[i].code && loaded.line == cases[i].line,
               "malformed input reports exact code and line");
        expect(program.words == before_words && program.length == before_length &&
               program.capacity == before_capacity && program.words != NULL &&
               program.words[0] == 0u && same_state(&program.initial_state, &before_state),
               "failed load preserves existing owner and snapshot");
    }
    const char nul_input[] = "0x00000000\n#\0hidden";
    const isa_load_result nul = load_bytes(&program, nul_input, sizeof nul_input - 1u);
    expect(nul.code == ISA_LOAD_SYNTAX && nul.line == 2u, "embedded NUL rejected even in comment");
    const char non_ascii[] = "#\xff\n0x00000000";
    expect(load_bytes(&program, non_ascii, sizeof non_ascii - 1u).code == ISA_LOAD_SYNTAX,
           "non-ASCII input rejected");
    char long_line[258];
    memset(long_line, ' ', sizeof long_line);
    long_line[0] = '#';
    long_line[257] = '\n';
    const isa_load_result long_result = load_bytes(&program, long_line, sizeof long_line);
    expect(long_result.code == ISA_LOAD_LINE_TOO_LONG && long_result.line == 1u,
           "overlong physical line rejected");
    expect(program.words == before_words && program.length == before_length &&
           same_state(&program.initial_state, &before_state), "binary and long-line errors preserve owner");
    expect(isa_program_load_file(&program, NULL).code == ISA_LOAD_NULL_ARGUMENT, "null path");
    expect(isa_program_load_file(NULL, "examples/countdown.hex").code == ISA_LOAD_NULL_ARGUMENT,
           "null file owner");
    expect(isa_program_load_stream(&program, NULL).code == ISA_LOAD_NULL_ARGUMENT, "null stream");
    expect(isa_program_load_stream(NULL, NULL).code == ISA_LOAD_NULL_ARGUMENT, "null stream owner");
    const isa_load_result missing = isa_program_load_file(&program, "examples/countdown.hex/no-file");
    expect(missing.code == ISA_LOAD_OPEN_ERROR && missing.line == 0u, "unopenable path");
    expect(program.words == before_words && same_state(&program.initial_state, &before_state),
           "file-open and argument errors preserve owner");
    expect(strcmp(isa_load_code_name(ISA_LOAD_LINE_TOO_LONG), "LINE_TOO_LONG") == 0,
           "stable loader diagnostic name");
    expect(strcmp(isa_load_code_name((isa_load_code)999), "UNKNOWN_LOAD_CODE") == 0,
           "unknown loader diagnostic name");
    isa_program_destroy(&program);
}

static void test_growth(void)
{
    isa_program program = { 0 };
    FILE *const stream = new_stream();
    /* 256-byte comment, followed by the maximum program size. */
    require_io(fputc('#', stream) != EOF);
    for (size_t i = 1u; i < 256u; ++i) {
        require_io(fputc(' ', stream) != EOF);
    }
    require_io(fputc('\n', stream) != EOF);
    for (size_t i = 0u; i < ISA_MAX_PROGRAM_WORDS; ++i) {
        /* Distinct low 16 bits catch lost or reordered words during growth. */
        require_io(fprintf(stream, "0x%08lx\n", (unsigned long)i) > 0);
    }
    require_io(fseek(stream, 0L, SEEK_SET) == 0);
    const isa_load_result loaded = isa_program_load_stream(&program, stream);
    expect(loaded.code == ISA_LOAD_OK && program.length == ISA_MAX_PROGRAM_WORDS &&
           program.capacity == ISA_MAX_PROGRAM_WORDS, "maximum length and capacity");
    if (program.words != NULL && program.length == ISA_MAX_PROGRAM_WORDS) {
        for (size_t i = 0u; i < program.length; ++i) {
            expect(program.words[i] == (uint32_t)i, "growth preserves exact word order");
        }
    } else {
        expect(false, "maximum program available");
    }
    const uint32_t *const original = program.words;
    require_io(fseek(stream, 0L, SEEK_END) == 0);
    require_io(fputs("0x00000000\n", stream) >= 0);
    require_io(fseek(stream, 0L, SEEK_SET) == 0);
    const isa_load_result excess = isa_program_load_stream(&program, stream);
    expect(excess.code == ISA_LOAD_TOO_LARGE && excess.line == 65538u, "one over limit rejected");
    expect(program.words == original && program.length == ISA_MAX_PROGRAM_WORDS,
           "over-limit failure preserves old maximum program");
    require_io(fclose(stream) == 0);
    isa_program_destroy(&program);
}

static void test_file_and_runtime_errors(void)
{
    isa_program program = { 0 };
    const isa_load_result loaded = isa_program_load_file(&program, "examples/countdown.hex");
    expect(loaded.code == ISA_LOAD_OK && program.length == 9u, "example file loads");
    if (loaded.code == ISA_LOAD_OK) {
        isa_machine machine = program.initial_state;
        const isa_run_result run = isa_run_program(&machine, program.words, program.length, 15u);
        expect(run.execution.code == ISA_EXEC_OK && run.steps == 15u, "file executes exact budget");
        expect(machine.status == ISA_MACHINE_HALTED && machine.pc == 8u &&
               machine.registers[1] == 0u && machine.registers[4] == 8u && machine.memory[4] == 8u,
               "file program final state");
    }
    expect(load_text(&program, "0xfc000000").code == ISA_LOAD_OK, "raw invalid opcode loads");
    if (program.length == 1u && program.words != NULL) {
        isa_machine machine = program.initial_state;
        const isa_run_result run = isa_run_program(&machine, program.words, program.length, 1u);
        expect(run.execution.code == ISA_EXEC_INVALID_INSTRUCTION &&
               run.execution.decode_status == ISA_STATUS_INVALID_OPCODE && run.steps == 0u &&
               machine.status == ISA_MACHINE_ERROR && machine.pc == 0u,
               "invalid raw word diagnosed at execution");
    } else {
        expect(false, "raw program available");
    }
    isa_program_destroy(&program);
}

int main(void)
{
    test_load_and_replace();
    test_errors();
    test_growth();
    test_file_and_runtime_errors();
    if (failures != 0u) {
        fprintf(stderr, "FAIL: %lu / %lu program assertions\n", failures, checks);
        return EXIT_FAILURE;
    }
    printf("PASS: %lu program assertions\n", checks);
    return EXIT_SUCCESS;
}
