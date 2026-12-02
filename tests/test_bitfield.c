#include "tinyisa/bitfield.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned long checks;
static unsigned long failures;

static void expect(bool condition, const char *message)
{
    ++checks;
    if (!condition) {
        ++failures;
        fprintf(stderr, "FAIL: %s\n", message);
    }
}

static bool same_fields(const isa_instruction *a, const isa_instruction *b)
{
    return a->opcode == b->opcode && a->dst == b->dst &&
           a->src == b->src && a->immediate == b->immediate;
}

static const isa_instruction sentinel = { 999u, 998u, 997u, 996u };

static void compare(uint32_t word)
{
    isa_instruction portable = sentinel;
    isa_instruction experimental = sentinel;
    const isa_status expected = isa_decode(word, &portable);
    const isa_bitfield_result observed = isa_bitfield_decode(word, &experimental);
    if (expected == ISA_STATUS_OK) {
        expect(observed.code == ISA_BITFIELD_OK &&
               observed.decode_status == ISA_STATUS_OK &&
               same_fields(&portable, &experimental), "valid word decoders agree");
    } else {
        expect(observed.code == ISA_BITFIELD_INVALID_INSTRUCTION &&
               observed.decode_status == expected &&
               same_fields(&experimental, &sentinel), "invalid word decoders agree and preserve output");
    }
}

static void test_known_words(void)
{
    static const struct {
        uint32_t word;
        isa_instruction expected;
    } cases[] = {
        { UINT32_C(0x00000000), { ISA_OP_HALT, 0u, 0u, 0u } },
        { UINT32_C(0x04200007), { ISA_OP_LOAD, 1u, 0u, 7u } },
        { UINT32_C(0x084000ff), { ISA_OP_STORE, 2u, 0u, 255u } },
        { UINT32_C(0x0c610002), { ISA_OP_ADD, 3u, 1u, 2u } },
        { UINT32_C(0x10830002), { ISA_OP_MUL, 4u, 3u, 2u } },
        { UINT32_C(0x1440000f), { ISA_OP_JNZ, 2u, 0u, 15u } },
        { UINT32_C(0x17e0ffff), { ISA_OP_JNZ, 31u, 0u, 65535u } }
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        isa_instruction actual = sentinel;
        const isa_bitfield_result result = isa_bitfield_decode(cases[i].word, &actual);
        expect(result.code == ISA_BITFIELD_OK && result.decode_status == ISA_STATUS_OK &&
               same_fields(&actual, &cases[i].expected), "independent golden fields");
        compare(cases[i].word);
    }
    static const uint32_t bad[] = {
        UINT32_C(0xfc000000), UINT32_C(0x00000001), UINT32_C(0x04210000),
        UINT32_C(0x04200100), UINT32_C(0x0c610020), UINT32_C(0x14410000),
        UINT32_C(0xffffffff), UINT32_C(0x08400100), UINT32_C(0x10830020)
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        compare(bad[i]);
    }
    for (unsigned int i = 0; i < 32u; ++i) {
        compare(UINT32_C(1) << i);
    }
}

static void test_field_combinations(void)
{
    /* Build words from their independent wire positions, not isa_encode. */
    for (uint32_t op = ISA_OP_ADD; op <= ISA_OP_MUL; ++op) {
        for (uint32_t dst = 0; dst < ISA_REGISTER_COUNT; ++dst) {
            for (uint32_t src = 0; src < ISA_REGISTER_COUNT; ++src) {
                for (uint32_t rhs = 0; rhs < ISA_REGISTER_COUNT; ++rhs) {
                    compare((op << 26u) | (dst << 21u) | (src << 16u) | rhs);
                }
            }
        }
    }
    for (uint32_t op = ISA_OP_LOAD; op <= ISA_OP_STORE; ++op) {
        for (uint32_t reg = 0; reg < ISA_REGISTER_COUNT; ++reg) {
            for (uint32_t addr = 0; addr < ISA_DATA_WORD_COUNT; ++addr) {
                compare((op << 26u) | (reg << 21u) | addr);
            }
        }
    }
    for (uint32_t reg = 0; reg < ISA_REGISTER_COUNT; ++reg) {
        static const uint32_t targets[] = { 0u, 1u, 255u, 256u, 32768u, 65535u };
        for (size_t i = 0; i < sizeof targets / sizeof targets[0]; ++i) {
            compare(UINT32_C(0x14000000) | (reg << 21u) | targets[i]);
        }
    }
    /* Deterministic mixed valid/invalid words, with defined uint32_t wrap. */
    uint32_t word = UINT32_C(0x12345678);
    for (size_t i = 0; i < 4096u; ++i) {
        word = (uint32_t)((uint64_t)word * UINT64_C(1664525) + UINT64_C(1013904223));
        compare(word);
    }
}

int main(void)
{
    const isa_bitfield_layout layout = isa_bitfield_probe();
    expect(layout.size_bytes > 0u && layout.alignment_bytes > 0u, "layout metadata");
    const isa_bitfield_result null_result = isa_bitfield_decode(0u, NULL);
    expect(null_result.code == ISA_BITFIELD_NULL_ARGUMENT &&
           null_result.decode_status == ISA_STATUS_OK, "null output rejected");
    expect(strcmp(isa_bitfield_code_name(ISA_BITFIELD_MISMATCH), "MISMATCH") == 0,
           "stable mismatch name");
    expect(strcmp(isa_bitfield_code_name((isa_bitfield_code)999), "UNKNOWN_BITFIELD_CODE") == 0,
           "unknown code name");
    if (layout.compatible) {
        expect(layout.size_bytes == sizeof(uint32_t), "compatible size matches word");
        test_known_words();
        test_field_combinations();
    } else {
        isa_instruction actual = sentinel;
        const isa_bitfield_result result = isa_bitfield_decode(UINT32_MAX, &actual);
        expect(result.code == ISA_BITFIELD_UNSUPPORTED_LAYOUT &&
               result.decode_status == ISA_STATUS_OK && same_fields(&actual, &sentinel),
               "unsupported layout preserves output");
        puts("SKIP: host bit-field layout is unsupported");
    }
    if (failures != 0u) {
        fprintf(stderr, "FAIL: %lu / %lu bit-field assertions\n", failures, checks);
        return EXIT_FAILURE;
    }
    printf("PASS: %lu bit-field assertions\n", checks);
    return EXIT_SUCCESS;
}
