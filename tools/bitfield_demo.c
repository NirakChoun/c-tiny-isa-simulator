#include "tinyisa/bitfield.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    const isa_bitfield_layout layout = isa_bitfield_probe();
    printf("BITFIELD size=%zu alignment=%zu layout=%s\n", layout.size_bytes,
           layout.alignment_bytes, layout.compatible ? "COMPATIBLE" : "UNSUPPORTED");
    if (!layout.compatible) {
        puts("SKIP: bit-field decoding; portable decoder remains authoritative");
        return EXIT_SUCCESS;
    }
    static const uint32_t words[] = {
        UINT32_C(0x00000000), UINT32_C(0x04200007), UINT32_C(0x084000ff),
        UINT32_C(0x0c610002), UINT32_C(0x10830002), UINT32_C(0x1440000f),
        UINT32_C(0xfc000000), UINT32_C(0x04200100)
    };
    for (size_t i = 0; i < sizeof words / sizeof words[0]; ++i) {
        isa_instruction portable = { 0 };
        isa_instruction bits = { 0 };
        const isa_status status = isa_decode(words[i], &portable);
        const isa_bitfield_result observed = isa_bitfield_decode(words[i], &bits);
        if (status == ISA_STATUS_OK && observed.code == ISA_BITFIELD_OK &&
            observed.decode_status == ISA_STATUS_OK &&
            portable.opcode == bits.opcode && portable.dst == bits.dst &&
            portable.src == bits.src && portable.immediate == bits.immediate) {
            printf("MATCH 0x%08" PRIx32 " %-5s dst=%" PRIu32 " src=%" PRIu32
                   " imm=%" PRIu32 "\n", words[i], isa_opcode_name(bits.opcode),
                   bits.dst, bits.src, bits.immediate);
        } else if (status != ISA_STATUS_OK &&
                   observed.code == ISA_BITFIELD_INVALID_INSTRUCTION &&
                   observed.decode_status == status) {
            printf("MATCH 0x%08" PRIx32 " error=%s\n", words[i], isa_status_name(status));
        } else {
            fprintf(stderr, "MISMATCH 0x%08" PRIx32 " portable=%s bitfield=%s\n",
                    words[i], isa_status_name(status), isa_bitfield_code_name(observed.code));
            return EXIT_FAILURE;
        }
    }
    return EXIT_SUCCESS;
}
