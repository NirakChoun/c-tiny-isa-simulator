#include "tinyisa/isa.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static unsigned long checks = 0;
static unsigned long failures = 0;

static void expect(bool condition, const char *message)
{
    ++checks;
    if (!condition) {
        ++failures;
        fprintf(stderr, "FAIL: %s\n", message);
    }
}

static bool same_instruction(const isa_instruction *a, const isa_instruction *b)
{
    return a->opcode == b->opcode && a->dst == b->dst &&
           a->src == b->src && a->immediate == b->immediate;
}

static void test_golden_words(void)
{
    /* Independent, hand-calculated wire-format expectations. */
    static const struct {
        isa_instruction instruction;
        uint32_t word;
    } cases[] = {
        { { ISA_OP_HALT, 0, 0, 0 }, UINT32_C(0x00000000) },
        { { ISA_OP_LOAD, 1, 0, 7 }, UINT32_C(0x04200007) },
        { { ISA_OP_STORE, 2, 0, 255 }, UINT32_C(0x084000ff) },
        { { ISA_OP_ADD, 3, 1, 2 }, UINT32_C(0x0c610002) },
        { { ISA_OP_MUL, 4, 3, 2 }, UINT32_C(0x10830002) },
        { { ISA_OP_JNZ, 2, 0, 15 }, UINT32_C(0x1440000f) }
    };

    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        uint32_t encoded = UINT32_C(0xdeadbeef);
        isa_instruction decoded = { 0 };
        expect(isa_encode(&cases[i].instruction, &encoded) == ISA_STATUS_OK,
               "golden encoding succeeds");
        expect(encoded == cases[i].word, "golden encoding matches known word");
        expect(isa_decode(cases[i].word, &decoded) == ISA_STATUS_OK,
               "golden decoding succeeds");
        expect(same_instruction(&decoded, &cases[i].instruction),
               "golden decoded fields match");
    }
}

static void test_errors(void)
{
    uint32_t output = UINT32_C(0xdeadbeef);
    isa_instruction decoded = { .opcode = 777u, .dst = 888u,
                                .src = 999u, .immediate = 111u };
    const isa_instruction good = { ISA_OP_HALT, 0, 0, 0 };

    expect(isa_encode(NULL, &output) == ISA_STATUS_NULL_ARGUMENT,
           "encode rejects null input");
    expect(isa_encode(&good, NULL) == ISA_STATUS_NULL_ARGUMENT,
           "encode rejects null output");
    expect(isa_decode(0, NULL) == ISA_STATUS_NULL_ARGUMENT,
           "decode rejects null output");

    static const struct {
        isa_instruction input;
        isa_status expected;
    } bad_encoding[] = {
        { { 64, 0, 0, 0 }, ISA_STATUS_FIELD_OUT_OF_RANGE },
        { { ISA_OP_LOAD, 32, 0, 0 }, ISA_STATUS_FIELD_OUT_OF_RANGE },
        { { ISA_OP_ADD, 0, 32, 0 }, ISA_STATUS_FIELD_OUT_OF_RANGE },
        { { ISA_OP_JNZ, 0, 0, 65536 }, ISA_STATUS_FIELD_OUT_OF_RANGE },
        { { 6, 0, 0, 0 }, ISA_STATUS_INVALID_OPCODE },
        { { ISA_OP_HALT, 0, 0, 1 }, ISA_STATUS_RESERVED_FIELD },
        { { ISA_OP_LOAD, 1, 1, 0 }, ISA_STATUS_RESERVED_FIELD },
        { { ISA_OP_STORE, 2, 1, 0 }, ISA_STATUS_RESERVED_FIELD },
        { { ISA_OP_JNZ, 1, 1, 0 }, ISA_STATUS_RESERVED_FIELD },
        { { ISA_OP_LOAD, 1, 0, 256 }, ISA_STATUS_MEMORY_OUT_OF_RANGE },
        { { ISA_OP_STORE, 1, 0, 256 }, ISA_STATUS_MEMORY_OUT_OF_RANGE },
        { { ISA_OP_ADD, 1, 1, 32 }, ISA_STATUS_REGISTER_OPERAND_OUT_OF_RANGE },
        { { ISA_OP_MUL, 1, 1, 32 }, ISA_STATUS_REGISTER_OPERAND_OUT_OF_RANGE }
    };
    for (size_t i = 0; i < sizeof bad_encoding / sizeof bad_encoding[0]; ++i) {
        output = UINT32_C(0xdeadbeef);
        expect(isa_encode(&bad_encoding[i].input, &output) ==
                   bad_encoding[i].expected,
               "encoder reports correct validation error");
        expect(output == UINT32_C(0xdeadbeef),
               "encoding error preserves output");
    }

    static const struct {
        uint32_t word;
        isa_status expected;
    } bad_decoding[] = {
        { UINT32_C(0xfc000000), ISA_STATUS_INVALID_OPCODE },
        { UINT32_C(0x00000001), ISA_STATUS_RESERVED_FIELD },
        { UINT32_C(0x04210000), ISA_STATUS_RESERVED_FIELD },
        { UINT32_C(0x04200100), ISA_STATUS_MEMORY_OUT_OF_RANGE },
        { UINT32_C(0x0c610020), ISA_STATUS_REGISTER_OPERAND_OUT_OF_RANGE },
        { UINT32_C(0x14410000), ISA_STATUS_RESERVED_FIELD }
    };
    for (size_t i = 0; i < sizeof bad_decoding / sizeof bad_decoding[0]; ++i) {
        decoded = (isa_instruction){ .opcode = 777u, .dst = 888u,
                                     .src = 999u, .immediate = 111u };
        expect(isa_decode(bad_decoding[i].word, &decoded) ==
                   bad_decoding[i].expected,
               "decoder reports correct validation error");
        expect(decoded.opcode == 777u && decoded.dst == 888u &&
               decoded.src == 999u && decoded.immediate == 111u,
               "decoding error preserves output");
    }

    expect(strcmp(isa_opcode_name(ISA_OP_LOAD), "LOAD") == 0,
           "opcode name is stable");
    expect(strcmp(isa_opcode_name(63u), "UNKNOWN") == 0,
           "unknown opcode name is safe");
    expect(strcmp(isa_status_name(ISA_STATUS_MEMORY_OUT_OF_RANGE),
                  "MEMORY_OUT_OF_RANGE") == 0,
           "status name is stable");
    expect(strcmp(isa_status_name((isa_status)999), "UNKNOWN_STATUS") == 0,
           "unknown status name is safe");
}

