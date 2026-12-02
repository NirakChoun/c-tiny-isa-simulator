#include "tinyisa/execute.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    /* Count down from 3, doubling R4 each iteration. */
    static const uint32_t program[] = {
        UINT32_C(0x04200000), UINT32_C(0x04400001),
        UINT32_C(0x04600002), UINT32_C(0x04800003),
        UINT32_C(0x10840003), UINT32_C(0x0c210002),
        UINT32_C(0x14200004), UINT32_C(0x08800004), 0u
    };
    isa_machine machine = { .memory = { 3u, UINT32_MAX, 2u, 1u } };
    const isa_run_result run = isa_run_program(&machine, program,
                                              sizeof program / sizeof program[0],
                                              15u);
    if (run.execution.code != ISA_EXEC_OK || machine.status != ISA_MACHINE_HALTED) {
        fprintf(stderr, "run demo: %s\n", isa_exec_code_name(run.execution.code));
        return EXIT_FAILURE;
    }
    printf("HALTED steps=%" PRIu64 " pc=%" PRIu32 "\n", run.steps, machine.pc);
    printf("R1=%" PRIu32 " R4=%" PRIu32 " M[4]=%" PRIu32 "\n",
           machine.registers[1], machine.registers[4], machine.memory[4]);
    return EXIT_SUCCESS;
}
