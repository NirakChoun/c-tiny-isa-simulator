#include "tinyisa/bitfield.h"

#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    const isa_bitfield_layout layout = isa_bitfield_probe();
    if (layout.compatible || layout.size_bytes <= sizeof(uint32_t)) {
        fputs("FAIL: oversized test layout must be rejected\n", stderr);
        return EXIT_FAILURE;
    }
    isa_instruction output = { 999u, 998u, 997u, 996u };
    const isa_bitfield_result result = isa_bitfield_decode(0u, &output);
    if (result.code != ISA_BITFIELD_UNSUPPORTED_LAYOUT ||
        result.decode_status != ISA_STATUS_OK) {
        fputs("FAIL: incompatible layout must be reported\n", stderr);
        return EXIT_FAILURE;
    }
    if (output.opcode != 999u || output.dst != 998u ||
        output.src != 997u || output.immediate != 996u) {
        fputs("FAIL: incompatible layout must preserve output\n", stderr);
        return EXIT_FAILURE;
    }
    if (isa_decode(0u, &output) != ISA_STATUS_OK || output.opcode != ISA_OP_HALT ||
        output.dst != 0u || output.src != 0u || output.immediate != 0u) {
        fputs("FAIL: portable decoder must remain independent\n", stderr);
        return EXIT_FAILURE;
    }
    puts("PASS: 4 unsupported-layout assertions");
    return EXIT_SUCCESS;
}
