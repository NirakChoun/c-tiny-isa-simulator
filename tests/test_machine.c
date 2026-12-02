#include "tinyisa/machine.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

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

/* Compare members, not padding bytes: C struct padding is not state. */
static bool same_state(const isa_machine *a, const isa_machine *b)
{
    if (a->pc != b->pc || a->status != b->status) {
        return false;
    }
    for (uint32_t i = 0; i < ISA_REGISTER_COUNT; ++i) {
        if (a->registers[i] != b->registers[i]) {
            return false;
        }
    }
    for (uint32_t i = 0; i < ISA_DATA_WORD_COUNT; ++i) {
        if (a->memory[i] != b->memory[i]) {
            return false;
        }
    }
    return true;
}

static void expect_initial_state(const isa_machine *machine)
{
    expect(machine->pc == 0u, "initial PC is zero");
    expect(machine->status == ISA_MACHINE_RUNNING, "initial status is running");
    for (uint32_t i = 0; i < ISA_REGISTER_COUNT; ++i) {
        expect(machine->registers[i] == 0u, "initial register is zero");
    }
    for (uint32_t i = 0; i < ISA_DATA_WORD_COUNT; ++i) {
        expect(machine->memory[i] == 0u, "initial memory word is zero");
    }
}

static void test_init_and_reset(void)
{
    isa_machine machine;
    if (isa_machine_init(&machine) != ISA_MACHINE_OK) {
        expect(false, "initialization succeeds");
        return;
    }
    expect(true, "initialization succeeds");
    expect_initial_state(&machine);

    for (uint32_t i = 0; i < ISA_REGISTER_COUNT; ++i) {
        machine.registers[i] = UINT32_MAX;
    }
    for (uint32_t i = 0; i < ISA_DATA_WORD_COUNT; ++i) {
        machine.memory[i] = UINT32_MAX;
    }
    machine.pc = ISA_MAX_PROGRAM_WORDS;
    machine.status = ISA_MACHINE_ERROR;
    expect(isa_machine_init(&machine) == ISA_MACHINE_OK, "reset succeeds");
    expect_initial_state(&machine);

    machine.status = ISA_MACHINE_HALTED;
    expect(isa_machine_init(&machine) == ISA_MACHINE_OK, "halted reset succeeds");
    expect_initial_state(&machine);
}

static void test_valid_access(void)
{
    isa_machine machine = { 0 };
    expect(isa_machine_init(&machine) == ISA_MACHINE_OK, "init succeeds");
    /* Distinct values catch accidental aliasing or incorrect indexing. */
    for (uint32_t i = 0; i < ISA_REGISTER_COUNT; ++i) {
        expect(isa_machine_write_register(&machine, i, UINT32_MAX - i) ==
                   ISA_MACHINE_OK, "register write succeeds");
    }
    for (uint32_t i = 0; i < ISA_DATA_WORD_COUNT; ++i) {
        expect(isa_machine_write_memory(&machine, i, UINT32_C(0x80000000) + i) ==
                   ISA_MACHINE_OK, "memory write succeeds");
    }
    const isa_machine *view = &machine;
    for (uint32_t i = 0; i < ISA_REGISTER_COUNT; ++i) {
        uint32_t value = 0;
        expect(isa_machine_read_register(view, i, &value) == ISA_MACHINE_OK,
               "register read succeeds");
        expect(value == UINT32_MAX - i && machine.registers[i] == value,
               "register value matches expected word");
    }
    for (uint32_t i = 0; i < ISA_DATA_WORD_COUNT; ++i) {
        uint32_t value = 0;
        expect(isa_machine_read_memory(view, i, &value) == ISA_MACHINE_OK,
               "memory read succeeds");
        expect(value == UINT32_C(0x80000000) + i && machine.memory[i] == value,
               "memory value matches expected word");
    }
    expect(machine.registers[0] == UINT32_MAX, "R0 is writable");
    expect(machine.pc == 0u && machine.status == ISA_MACHINE_RUNNING,
           "accessors preserve control state");
    expect(isa_machine_write_memory(&machine, 255u, UINT32_MAX) == ISA_MACHINE_OK,
           "last memory word accepts maximum value");
    expect(machine.memory[255] == UINT32_MAX, "maximum memory word stored");
}

