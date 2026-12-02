#include "tinyisa/execute.h"

static isa_exec_result result(isa_exec_code code, isa_status decode_status)
{
    return (isa_exec_result){ .code = code, .decode_status = decode_status };
}

static isa_exec_result fail(isa_machine *machine, isa_exec_code code,
                            isa_status decode_status)
{
    machine->status = ISA_MACHINE_ERROR;
    return result(code, decode_status);
}

/* Private handlers receive validated fields and a valid current PC.
 * Only a taken branch can fail after decoding. Validate it before mutation.
 * Each handler owns its PC update; the caller never increments PC again.
 */
static isa_exec_code execute_halt(isa_machine *machine, const isa_instruction *ins,
                                  size_t program_length)
{
    (void)ins;
    (void)program_length;
    machine->status = ISA_MACHINE_HALTED;
    return ISA_EXEC_OK;
}

static isa_exec_code execute_load(isa_machine *machine, const isa_instruction *ins,
                                 size_t program_length)
{
    (void)program_length;
    machine->registers[ins->dst] = machine->memory[ins->immediate];
    ++machine->pc;
    return ISA_EXEC_OK;
}

static isa_exec_code execute_store(isa_machine *machine, const isa_instruction *ins,
                                 size_t program_length)
{
    (void)program_length;
    machine->memory[ins->immediate] = machine->registers[ins->dst];
    ++machine->pc;
    return ISA_EXEC_OK;
}

static isa_exec_code execute_add(isa_machine *machine, const isa_instruction *ins,
                                 size_t program_length)
{
    (void)program_length;
    const uint64_t lhs = machine->registers[ins->src];
    const uint64_t rhs = machine->registers[ins->immediate];
    machine->registers[ins->dst] = (uint32_t)(lhs + rhs);
    ++machine->pc;
    return ISA_EXEC_OK;
}

static isa_exec_code execute_mul(isa_machine *machine, const isa_instruction *ins,
                                 size_t program_length)
{
    (void)program_length;
    const uint64_t lhs = machine->registers[ins->src];
    const uint64_t rhs = machine->registers[ins->immediate];
    machine->registers[ins->dst] = (uint32_t)(lhs * rhs);
    ++machine->pc;
    return ISA_EXEC_OK;
}

static isa_exec_code execute_jnz(isa_machine *machine, const isa_instruction *ins,
                                 size_t program_length)
{
    if (machine->registers[ins->dst] == 0u) {
        ++machine->pc;
        return ISA_EXEC_OK;
    }
    if (ins->immediate >= program_length) {
        return ISA_EXEC_BRANCH_OUT_OF_RANGE;
    }
    machine->pc = ins->immediate;
    return ISA_EXEC_OK;
}

typedef isa_exec_code (*instruction_handler)(isa_machine *,
                                             const isa_instruction *, size_t);

static instruction_handler const handlers[] = {
    [ISA_OP_HALT] = execute_halt,
    [ISA_OP_LOAD] = execute_load,
    [ISA_OP_STORE] = execute_store,
    [ISA_OP_ADD] = execute_add,
    [ISA_OP_MUL] = execute_mul,
    [ISA_OP_JNZ] = execute_jnz
};

static isa_exec_result validate_context(isa_machine *machine, size_t program_length)
{
    if (machine == NULL) {
        return result(ISA_EXEC_NULL_ARGUMENT, ISA_STATUS_OK);
    }
    if (machine->status != ISA_MACHINE_RUNNING) {
        return result(ISA_EXEC_NOT_RUNNING, ISA_STATUS_OK);
    }
    if (program_length == 0u || program_length > ISA_MAX_PROGRAM_WORDS) {
        return fail(machine, ISA_EXEC_INVALID_PROGRAM_LENGTH, ISA_STATUS_OK);
    }
    if (machine->pc >= program_length) {
        return fail(machine, ISA_EXEC_PC_OUT_OF_RANGE, ISA_STATUS_OK);
    }

    return result(ISA_EXEC_OK, ISA_STATUS_OK);
}

/* Only called after validating the machine, program length and current PC. */
static isa_exec_result execute_valid_word(isa_machine *machine, uint32_t word,
                                          size_t program_length)
{
    isa_instruction ins;
    const isa_status decoded = isa_decode(word, &ins);
    if (decoded != ISA_STATUS_OK) {
        return fail(machine, ISA_EXEC_INVALID_INSTRUCTION, decoded);
    }

    if (ins.opcode >= sizeof handlers / sizeof handlers[0] ||
        handlers[ins.opcode] == NULL) {
        return fail(machine, ISA_EXEC_INVALID_INSTRUCTION, ISA_STATUS_INVALID_OPCODE);
    }
    const isa_exec_code code = handlers[ins.opcode](machine, &ins, program_length);
    if (code != ISA_EXEC_OK) {
        return fail(machine, code, ISA_STATUS_OK);
    }
    return result(ISA_EXEC_OK, ISA_STATUS_OK);
}

isa_exec_result isa_execute_word(isa_machine *machine, uint32_t word,
                                 size_t program_length)
{
    const isa_exec_result checked = validate_context(machine, program_length);
    if (checked.code != ISA_EXEC_OK) {
        return checked;
    }
    return execute_valid_word(machine, word, program_length);
}

isa_run_result isa_run_program(isa_machine *machine, const uint32_t *program,
                               size_t program_length, uint64_t step_limit)
{
    isa_run_result run = { .execution = validate_context(machine, program_length) };
    if (run.execution.code != ISA_EXEC_OK) {
        return run;
    }
    if (program == NULL) {
        run.execution = fail(machine, ISA_EXEC_NULL_ARGUMENT, ISA_STATUS_OK);
        return run;
    }
    if (step_limit == 0u) {
        run.execution = fail(machine, ISA_EXEC_INVALID_STEP_LIMIT, ISA_STATUS_OK);
        return run;
    }

    while (machine->status == ISA_MACHINE_RUNNING) {
        /* Budget is checked before the next fetch. HALT counts as a step. */
        if (run.steps == step_limit) {
            run.execution = fail(machine, ISA_EXEC_STEP_LIMIT, ISA_STATUS_OK);
            break;
        }
        if (machine->pc >= program_length) {
            run.execution = fail(machine, ISA_EXEC_PC_OUT_OF_RANGE, ISA_STATUS_OK);
            break;
        }
        const uint32_t word = program[machine->pc];
        run.execution = execute_valid_word(machine, word, program_length);
        if (run.execution.code != ISA_EXEC_OK) {
            break;
        }
        ++run.steps;
    }
    return run;
}

const char *isa_exec_code_name(isa_exec_code code)
{
    switch (code) {
    case ISA_EXEC_OK: return "OK";
    case ISA_EXEC_NULL_ARGUMENT: return "NULL_ARGUMENT";
    case ISA_EXEC_NOT_RUNNING: return "NOT_RUNNING";
    case ISA_EXEC_INVALID_PROGRAM_LENGTH: return "INVALID_PROGRAM_LENGTH";
    case ISA_EXEC_PC_OUT_OF_RANGE: return "PC_OUT_OF_RANGE";
    case ISA_EXEC_INVALID_INSTRUCTION: return "INVALID_INSTRUCTION";
    case ISA_EXEC_BRANCH_OUT_OF_RANGE: return "BRANCH_OUT_OF_RANGE";
    case ISA_EXEC_INVALID_STEP_LIMIT: return "INVALID_STEP_LIMIT";
    case ISA_EXEC_STEP_LIMIT: return "STEP_LIMIT";
    default: return "UNKNOWN_EXEC_CODE";
    }
}
