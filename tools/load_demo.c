#include "tinyisa/execute.h"
#include "tinyisa/program.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    isa_program program = { 0 };
    const isa_load_result loaded = isa_program_load_file(&program, "examples/countdown.hex");
    if (loaded.code != ISA_LOAD_OK) {
        fprintf(stderr, "load demo: %s line=%zu\n", isa_load_code_name(loaded.code), loaded.line);
        isa_program_destroy(&program);
        return EXIT_FAILURE;
    }
    printf("LOADED words=%zu\n", program.length);
    isa_machine machine = program.initial_state;
    const isa_run_result run = isa_run_program(&machine, program.words, program.length, 15u);
    isa_program_destroy(&program);
    if (run.execution.code != ISA_EXEC_OK || machine.status != ISA_MACHINE_HALTED) {
        fprintf(stderr, "load demo: %s\n", isa_exec_code_name(run.execution.code));
        return EXIT_FAILURE;
    }
    printf("HALTED steps=%" PRIu64 " pc=%" PRIu32 "\n", run.steps, machine.pc);
    printf("R1=%" PRIu32 " R4=%" PRIu32 " M[4]=%" PRIu32 "\n",
           machine.registers[1], machine.registers[4], machine.memory[4]);
    return EXIT_SUCCESS;
}
