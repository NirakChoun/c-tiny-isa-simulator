#ifndef TINYISA_EXECUTE_H
#define TINYISA_EXECUTE_H

#include "tinyisa/machine.h"

#include <stddef.h>
#include <stdint.h>

typedef enum {
    ISA_EXEC_OK = 0,
    ISA_EXEC_NULL_ARGUMENT,
    ISA_EXEC_NOT_RUNNING,
    ISA_EXEC_INVALID_PROGRAM_LENGTH,
    ISA_EXEC_PC_OUT_OF_RANGE,
    ISA_EXEC_INVALID_INSTRUCTION,
    ISA_EXEC_BRANCH_OUT_OF_RANGE,
    ISA_EXEC_INVALID_STEP_LIMIT,
    ISA_EXEC_STEP_LIMIT
} isa_exec_code;

typedef struct {
    isa_exec_code code;
    /* Non-OK only when code is ISA_EXEC_INVALID_INSTRUCTION. */
    isa_status decode_status;
} isa_exec_result;

/* Execute one supplied word at the current PC, without fetching it.
 * machine must be initialized. The caller supplies the word at PC and the
 * actual program length. No program buffer is accessed by this function.
 * Success includes HALT. Execution errors set status to ERROR while preserving
 * registers, memory and PC. NULL and non-running machines are rejected without
 * changing state. A successful sequential step may leave PC == program_length.
 */
isa_exec_result isa_execute_word(isa_machine *machine, uint32_t word,
                                 size_t program_length);

typedef struct {
    isa_exec_result execution;
    uint64_t steps; /* Successful instructions, including HALT. */
} isa_run_result;

/* Execute a borrowed, read-only program starting at the current PC.
 * The initialized machine must be running. The program must point to at least
 * program_length live words, separate from machine storage. step_limit must
 * be positive. The caller retains ownership of both objects.
 * Success means HALT. Errors preserve the data and PC of the last successful
 * step; NULL machine and non-running machine are rejected without mutation.
 * No fetch occurs after HALT or once the budget is exhausted.
 */
isa_run_result isa_run_program(isa_machine *machine, const uint32_t *program,
                               size_t program_length, uint64_t step_limit);

const char *isa_exec_code_name(isa_exec_code code);

#endif
