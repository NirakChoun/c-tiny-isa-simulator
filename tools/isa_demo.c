#include "tinyisa/isa.h"

#include <inttypes.h>
#include <stdio.h>

int main(void)
{
    const isa_instruction examples[] = {
        { .opcode = ISA_OP_HALT, .dst = 0, .src = 0, .immediate = 0 },
        { .opcode = ISA_OP_LOAD, .dst = 1, .src = 0, .immediate = 7 },
        { .opcode = ISA_OP_STORE, .dst = 2, .src = 0, .immediate = 255 },
        { .opcode = ISA_OP_ADD, .dst = 3, .src = 1, .immediate = 2 },
        { .opcode = ISA_OP_MUL, .dst = 4, .src = 3, .immediate = 2 },
        { .opcode = ISA_OP_JNZ, .dst = 2, .src = 0, .immediate = 15 }
    };

    for (size_t i = 0; i < sizeof examples / sizeof examples[0]; ++i) {
        uint32_t word = 0;
        if (isa_encode(&examples[i], &word) != ISA_STATUS_OK) {
            fputs("demo: unexpected encoding error\n", stderr);
            return 1;
        }

        isa_instruction decoded = { 0 };
        if (isa_decode(word, &decoded) != ISA_STATUS_OK) {
            fputs("demo: unexpected decoding error\n", stderr);
            return 1;
        }

        printf("%-5s 0x%08" PRIx32 "  dst=%" PRIu32 " src=%" PRIu32
               " imm=%" PRIu32 "\n",
               isa_opcode_name(decoded.opcode), word,
               decoded.dst, decoded.src, decoded.immediate);
    }

    return 0;
}
