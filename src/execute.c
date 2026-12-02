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
static isa_exec_code execute_halt(isa_machine *machine)
{
    machine->status = ISA_MACHINE_HALTED;
    return ISA_EXEC_OK;
}

static isa_exec_code execute_load(isa_machine *machine, const isa_instruction *ins)
{
    machine->registers[ins->dst] = machine->memory[ins->immediate];
    ++machine->pc;
    return ISA_EXEC_OK;
}

static isa_exec_code execute_store(isa_machine *machine, const isa_instruction *ins)
{
    machine->memory[ins->immediate] = machine->registers[ins->dst];
    ++machine->pc;
    return ISA_EXEC_OK;
}

static isa_exec_code execute_add(isa_machine *machine, const isa_instruction *ins)
{
    const uint64_t lhs = machine->registers[ins->src];
    const uint64_t rhs = machine->registers[ins->immediate];
    machine->registers[ins->dst] = (uint32_t)(lhs + rhs);
    ++machine->pc;
    return ISA_EXEC_OK;
}

static isa_exec_code execute_mul(isa_machine *machine, const isa_instruction *ins)
{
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

isa_exec_result isa_execute_word(isa_machine *machine, uint32_t word,
                                 size_t program_length)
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

    isa_instruction ins;
    const isa_status decoded = isa_decode(word, &ins);
    if (decoded != ISA_STATUS_OK) {
        return fail(machine, ISA_EXEC_INVALID_INSTRUCTION, decoded);
    }

    isa_exec_code code;
    switch (ins.opcode) {
    case ISA_OP_HALT: code = execute_halt(machine); break;
    case ISA_OP_LOAD: code = execute_load(machine, &ins); break;
    case ISA_OP_STORE: code = execute_store(machine, &ins); break;
    case ISA_OP_ADD: code = execute_add(machine, &ins); break;
    case ISA_OP_MUL: code = execute_mul(machine, &ins); break;
    case ISA_OP_JNZ: code = execute_jnz(machine, &ins, program_length); break;
    default:
        return fail(machine, ISA_EXEC_INVALID_INSTRUCTION, ISA_STATUS_INVALID_OPCODE);
    }
    if (code != ISA_EXEC_OK) {
        return fail(machine, code, ISA_STATUS_OK);
    }
    return result(ISA_EXEC_OK, ISA_STATUS_OK);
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
    default: return "UNKNOWN_EXEC_CODE";
    }
}
