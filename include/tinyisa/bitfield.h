#ifndef TINYISA_BITFIELD_H
#define TINYISA_BITFIELD_H

#include "tinyisa/isa.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    size_t size_bytes;
    size_t alignment_bytes;
    bool compatible;
} isa_bitfield_layout;

typedef enum {
    ISA_BITFIELD_OK = 0,
    ISA_BITFIELD_NULL_ARGUMENT,
    ISA_BITFIELD_UNSUPPORTED_LAYOUT,
    ISA_BITFIELD_INVALID_INSTRUCTION,
    ISA_BITFIELD_MISMATCH
} isa_bitfield_code;

typedef struct {
    isa_bitfield_code code;
    /* Non-OK only for INVALID_INSTRUCTION. */
    isa_status decode_status;
} isa_bitfield_result;

/* Experimental host representation; not part of the architectural format. */
isa_bitfield_layout isa_bitfield_probe(void);

/* Probe the host layout before copying bytes into an unsigned bit-field object.
 * Validate the extracted fields using the canonical encoder. On failure the
 * output is unchanged. A non-null output must designate a live writable object.
 * The execution engine must continue to use isa_decode, not this experiment.
 */
isa_bitfield_result isa_bitfield_decode(uint32_t word, isa_instruction *instruction);

const char *isa_bitfield_code_name(isa_bitfield_code code);

#endif
