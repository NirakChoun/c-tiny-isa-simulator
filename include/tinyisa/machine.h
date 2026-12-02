#ifndef TINYISA_MACHINE_H
#define TINYISA_MACHINE_H

#include "tinyisa/isa.h"

#include <stdint.h>

typedef enum {
    ISA_MACHINE_RUNNING = 0,
    ISA_MACHINE_HALTED,
    ISA_MACHINE_ERROR
} isa_machine_status;

typedef enum {
    ISA_MACHINE_OK = 0,
    ISA_MACHINE_NULL_ARGUMENT,
    ISA_MACHINE_REGISTER_OUT_OF_RANGE,
    ISA_MACHINE_MEMORY_OUT_OF_RANGE
} isa_machine_result;

/* Value type: owns its embedded arrays; no allocation or cleanup required.
 * Initialize before use. Execution code controls pc and status; callers should
 * use the checked accessors for indexed reads and writes.
 */
typedef struct {
    uint32_t registers[ISA_REGISTER_COUNT];
    uint32_t memory[ISA_DATA_WORD_COUNT];
    uint32_t pc;
    isa_machine_status status;
} isa_machine;

/* Initialize or reset all architectural state; NULL is rejected. */
isa_machine_result isa_machine_init(isa_machine *machine);

/* Null arguments and out-of-range indices are rejected before access.
 * On failure, the machine and any output object remain unchanged.
 * Read outputs must refer to writable objects outside the machine.
 * Accessors work in any execution status, for initialization and inspection.
 */
isa_machine_result isa_machine_read_register(const isa_machine *machine,
                                             uint32_t index, uint32_t *value);
isa_machine_result isa_machine_write_register(isa_machine *machine,
                                              uint32_t index, uint32_t value);
isa_machine_result isa_machine_read_memory(const isa_machine *machine,
                                           uint32_t address, uint32_t *value);
isa_machine_result isa_machine_write_memory(isa_machine *machine,
                                            uint32_t address, uint32_t value);

#endif
