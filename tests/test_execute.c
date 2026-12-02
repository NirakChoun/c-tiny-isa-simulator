#include "tinyisa/execute.h"

#include <stdbool.h>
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

static bool same_state(const isa_machine *a, const isa_machine *b)
{
    if (a->pc != b->pc || a->status != b->status) {
        return false;
    }
    for (size_t i = 0; i < ISA_REGISTER_COUNT; ++i) {
        if (a->registers[i] != b->registers[i]) {
            return false;
        }
    }
    for (size_t i = 0; i < ISA_DATA_WORD_COUNT; ++i) {
        if (a->memory[i] != b->memory[i]) {
            return false;
        }
    }
    return true;
}

static isa_machine sample_state(void)
{
    isa_machine machine = { .pc = 2u, .status = ISA_MACHINE_RUNNING };
    for (uint32_t i = 0; i < ISA_REGISTER_COUNT; ++i) {
        machine.registers[i] = i + 10u;
    }
    for (uint32_t i = 0; i < ISA_DATA_WORD_COUNT; ++i) {
        machine.memory[i] = 1000u + i;
    }
    return machine;
}

static void check_step(isa_machine *machine, uint32_t word, size_t length,
                       isa_exec_code code, isa_status decode_status,
                       const isa_machine *expected, const char *message)
{
    const isa_exec_result actual = isa_execute_word(machine, word, length);
    expect(actual.code == code, message);
    expect(actual.decode_status == decode_status, "decode detail matches");
    expect(same_state(machine, expected), "complete architectural state matches");
}

static void test_success(void)
{
    isa_machine machine = sample_state();
    isa_machine expected = machine;
    expected.registers[31] = 1255u;
    expected.pc = 3u;
    check_step(&machine, UINT32_C(0x07e000ff), 8u, ISA_EXEC_OK,
               ISA_STATUS_OK, &expected, "LOAD last memory word into R31");

    expected.memory[0] = 1255u;
    expected.pc = 4u;
    check_step(&machine, UINT32_C(0x0be00000), 8u, ISA_EXEC_OK,
               ISA_STATUS_OK, &expected, "STORE R31 into first memory word");

    expected.registers[0] = 23u;
    expected.pc = 5u;
    check_step(&machine, UINT32_C(0x0c010002), 8u, ISA_EXEC_OK,
               ISA_STATUS_OK, &expected, "ADD R0, R1, R2");

    expected.registers[0] = 276u;
    expected.pc = 6u;
    check_step(&machine, UINT32_C(0x10000002), 8u, ISA_EXEC_OK,
               ISA_STATUS_OK, &expected, "MUL aliases destination and source");

    expected.pc = 1u;
    check_step(&machine, UINT32_C(0x14000001), 8u, ISA_EXEC_OK,
               ISA_STATUS_OK, &expected, "JNZ backward absolute target");

    expected.status = ISA_MACHINE_HALTED;
    check_step(&machine, 0u, 8u, ISA_EXEC_OK, ISA_STATUS_OK, &expected,
               "HALT preserves PC and data");
    check_step(&machine, UINT32_C(0xffffffff), 0u, ISA_EXEC_NOT_RUNNING,
               ISA_STATUS_OK, &expected, "halted machine rejects execution");
}

static void test_arithmetic(void)
{
    static const struct {
        uint32_t word, lhs, rhs, expected;
        size_t dst;
    } cases[] = {
        { UINT32_C(0x0c210002), UINT32_MAX, 1u, 0u, 1u },
        { UINT32_C(0x0c210002), UINT32_MAX, UINT32_MAX, UINT32_C(0xfffffffe), 1u },
        { UINT32_C(0x0c210002), 0u, 0u, 0u, 1u },
        { UINT32_C(0x10410002), UINT32_MAX, UINT32_MAX, 1u, 2u },
        { UINT32_C(0x10410002), UINT32_C(0x80000000), 2u, 0u, 2u },
        { UINT32_C(0x10410002), UINT32_MAX, 0u, 0u, 2u },
        { UINT32_C(0x0c210001), 7u, 99u, 14u, 1u },
        { UINT32_C(0x10210001), 7u, 99u, 49u, 1u }
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        isa_machine machine = sample_state();
        machine.registers[1] = cases[i].lhs;
        machine.registers[2] = cases[i].rhs;
        isa_machine expected = machine;
        expected.registers[cases[i].dst] = cases[i].expected;
        ++expected.pc;
        check_step(&machine, cases[i].word, 8u, ISA_EXEC_OK, ISA_STATUS_OK,
                   &expected, "arithmetic known-answer and aliasing case");
    }
}

