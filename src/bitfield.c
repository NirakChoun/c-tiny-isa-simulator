#include "tinyisa/bitfield.h"

#include <limits.h>
#include <string.h>

/* Declaration order is a hypothesis about the host ABI, NOT an ISA rule.
 * Standard unsigned int bit-fields avoid signed-field interpretation.
 */
typedef struct {
    unsigned int immediate : 16;
    unsigned int src : 5;
    unsigned int dst : 5;
    unsigned int opcode : 6;
#ifdef TINYISA_TEST_INCOMPATIBLE_LAYOUT
    /* Only the negative-path test uses this deliberately oversized layout. */
    unsigned char extra[sizeof(uint32_t) + 1u];
#endif
} host_instruction;

#if CHAR_BIT == 8 && UINT_MAX == UINT32_MAX
/* Called only after checking object sizes. All uint32_t bit patterns are valid. */
static uint32_t object_word(const host_instruction *bits)
{
    uint32_t word = 0;
    memcpy(&word, bits, sizeof word);
    return word;
}

static bool probe_positions(void)
{
    const host_instruction zero = { 0 };
    const host_instruction ones = {
        .immediate = 0xffffu, .src = 0x1fu, .dst = 0x1fu, .opcode = 0x3fu
    };
    if (object_word(&zero) != 0u || object_word(&ones) != UINT32_MAX) {
        return false;
    }

    /* Each field contributes its independently specified one-hot positions. */
    for (unsigned int i = 0; i < 32u; ++i) {
        host_instruction bits = { 0 };
        if (i < 16u) {
            bits.immediate = 1u << i;
        } else if (i < 21u) {
            bits.src = 1u << (i - 16u);
        } else if (i < 26u) {
            bits.dst = 1u << (i - 21u);
        } else {
            bits.opcode = 1u << (i - 26u);
        }
        if (object_word(&bits) != (UINT32_C(1) << i)) {
            return false;
        }
    }
    return true;
}
#endif

isa_bitfield_layout isa_bitfield_probe(void)
{
    isa_bitfield_layout layout = {
        .size_bytes = sizeof(host_instruction),
        .alignment_bytes = alignof(host_instruction),
        .compatible = false
    };
#if CHAR_BIT == 8 && UINT_MAX == UINT32_MAX
    if (sizeof(unsigned int) == sizeof(uint32_t) &&
        sizeof(host_instruction) == sizeof(uint32_t)) {
        layout.compatible = probe_positions();
    }
#endif
    return layout;
}

isa_bitfield_result isa_bitfield_decode(uint32_t word, isa_instruction *instruction)
{
    if (instruction == NULL) {
        return (isa_bitfield_result){ ISA_BITFIELD_NULL_ARGUMENT, ISA_STATUS_OK };
    }
    if (!isa_bitfield_probe().compatible) {
        return (isa_bitfield_result){ ISA_BITFIELD_UNSUPPORTED_LAYOUT, ISA_STATUS_OK };
    }

    /* Equal sizes and the observed bit mapping were checked above. The target
     * object is live, properly aligned, and has unsigned fields only. memcpy
     * copies representation bytes, without incompatible pointer dereferences.
     */
    host_instruction bits = { 0 };
    memcpy(&bits, &word, sizeof word);
    const isa_instruction candidate = {
        .opcode = bits.opcode, .dst = bits.dst,
        .src = bits.src, .immediate = bits.immediate
    };

    /* Use the same semantic validation as the portable decoder. Re-encoding
     * also catches a disagreement in the observed representation for valid words.
     */
    uint32_t encoded = 0;
    const isa_status checked = isa_encode(&candidate, &encoded);
    if (checked != ISA_STATUS_OK) {
        return (isa_bitfield_result){ ISA_BITFIELD_INVALID_INSTRUCTION, checked };
    }
    if (encoded != word) {
        return (isa_bitfield_result){ ISA_BITFIELD_MISMATCH, ISA_STATUS_OK };
    }
    *instruction = candidate;
    return (isa_bitfield_result){ ISA_BITFIELD_OK, ISA_STATUS_OK };
}

const char *isa_bitfield_code_name(isa_bitfield_code code)
{
    switch (code) {
    case ISA_BITFIELD_OK: return "OK";
    case ISA_BITFIELD_NULL_ARGUMENT: return "NULL_ARGUMENT";
    case ISA_BITFIELD_UNSUPPORTED_LAYOUT: return "UNSUPPORTED_LAYOUT";
    case ISA_BITFIELD_INVALID_INSTRUCTION: return "INVALID_INSTRUCTION";
    case ISA_BITFIELD_MISMATCH: return "MISMATCH";
    default: return "UNKNOWN_BITFIELD_CODE";
    }
}
