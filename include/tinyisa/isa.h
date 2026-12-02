#ifndef TINYISA_ISA_H
#define TINYISA_ISA_H

#include <stdint.h>

/* Architectural limits; instruction and data addresses are word indices. */
enum {
    ISA_REGISTER_COUNT = 32,
    ISA_DATA_WORD_COUNT = 256,
    ISA_MAX_PROGRAM_WORDS = 65536,
    ISA_OPCODE_SHIFT = 26,
    ISA_DST_SHIFT = 21,
    ISA_SRC_SHIFT = 16
};

typedef enum {
    ISA_OP_HALT = 0,
    ISA_OP_LOAD = 1,
    ISA_OP_STORE = 2,
    ISA_OP_ADD = 3,
    ISA_OP_MUL = 4,
    ISA_OP_JNZ = 5
} isa_opcode;

typedef enum {
    ISA_STATUS_OK = 0,
    ISA_STATUS_NULL_ARGUMENT,
    ISA_STATUS_FIELD_OUT_OF_RANGE,
    ISA_STATUS_INVALID_OPCODE,
    ISA_STATUS_RESERVED_FIELD,
    ISA_STATUS_MEMORY_OUT_OF_RANGE,
    ISA_STATUS_REGISTER_OPERAND_OUT_OF_RANGE
} isa_status;

/*
 * Logical fields, not an in-memory wire-format structure. uint32_t makes
 * out-of-range caller values detectable instead of silently truncating them.
 *
 *   bits 31..26: opcode       (6 bits)
 *   bits 25..21: dst          (5 bits)
 *   bits 20..16: src          (5 bits)
 *   bits 15.. 0: immediate   (16 bits)
 *
 * ADD/MUL use immediate[4:0] as a register index, not a literal value.
 * Unused fields must be zero. See docs/isa.md for full opcode semantics.
 */
typedef struct {
    uint32_t opcode;
    uint32_t dst;
    uint32_t src;
    uint32_t immediate;
} isa_instruction;

/* On failure, the output object is left unchanged. Null arguments are errors. */
isa_status isa_encode(const isa_instruction *instruction, uint32_t *word);
isa_status isa_decode(uint32_t word, isa_instruction *instruction);

/* Always return a stable string, including for unknown enum values. */
const char *isa_opcode_name(uint32_t opcode);
const char *isa_status_name(isa_status status);

#endif