static void test_arithmetic_register_combinations(void)
{
    /* Exhaustively test the two three-register instruction formats. */
    for (uint32_t opcode = ISA_OP_ADD; opcode <= ISA_OP_MUL; ++opcode) {
        for (uint32_t dst = 0; dst < ISA_REGISTER_COUNT; ++dst) {
            for (uint32_t src = 0; src < ISA_REGISTER_COUNT; ++src) {
                for (uint32_t rhs = 0; rhs < ISA_REGISTER_COUNT; ++rhs) {
                    const isa_instruction original = { opcode, dst, src, rhs };
                    uint32_t word = 0;
                    isa_instruction decoded = { 0 };
                    const isa_status encode_status = isa_encode(&original, &word);
                    const isa_status decode_status = isa_decode(word, &decoded);
                    expect(encode_status == ISA_STATUS_OK &&
                           decode_status == ISA_STATUS_OK &&
                           same_instruction(&original, &decoded),
                           "arithmetic instruction round-trip");
                }
            }
        }
    }
}

static void test_address_boundaries(void)
{
    const isa_instruction load = { ISA_OP_LOAD, 31, 0, 255 };
    const isa_instruction branch = { ISA_OP_JNZ, 31, 0, 65535 };
    uint32_t word = 0;
    expect(isa_encode(&load, &word) == ISA_STATUS_OK,
           "last valid memory word is accepted");
    expect(isa_encode(&branch, &word) == ISA_STATUS_OK,
           "last encodable branch target is accepted");
    expect(word == UINT32_C(0x17e0ffff),
           "maximum branch target encodes correctly");
}

int main(void)
{
    test_golden_words();
    test_errors();
    test_arithmetic_register_combinations();
    test_address_boundaries();

    if (failures != 0) {
        fprintf(stderr, "FAIL: %lu / %lu ISA assertions\n", failures, checks);
        return 1;
    }

    printf("PASS: %lu ISA assertions\n", checks);
    return 0;
}