static void test_control_boundaries(void)
{
    isa_machine machine = sample_state();
    machine.registers[0] = 0u;
    isa_machine expected = machine;
    expected.pc = 3u;
    check_step(&machine, UINT32_C(0x1400ffff), 3u, ISA_EXEC_OK, ISA_STATUS_OK,
               &expected, "untaken invalid target and one-past PC");
    expected.status = ISA_MACHINE_ERROR;
    check_step(&machine, 0u, 3u, ISA_EXEC_PC_OUT_OF_RANGE, ISA_STATUS_OK,
               &expected, "cannot execute at one-past PC");

    machine = sample_state();
    expected = machine;
    expected.pc = 65535u;
    check_step(&machine, UINT32_C(0x1400ffff), 65536u, ISA_EXEC_OK,
               ISA_STATUS_OK, &expected, "maximum valid branch target");
    expected.pc = 65536u;
    expected.registers[0] = 1000u;
    check_step(&machine, UINT32_C(0x04000000), 65536u, ISA_EXEC_OK,
               ISA_STATUS_OK, &expected, "last instruction advances without wrapping");

    machine = sample_state();
    expected = machine;
    check_step(&machine, UINT32_C(0x14000002), 3u, ISA_EXEC_OK, ISA_STATUS_OK,
               &expected, "taken branch to self");
    expected.pc = 0u;
    check_step(&machine, UINT32_C(0x14000000), 3u, ISA_EXEC_OK, ISA_STATUS_OK,
               &expected, "taken branch to first instruction");
}

static void test_errors(void)
{
    static const struct {
        uint32_t word;
        size_t length;
        uint32_t pc;
        isa_exec_code code;
        isa_status decode_status;
    } cases[] = {
        { 0u, 0u, 0u, ISA_EXEC_INVALID_PROGRAM_LENGTH, ISA_STATUS_OK },
        { 0u, 65537u, 0u, ISA_EXEC_INVALID_PROGRAM_LENGTH, ISA_STATUS_OK },
        { 0u, 8u, UINT32_MAX, ISA_EXEC_PC_OUT_OF_RANGE, ISA_STATUS_OK },
        { UINT32_C(0x18000000), 8u, 2u, ISA_EXEC_INVALID_INSTRUCTION, ISA_STATUS_INVALID_OPCODE },
        { UINT32_C(0xfc000000), 8u, 2u, ISA_EXEC_INVALID_INSTRUCTION, ISA_STATUS_INVALID_OPCODE },
        { UINT32_C(0x00000001), 8u, 2u, ISA_EXEC_INVALID_INSTRUCTION, ISA_STATUS_RESERVED_FIELD },
        { UINT32_C(0x04210000), 8u, 2u, ISA_EXEC_INVALID_INSTRUCTION, ISA_STATUS_RESERVED_FIELD },
        { UINT32_C(0x04200100), 8u, 2u, ISA_EXEC_INVALID_INSTRUCTION, ISA_STATUS_MEMORY_OUT_OF_RANGE },
        { UINT32_C(0x0840ffff), 8u, 2u, ISA_EXEC_INVALID_INSTRUCTION, ISA_STATUS_MEMORY_OUT_OF_RANGE },
        { UINT32_C(0x0c610020), 8u, 2u, ISA_EXEC_INVALID_INSTRUCTION, ISA_STATUS_REGISTER_OPERAND_OUT_OF_RANGE },
        { UINT32_C(0x10830020), 8u, 2u, ISA_EXEC_INVALID_INSTRUCTION, ISA_STATUS_REGISTER_OPERAND_OUT_OF_RANGE },
        { UINT32_C(0x14410000), 8u, 2u, ISA_EXEC_INVALID_INSTRUCTION, ISA_STATUS_RESERVED_FIELD },
        { UINT32_C(0x14000008), 8u, 2u, ISA_EXEC_BRANCH_OUT_OF_RANGE, ISA_STATUS_OK },
        { UINT32_C(0x1400ffff), 8u, 2u, ISA_EXEC_BRANCH_OUT_OF_RANGE, ISA_STATUS_OK }
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        isa_machine machine = sample_state();
        machine.pc = cases[i].pc;
        isa_machine expected = machine;
        expected.status = ISA_MACHINE_ERROR;
        check_step(&machine, cases[i].word, cases[i].length, cases[i].code,
                   cases[i].decode_status, &expected, "execution error is classified");
        check_step(&machine, 0u, 8u, ISA_EXEC_NOT_RUNNING, ISA_STATUS_OK,
                   &expected, "error state rejects execution");
    }
    const isa_exec_result null_result = isa_execute_word(NULL, 0u, 1u);
    expect(null_result.code == ISA_EXEC_NULL_ARGUMENT, "null machine rejected");
    expect(null_result.decode_status == ISA_STATUS_OK, "null has no decoder error");
    expect(strcmp(isa_exec_code_name(ISA_EXEC_BRANCH_OUT_OF_RANGE),
                  "BRANCH_OUT_OF_RANGE") == 0, "stable code name");
    expect(strcmp(isa_exec_code_name((isa_exec_code)999), "UNKNOWN_EXEC_CODE") == 0,
           "unknown code name");
}

int main(void)
{
    test_success();
    test_arithmetic();
    test_control_boundaries();
    test_errors();
    if (failures != 0u) {
        fprintf(stderr, "FAIL: %lu / %lu execution assertions\n", failures, checks);
        return EXIT_FAILURE;
    }
    printf("PASS: %lu execution assertions\n", checks);
    return EXIT_SUCCESS;
}
