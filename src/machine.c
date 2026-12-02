#include "tinyisa/machine.h"

#include <stddef.h>

isa_machine_result isa_machine_init(isa_machine *machine)
{
    if (machine == NULL) {
        return ISA_MACHINE_NULL_ARGUMENT;
    }

    *machine = (isa_machine){ .status = ISA_MACHINE_RUNNING };
    return ISA_MACHINE_OK;
}

isa_machine_result isa_machine_read_register(const isa_machine *machine,
                                             uint32_t index, uint32_t *value)
{
    if (machine == NULL || value == NULL) {
        return ISA_MACHINE_NULL_ARGUMENT;
    }
    if (index >= ISA_REGISTER_COUNT) {
        return ISA_MACHINE_REGISTER_OUT_OF_RANGE;
    }

    *value = machine->registers[index];
    return ISA_MACHINE_OK;
}

isa_machine_result isa_machine_write_register(isa_machine *machine,
                                              uint32_t index, uint32_t value)
{
    if (machine == NULL) {
        return ISA_MACHINE_NULL_ARGUMENT;
    }
    if (index >= ISA_REGISTER_COUNT) {
        return ISA_MACHINE_REGISTER_OUT_OF_RANGE;
    }

    machine->registers[index] = value;
    return ISA_MACHINE_OK;
}

isa_machine_result isa_machine_read_memory(const isa_machine *machine,
                                           uint32_t address, uint32_t *value)
{
    if (machine == NULL || value == NULL) {
        return ISA_MACHINE_NULL_ARGUMENT;
    }
    if (address >= ISA_DATA_WORD_COUNT) {
        return ISA_MACHINE_MEMORY_OUT_OF_RANGE;
    }

    *value = machine->memory[address];
    return ISA_MACHINE_OK;
}

isa_machine_result isa_machine_write_memory(isa_machine *machine,
                                            uint32_t address, uint32_t value)
{
    if (machine == NULL) {
        return ISA_MACHINE_NULL_ARGUMENT;
    }
    if (address >= ISA_DATA_WORD_COUNT) {
        return ISA_MACHINE_MEMORY_OUT_OF_RANGE;
    }

    machine->memory[address] = value;
    return ISA_MACHINE_OK;
}
