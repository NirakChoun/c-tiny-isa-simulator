#include "tinyisa/program.h"

#include <stdbool.h>
#include <stdlib.h>

/* Only the dedicated test object redirects these four library functions.
 * Production program.o uses libc directly. All controls are local to this test. */
static size_t allocations;
static size_t fail_allocation;
static size_t reads;
static size_t fail_read;
static bool injected_read_error;
static bool fail_close;
static unsigned long checks;
static unsigned long failures;

void *isa_test_realloc(void *ptr, size_t size);
int isa_test_fgetc(FILE *stream);
int isa_test_ferror(FILE *stream);
int isa_test_fclose(FILE *stream);

void *isa_test_realloc(void *ptr, size_t size)
{
    ++allocations;
    if (allocations == fail_allocation) {
        return NULL;
    }
    return realloc(ptr, size);
}

int isa_test_fgetc(FILE *stream)
{
    ++reads;
    if (reads == fail_read) {
        injected_read_error = true;
        return EOF;
    }
    return fgetc(stream);
}

int isa_test_ferror(FILE *stream)
{
    return injected_read_error ? 1 : ferror(stream);
}

int isa_test_fclose(FILE *stream)
{
    const int closed = fclose(stream);
    return fail_close ? EOF : closed;
}

static void expect(bool condition, const char *message)
{
    ++checks;
    if (!condition) {
        ++failures;
        fprintf(stderr, "FAIL: %s\n", message);
    }
}

static void require_io(bool success)
{
    if (!success) {
        fputs("FAIL: test fixture I/O\n", stderr);
        exit(EXIT_FAILURE);
    }
}

static isa_load_result load_words(isa_program *program, size_t count)
{
    FILE *const stream = tmpfile();
    require_io(stream != NULL);
    for (size_t i = 0; i < count; ++i) {
        require_io(fputs("0x00000000\n", stream) >= 0);
    }
    require_io(fseek(stream, 0L, SEEK_SET) == 0);
    const isa_load_result loaded = isa_program_load_stream(program, stream);
    require_io(fclose(stream) == 0);
    return loaded;
}

static void expect_preserved(const isa_program *program, const uint32_t *original)
{
    expect(program->words == original && program->length == 9u &&
           program->capacity == 16u && program->words != NULL &&
           program->words[0] == UINT32_C(0x04200000) &&
           program->words[8] == 0u && program->initial_state.memory[0] == 3u,
           "failure preserves original program");
}

int main(void)
{
    isa_program program = { 0 };
    if (isa_program_load_file(&program, "examples/countdown.hex").code != ISA_LOAD_OK) {
        fputs("FAIL: baseline load\n", stderr);
        isa_program_destroy(&program);
        return EXIT_FAILURE;
    }
    const uint32_t *const original = program.words;
    allocations = 0u;
    fail_allocation = 1u;
    isa_load_result loaded = load_words(&program, 1u);
    expect(loaded.code == ISA_LOAD_ALLOCATION_ERROR && loaded.line == 1u,
           "initial allocation failure");
    expect_preserved(&program, original);

    allocations = 0u;
    fail_allocation = 2u;
    loaded = load_words(&program, 17u);
    expect(loaded.code == ISA_LOAD_ALLOCATION_ERROR && loaded.line == 17u,
           "growth allocation failure after 16 words");
    expect_preserved(&program, original);
    fail_allocation = 0u;

    reads = 0u;
    fail_read = 13u; /* one 11-byte word line and one byte of next line */
    loaded = load_words(&program, 2u);
    expect(loaded.code == ISA_LOAD_READ_ERROR && loaded.line == 2u,
           "read error after a successful append");
    expect_preserved(&program, original);
    fail_read = 0u;
    injected_read_error = false;

    fail_close = true;
    loaded = isa_program_load_file(&program, "examples/countdown.hex");
    expect(loaded.code == ISA_LOAD_CLOSE_ERROR && loaded.line == 0u,
           "close failure after successful parse");
    expect_preserved(&program, original);
    fail_close = false;
    loaded = load_words(&program, 17u);
    expect(loaded.code == ISA_LOAD_OK && program.length == 17u && program.capacity == 32u,
           "successful retry after faults");
    isa_program_destroy(&program);
    if (failures != 0u) {
        fprintf(stderr, "FAIL: %lu / %lu program fault assertions\n", failures, checks);
        return EXIT_FAILURE;
    }
    printf("PASS: %lu program fault assertions\n", checks);
    return EXIT_SUCCESS;
}
