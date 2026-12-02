#include "tinyisa/isa.h"

#include <stddef.h>
/* Width masks are applied to unsigned, exactly 32-bit instruction words. */
#define OPCODE_MASK UINT32_C(0x3f)
#define REGISTER_MASK UINT32_C(0x1f)
#define IMMEDIATE_MASK UINT32_C(0xffff)

static isa_status validate(const isa_instruction *instruction)
{
    if (instruction->opcode > OPCODE_MASK ||
        instruction->dst > REGISTER_MASK ||
        instruction->src > REGISTER_MASK ||
        instruction->immediate > IMMEDIATE_MASK) {
        return ISA_STATUS_FIELD_OUT_OF_RANGE;
    }

    switch (instruction->opcode) {
    case ISA_OP_HALT:
        if (instruction->dst != 0u || instruction->src != 0u ||
            instruction->immediate != 0u) {
            return ISA_STATUS_RESERVED_FIELD;
        }
        return ISA_STATUS_OK;

    case ISA_OP_LOAD:
    case ISA_OP_STORE:
        if (instruction->src != 0u) {
            return ISA_STATUS_RESERVED_FIELD;
        }
        if (instruction->immediate >= ISA_DATA_WORD_COUNT) {
            return ISA_STATUS_MEMORY_OUT_OF_RANGE;
        }
        return ISA_STATUS_OK;

    case ISA_OP_ADD:
    case ISA_OP_MUL:
        if (instruction->immediate > REGISTER_MASK) {
            return ISA_STATUS_REGISTER_OPERAND_OUT_OF_RANGE;
        }
        return ISA_STATUS_OK;

    case ISA_OP_JNZ:
        if (instruction->src != 0u) {
            return ISA_STATUS_RESERVED_FIELD;
        }
        /* The *taken* target is checked against program length at runtime. */
        return ISA_STATUS_OK;

    default:
        return ISA_STATUS_INVALID_OPCODE;
    }
}

isa_status isa_encode(const isa_instruction *instruction, uint32_t *word)
{
    if (instruction == NULL || word == NULL) {
        return ISA_STATUS_NULL_ARGUMENT;
    }

    isa_status status = validate(instruction);
    if (status != ISA_STATUS_OK) {
        return status;
    }

    *word = (instruction->opcode << ISA_OPCODE_SHIFT) |
            (instruction->dst << ISA_DST_SHIFT) |
            (instruction->src << ISA_SRC_SHIFT) |
            instruction->immediate;
    return ISA_STATUS_OK;
}

isa_status isa_decode(uint32_t word, isa_instruction *instruction)
{
    if (instruction == NULL) {
        return ISA_STATUS_NULL_ARGUMENT;
    }

    const isa_instruction candidate = {
        .opcode = (word >> ISA_OPCODE_SHIFT) & OPCODE_MASK,
        .dst = (word >> ISA_DST_SHIFT) & REGISTER_MASK,
        .src = (word >> ISA_SRC_SHIFT) & REGISTER_MASK,
        .immediate = word & IMMEDIATE_MASK
    };

    isa_status status = validate(&candidate);
    if (status != ISA_STATUS_OK) {
        return status;
    }

    *instruction = candidate;
    return ISA_STATUS_OK;
}

const char *isa_opcode_name(uint32_t opcode)
{
    switch (opcode) {
    case ISA_OP_HALT: return "HALT";
    case ISA_OP_LOAD: return "LOAD";
    case ISA_OP_STORE: return "STORE";
    case ISA_OP_ADD: return "ADD";
    case ISA_OP_MUL: return "MUL";
    case ISA_OP_JNZ: return "JNZ";
    default: return "UNKNOWN";
    }
}

const char *isa_status_name(isa_status status)
{
    switch (status) {
    case ISA_STATUS_OK: return "OK";
    case ISA_STATUS_NULL_ARGUMENT: return "NULL_ARGUMENT";
    case ISA_STATUS_FIELD_OUT_OF_RANGE: return "FIELD_OUT_OF_RANGE";
    case ISA_STATUS_INVALID_OPCODE: return "INVALID_OPCODE";
    case ISA_STATUS_RESERVED_FIELD: return "RESERVED_FIELD";
    case ISA_STATUS_MEMORY_OUT_OF_RANGE: return "MEMORY_OUT_OF_RANGE";
    case ISA_STATUS_REGISTER_OPERAND_OUT_OF_RANGE:
        return "REGISTER_OPERAND_OUT_OF_RANGE";
    default: return "UNKNOWN_STATUS";
    }
}