static void test_invalid_access(void)
{
    isa_machine machine = { 0 };
    expect(isa_machine_init(&machine) == ISA_MACHINE_OK, "init succeeds");
    machine.registers[31] = 17u;
    machine.memory[255] = 29u;
    machine.pc = 9u;
    machine.status = ISA_MACHINE_HALTED;
    const isa_machine before = machine;
    uint32_t value = UINT32_C(0xdeadbeef);
    expect(isa_machine_init(NULL) == ISA_MACHINE_NULL_ARGUMENT, "null init");
    expect(isa_machine_read_register(NULL, 0u, &value) == ISA_MACHINE_NULL_ARGUMENT,
           "null register read machine");
    expect(isa_machine_read_register(&machine, 0u, NULL) == ISA_MACHINE_NULL_ARGUMENT,
           "null register output");
    expect(isa_machine_write_register(NULL, 0u, 1u) == ISA_MACHINE_NULL_ARGUMENT,
           "null register write machine");
    expect(isa_machine_read_memory(NULL, 0u, &value) == ISA_MACHINE_NULL_ARGUMENT,
           "null memory read machine");
    expect(isa_machine_read_memory(&machine, 0u, NULL) == ISA_MACHINE_NULL_ARGUMENT,
           "null memory output");
    expect(isa_machine_write_memory(NULL, 0u, 1u) == ISA_MACHINE_NULL_ARGUMENT,
           "null memory write machine");
    expect(value == UINT32_C(0xdeadbeef), "null reads preserve output");
    expect(same_state(&machine, &before), "null errors preserve machine");

    const uint32_t bad_registers[] = { ISA_REGISTER_COUNT, UINT32_MAX };
    const uint32_t bad_addresses[] = { ISA_DATA_WORD_COUNT, UINT32_MAX };
    for (size_t i = 0; i < sizeof bad_registers / sizeof bad_registers[0]; ++i) {
        expect(isa_machine_read_register(&machine, bad_registers[i], &value) ==
                   ISA_MACHINE_REGISTER_OUT_OF_RANGE, "invalid register read");
        expect(value == UINT32_C(0xdeadbeef), "invalid register preserves output");
        expect(isa_machine_write_register(&machine, bad_registers[i], 1u) ==
                   ISA_MACHINE_REGISTER_OUT_OF_RANGE, "invalid register write");
        expect(same_state(&machine, &before), "register errors preserve machine");
    }
    for (size_t i = 0; i < sizeof bad_addresses / sizeof bad_addresses[0]; ++i) {
        expect(isa_machine_read_memory(&machine, bad_addresses[i], &value) ==
                   ISA_MACHINE_MEMORY_OUT_OF_RANGE, "invalid memory read");
        expect(value == UINT32_C(0xdeadbeef), "invalid memory preserves output");
        expect(isa_machine_write_memory(&machine, bad_addresses[i], 1u) ==
                   ISA_MACHINE_MEMORY_OUT_OF_RANGE, "invalid memory write");
        expect(same_state(&machine, &before), "memory errors preserve machine");
    }
    expect(isa_machine_read_memory(&machine, UINT32_MAX, NULL) ==
               ISA_MACHINE_NULL_ARGUMENT, "null checked before bounds");
    expect(isa_machine_read_register(&machine, UINT32_MAX, NULL) ==
               ISA_MACHINE_NULL_ARGUMENT, "null checked before bounds");
}

static void test_independence_and_status(void)
{
    isa_machine a = { 0 };
    isa_machine b = { 0 };
    expect(isa_machine_init(&a) == ISA_MACHINE_OK, "first init");
    expect(isa_machine_init(&b) == ISA_MACHINE_OK, "second init");
    expect(isa_machine_write_register(&a, 0u, 42u) == ISA_MACHINE_OK,
           "first register write");
    expect(isa_machine_write_memory(&a, 0u, 99u) == ISA_MACHINE_OK,
           "first memory write");
    expect_initial_state(&b);
    b = a;
    expect(same_state(&a, &b), "value copy duplicates machine state");
    expect(isa_machine_write_memory(&b, 0u, 1u) == ISA_MACHINE_OK, "copy write");
    expect(a.memory[0] == 99u && b.memory[0] == 1u, "copies own independent arrays");
    a.pc = 5u;
    a.status = ISA_MACHINE_HALTED;
    uint32_t value = 0;
    expect(isa_machine_read_register(&a, 0u, &value) == ISA_MACHINE_OK && value == 42u,
           "halted state remains inspectable");
    a.status = ISA_MACHINE_ERROR;
    expect(isa_machine_read_memory(&a, 0u, &value) == ISA_MACHINE_OK && value == 99u,
           "error state remains inspectable");
    expect(isa_machine_write_register(&a, 0u, 0u) == ISA_MACHINE_OK,
           "explicit state editing allowed after error");
    expect(a.pc == 5u && a.status == ISA_MACHINE_ERROR,
           "state editing preserves execution status and PC");
}

int main(void)
{
    test_init_and_reset();
    test_valid_access();
    test_invalid_access();
    test_independence_and_status();
    if (failures != 0u) {
        fprintf(stderr, "FAIL: %lu / %lu machine assertions\n", failures, checks);
        return EXIT_FAILURE;
    }
    printf("PASS: %lu machine assertions\n", checks);
    return EXIT_SUCCESS;
}
