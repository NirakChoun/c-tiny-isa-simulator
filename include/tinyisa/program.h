#ifndef TINYISA_PROGRAM_H
#define TINYISA_PROGRAM_H

#include "tinyisa/machine.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* Unique owner: initialize with {0}; never copy by assignment. Fields are
 * read-only to callers. Borrow words until the next successful load or destroy.
 * initial_state is a value snapshot; copy it into a separate execution machine.
 */
typedef struct {
    uint32_t *words;
    size_t length;
    size_t capacity;
    isa_machine initial_state;
} isa_program;

typedef enum {
    ISA_LOAD_OK = 0,
    ISA_LOAD_NULL_ARGUMENT,
    ISA_LOAD_OPEN_ERROR,
    ISA_LOAD_READ_ERROR,
    ISA_LOAD_CLOSE_ERROR,
    ISA_LOAD_LINE_TOO_LONG,
    ISA_LOAD_SYNTAX,
    ISA_LOAD_NUMBER_RANGE,
    ISA_LOAD_INDEX_RANGE,
    ISA_LOAD_DUPLICATE_INIT,
    ISA_LOAD_LATE_INIT,
    ISA_LOAD_EMPTY,
    ISA_LOAD_TOO_LARGE,
    ISA_LOAD_ALLOCATION_ERROR
} isa_load_code;

typedef struct {
    isa_load_code code;
    size_t line; /* One-based for line errors; zero for file-level errors. */
} isa_load_result;

/* Safe for NULL and repeated calls; releases storage and resets the owner. */
void isa_program_destroy(isa_program *program);

/* Replace an initialized owner only on success; failure preserves it.
 * The stream is borrowed, readable, byte-oriented (or unoriented), positioned
 * at the start of the input, and never closed here. The path API owns its FILE.
 * The caller must not mutate the owner or stream concurrently with loading.
 */
isa_load_result isa_program_load_stream(isa_program *program, FILE *stream);
isa_load_result isa_program_load_file(isa_program *program, const char *path);
const char *isa_load_code_name(isa_load_code code);

#endif
