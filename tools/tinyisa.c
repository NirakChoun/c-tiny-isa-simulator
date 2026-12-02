#include "tinyisa/execute.h"
#include "tinyisa/program.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

enum {
    CLI_OK = 0,
    CLI_USAGE = 2,
    CLI_LOAD = 3,
    CLI_EXECUTION = 4,
    CLI_OUTPUT = 5
};

static void usage(FILE *stream)
{
    fputs("Usage: tinyisa [--max-steps N] [--] FILE\n"
          "       tinyisa --help\n", stream);
}

static int usage_error(const char *message)
{
    fprintf(stderr, "ERROR %s\n", message);
    usage(stderr);
    return CLI_USAGE;
}

/* Strict unsigned decimal conversion; reject overflow before arithmetic. */
static bool parse_limit(const char *text, uint64_t *limit)
{
    uint64_t value = 0;
    if (*text == '\0') {
        return false;
    }
    for (; *text != '\0'; ++text) {
        if (*text < '0' || *text > '9') {
            return false;
        }
        const uint64_t digit = (uint64_t)(*text - '0');
        if (value > (UINT64_MAX - digit) / UINT64_C(10)) {
            return false;
        }
        value = value * UINT64_C(10) + digit;
    }
    if (value == 0u) {
        return false;
    }
    *limit = value;
    return true;
}

static int finish_output(int status)
{
    if (fflush(stdout) == EOF || ferror(stdout)) {
        fputs("ERROR output\n", stderr);
        return CLI_OUTPUT;
    }
    return status;
}

static void print_state(const isa_machine *machine)
{
    puts("STATE (omitted words are zero)");
    for (size_t i = 0; i < ISA_REGISTER_COUNT; ++i) {
        if (machine->registers[i] != 0u) {
            printf("R[%zu]=0x%08" PRIx32 "\n", i, machine->registers[i]);
        }
    }
    for (size_t i = 0; i < ISA_DATA_WORD_COUNT; ++i) {
        if (machine->memory[i] != 0u) {
            printf("M[%zu]=0x%08" PRIx32 "\n", i, machine->memory[i]);
        }
    }
}

static int run_file(const char *path, uint64_t limit)
{
    isa_program program = { 0 };
    const isa_load_result loaded = isa_program_load_file(&program, path);
    if (loaded.code != ISA_LOAD_OK) {
        fprintf(stderr, "ERROR load code=%s line=%zu\n",
                isa_load_code_name(loaded.code), loaded.line);
        isa_program_destroy(&program);
        return CLI_LOAD;
    }

    printf("LOADED words=%zu\n", program.length);
    isa_machine machine = program.initial_state;
    const isa_run_result run = isa_run_program(&machine, program.words,
                                               program.length, limit);
    isa_program_destroy(&program);
    int status = CLI_OK;
    if (run.execution.code == ISA_EXEC_OK) {
        printf("HALTED steps=%" PRIu64 " pc=%" PRIu32 "\n", run.steps, machine.pc);
    } else {
        fprintf(stderr, "ERROR execution code=%s decode=%s steps=%" PRIu64
                " pc=%" PRIu32 "\n", isa_exec_code_name(run.execution.code),
                isa_status_name(run.execution.decode_status), run.steps, machine.pc);
        status = CLI_EXECUTION;
    }
    print_state(&machine);
    return finish_output(status);
}

int main(int argc, char *argv[])
{
    if (argc == 2 && strcmp(argv[1], "--help") == 0) {
        usage(stdout);
        return finish_output(CLI_OK);
    }

    int arg = 1;
    uint64_t limit = UINT64_C(100000);
    if (arg < argc && strcmp(argv[arg], "--max-steps") == 0) {
        ++arg;
        if (arg >= argc || !parse_limit(argv[arg], &limit)) {
            return usage_error("invalid step limit");
        }
        ++arg;
    }
    bool end_options = false;
    if (arg < argc && strcmp(argv[arg], "--") == 0) {
        ++arg;
        end_options = true;
    }
    if (arg >= argc || argc - arg != 1 || argv[arg][0] == '\0' ||
        (!end_options && argv[arg][0] == '-')) {
        return usage_error("usage");
    }
    return run_file(argv[arg], limit);
}
