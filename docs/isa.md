# Tiny ISA: Architectural Contract

This is a custom educational ISA, not RISC-V. Values and behavior below are
**project design choices**, not guarantees made by the C language.

## Machine model

- 32 writable general-purpose registers (`R0` through `R31`), each an unsigned
  32-bit value. `R0` is not special and is not hardwired to zero.
- 256 data-memory words (`M[0]` through `M[255]`), each an unsigned 32-bit value.
- A separate loaded program of at most 65,536 unsigned 32-bit instruction words.
- The program counter (`PC`) is a zero-based **instruction index**, not a byte
  address. Data-memory addresses are zero-based **word indices**.
- Execution status is running, halted, or error. A machine starts at `PC=0`,
  running, with registers and data memory zeroed unless a file's explicit
  initialization records override them.

Architectural state is `(registers, data_memory, PC, status)`. The loaded program
is a separate, read-only instruction sequence during execution.

## C machine-state interface

`include/tinyisa/machine.h` defines the `isa_machine` value type. Its register
and memory arrays are embedded in the object: the caller owns the machine and
there is no dynamic allocation or destruction requirement. Copying a machine
by struct assignment makes an independent copy of its architectural state.
`isa_machine_init` initializes or resets every architectural field.

The PC is a `uint32_t`, which can represent the one-past-program index 65,536
as well as every encodable branch target. Fetch-time bounds checking will use
the actual program length in the execution module.

The checked read/write functions reject null arguments and out-of-range
indices before accessing an array. On failure they preserve the machine and
any output object. On success, reads and writes leave PC and execution status
unchanged. They are host-side setup/inspection interfaces, not instruction
execution: they work in all three execution states and return a separate
access result without transitioning the machine to error. The executor will
own instruction-failure transitions and PC updates.

Non-null arguments must refer to live, appropriately typed objects; C cannot
in general validate dangling or otherwise invalid pointers. Read outputs must
be separate writable objects outside the machine. Callers must initialize the
machine before using the accessors. The public struct is intentionally simple;
callers must not bypass bounds checks with unchecked indices. It is neither a
serialized format nor a model of physical register-file layout.

## Instruction word (32 bits)

```text
31          26 25       21 20       16 15                 0
+-------------+-----------+-----------+--------------------+
| opcode (6)  | dst (5)   | src (5)   | immediate (16)     |
+-------------+-----------+-----------+--------------------+
```

`opcode = (word >> 26) & 0x3f`, `dst = (word >> 21) & 0x1f`,
`src = (word >> 16) & 0x1f`, `immediate = word & 0xffff`.
No byte-order assumption is needed when operating on an already parsed
`uint32_t`. Source-language logical field structures are **not** a wire format.

| Opcode | Name | Used fields | Canonical meaning |
| --- | --- | --- | --- |
| 0 | HALT | none | Stop successfully; retain `PC` and all data. All other fields zero. |
| 1 | LOAD | dst, immediate | `R[dst] = M[immediate]`. `src` zero; `immediate < 256`. |
| 2 | STORE | dst, immediate | `M[immediate] = R[dst]`. `src` zero; `immediate < 256`. |
| 3 | ADD | dst, src, immediate | `R[dst] = R[src] + R[immediate]` modulo `2^32`. `immediate <= 31`. |
| 4 | MUL | dst, src, immediate | `R[dst] = R[src] * R[immediate]` modulo `2^32`. `immediate <= 31`. |
| 5 | JNZ | dst, immediate | If `R[dst] != 0`, set `PC = immediate`; otherwise advance. `src` zero. |

Opcodes 6 through 63 are invalid. All immediate values are **unsigned**.
Unused fields must be exactly zero; noncanonical encodings are rejected.
The `immediate` field in ADD/MUL is a **register index**, not a numeric
immediate operand. For instructions that read and write the same register,
all inputs are read before assigning the destination.

Normal LOAD, STORE, ADD, and MUL execution advances `PC` by one. JNZ advances
`PC` by one if not taken; when taken, it sets `PC` to its absolute instruction
index target. HALT leaves `PC` unchanged and marks the machine halted.

## Errors and termination

- No instruction may access an invalid register, memory word, or program index.
- An instruction whose opcode, reserved fields, or operands are invalid fails
  validation before executing. A failed instruction does not modify registers,
  data memory, or `PC`; the machine transitions to error status.
- A taken JNZ target must be within the **loaded program length**. An invalid
  taken target fails without modifying `PC`. An untaken target is not used.
- Attempting a fetch with `PC` beyond the loaded program (including falling
  off the end without HALT) is an execution error, not implicit success.
- An empty program is an error. A configurable positive instruction-step limit
  bounds execution; once the allowed number of executed instructions is used,
  attempting another instruction reports a step-limit error.
- HALT is the only successful program termination. The machine preserves the
  complete final register and data-memory contents after HALT or an error.

## Single-instruction execution interface

`include/tinyisa/execute.h` exposes `isa_execute_word(machine, word,
program_length)`. The caller supplies the instruction at the current PC and
its actual program length. This API does not fetch from a program buffer.
It requires an initialized machine and returns `isa_exec_result`, containing
an execution code and, for malformed instructions, the original decoder
status. HALT returns OK and sets the machine status to halted.

Validation order is null machine, running status, program length (1 through
65,536), current PC, then instruction encoding and operands. A null machine or
non-running machine is rejected without changing state. Other failures set the
machine status to error without changing its registers, memory, or PC. The
only post-decode failure is an out-of-range taken branch, checked before any
state change. An untaken branch ignores its target, as specified above.

Private instruction handlers receive validated fields. They may index the
register and memory arrays directly because the decoder has already checked
all relevant indices. Each handler owns its PC update; callers must not
increment PC again. A sequential instruction may leave PC equal to the
program length, which is rejected by the next execution attempt. ADD and MUL
widen both inputs to `uint64_t`, perform arithmetic without overflow, and
convert the result to `uint32_t` to obtain the low 32 bits. The product of any
two 32-bit unsigned values fits in 64 bits. This requires `uint64_t` in addition
to `uint32_t`, both available on the intended targets.

A private, immutable function-pointer table maps each opcode to a handler
with the same signature. The decoder validates the instruction first, and
then the executor checks the table index and entry before calling indirectly.
The handlers retain sole responsibility for PC updates.

## Complete in-memory execution

`isa_run_program(machine, program, program_length, step_limit)` starts at the
current PC of an initialized, running machine. The caller owns the machine and
program storage; the executor borrows a read-only array of at least
`program_length` live words, separate from the machine, for the call. It does
not allocate, free, or modify program storage. The caller must not change the
program or machine concurrently with execution.

The returned `isa_run_result` contains the existing `isa_exec_result` and a
`uint64_t` count of successfully executed instructions in this call, including
HALT. Failed instructions and failed fetches do not count. HALT is success,
including when it consumes the final allowed step. The counter cannot wrap:
the positive limit is checked before each additional instruction, including
when the limit is `UINT64_MAX`.

Initial validation follows the single-word API order (null machine, running
status, length, PC), then checks the program pointer and positive step limit.
A null program or zero limit sets a running machine to error; no instruction
is executed. After initial validation, the loop checks the budget, checks PC
bounds, fetches, decodes, dispatches, and counts a successful instruction.
Once the budget is exhausted it takes precedence over a subsequent PC error;
no further fetch or decode occurs. If there is budget remaining, falling off
the program reports `PC_OUT_OF_RANGE`. All errors preserve registers, memory,
and PC as they were immediately before the failed step; prior successful
instructions are not rolled back. Re-execution after HALT or ERROR requires an
explicit reset or setup by the caller.

The countdown example in `tools/run_demo.c` initializes data memory to
`[3, 0xffffffff, 2, 1]`, loads four registers, and repeats MUL, ADD, JNZ three
times. ADD with `0xffffffff` decrements the counter modulo 2^32. STORE writes
8 to memory word 4; HALT leaves PC at 8. The complete program uses 15 steps.
This interface remains independent of file loading and the CLI. See the
[CLI contract](cli.md) for the user-facing interface.

## Program file format and ownership

A program file contains ASCII text, one record per physical line, with LF or
CRLF line endings (the final newline is optional). Spaces, tabs and carriage
returns are whitespace. `#` starts a comment, including immediately after a
record. Blank and comment-only lines are ignored. At most 256 bytes per line
are accepted, excluding LF but including any CR and comments. Embedded NUL
and bytes above 127 are rejected. The syntax is case-sensitive except for
hexadecimal digits and the `0x`/`0X` prefix.

| Record | Meaning |
| --- | --- |
| `0x00000000` | Append one raw 32-bit instruction word. |
| `reg 31 0xffffffff` | Initialize R31 to the specified word. |
| `mem 255 0x00000001` | Initialize memory word 255. |

All word values require `0x` or `0X` followed by exactly eight hex digits.
Indices are unsigned decimal digits (leading zeros accepted), in range 0–31
for registers and 0–255 for memory. Signs, suffixes, extra tokens and bare hex
words are rejected. Each register or memory location may be initialized once;
all initialization records must precede the first instruction. Unspecified
registers and memory words start at zero, PC at zero and status at running.
At least one and at most 65,536 instruction words must appear. No assembler,
labels, implicit HALT or byte-order conversion are provided.

The loader validates **textual representation**, not architectural instruction
semantics. Any syntactically valid 32-bit word (including an invalid opcode)
can be loaded; the existing executor validates each fetched word. Unreachable
malformed machine instructions therefore do not cause execution errors. This
separation permits tests of malformed machine code and preserves the executor
as the authoritative ISA validator. See `examples/countdown.hex` for a full
program using all six instructions.

`isa_program` in `include/tinyisa/program.h` is a unique owner. Initialize it
with `{0}`; do not copy it, mutate its fields, or free its `words` separately.
The host-side instruction buffer grows from 16 words by doubling up to the
architectural limit. The allocation byte count is checked before multiplying;
`realloc` uses a temporary pointer so failure does not lose the old allocation.
Only initialized entries in `[0, length)` are exposed for execution. The
invariant is `length <= capacity <= ISA_MAX_PROGRAM_WORDS`, and a zero
capacity has a null pointer. Architectural memory remains an embedded array
in the machine, unrelated to the host allocator.

`isa_program_load_stream` borrows a readable, byte-oriented (or unoriented)
stream from its current position and does not close or rewind it. The reported
line numbers start at one from that position. `isa_program_load_file` opens
and closes its own stream. Both parse into a separate temporary owner; only
success replaces the old owner (and frees its allocation). Failure frees all
partial storage and leaves the previous program and initial state unchanged.
The stream position is not rolled back on failure. File close failure after
successful parsing also prevents replacement; an earlier parse/read error
wins over a subsequent close error.

Copy `program.initial_state` by value into a separate `isa_machine` before
calling `isa_run_program`; the executor borrows the words and does not mutate
them. Borrowed word pointers expire when the owner is successfully replaced or
destroyed. `isa_program_destroy` is null-safe, releases the allocation and
resets the object to its empty state; repeated calls are safe. Non-null
arguments must denote valid live objects; the API cannot validate arbitrary
pointers or ownership violations. Concurrent modification is unsupported.

The loader reports a stable code and a one-based physical line number, or zero
for file-level errors. It stops at the first detected failure. In particular:

| Code | Condition | Line |
| --- | --- | --- |
| `OK` | Loaded successfully | 0 |
| `NULL_ARGUMENT` | Null owner, path or stream | 0 |
| `OPEN_ERROR` | Could not open path | 0 |
| `READ_ERROR` | Stream read failed | Current line |
| `CLOSE_ERROR` | Close failed after successful parse | 0 |
| `LINE_TOO_LONG` | More than 256 bytes before LF | Current line |
| `SYNTAX` | Invalid record, token, width, byte or extra input | Current line |
| `NUMBER_RANGE` | Numeric conversion would exceed 32 bits, or line counter overflow | Current line |
| `INDEX_RANGE` | Initialization index outside the architecture | Current line |
| `DUPLICATE_INIT` | Location already initialized | Current line |
| `LATE_INIT` | Initialization after first instruction | Current line |
| `EMPTY` | No instruction words | 0 |
| `TOO_LARGE` | More than 65,536 instruction words | Current line |
| `ALLOCATION_ERROR` | Allocation failed or byte count cannot fit | Current line |

A hex token longer than eight digits is rejected as `NUMBER_RANGE` if checked
conversion encounters overflow, otherwise as `SYNTAX` (e.g. excess leading
zeros). The test suite exercises real allocator growth and separate fault
injection for initial allocation, reallocation, read and close failures. Only
the fault-test build substitutes library operations; normal builds use libc.

## Golden encodings

All hexadecimal words here were calculated independently from the field layout:

| Instruction fields | 32-bit word |
| --- | --- |
| `HALT` | `0x00000000` |
| `LOAD dst=1, mem=7` | `0x04200007` |
| `STORE reg=2, mem=255` | `0x084000ff` |
| `ADD dst=3, src=1, rhs=2` | `0x0c610002` |
| `MUL dst=4, src=3, rhs=2` | `0x10830002` |
| `JNZ test=2, target=15` | `0x1440000f` |

## Decoder portability

Portable decoding uses `uint32_t` shifts and masks, checks field ranges,
validates opcode-specific requirements, and only exposes validated results.
An encoding or decoding failure leaves output arguments unchanged.

### Experimental host bit-field decoder

`include/tinyisa/bitfield.h` exposes a separate representation experiment.
It uses this private structure (without the test-only extra member):

```c
typedef struct {
    unsigned int immediate : 16;
    unsigned int src : 5;
    unsigned int dst : 5;
    unsigned int opcode : 6;
} host_instruction;
```

**C rules:** `unsigned int` is a standard permitted bit-field base type;
these fields hold unsigned values of their declared widths. The allocation
order within a storage unit and whether a field crosses a unit boundary
when it does not fit are implementation-defined. Storage-unit alignment is
unspecified by the C standard; struct size and padding are also not fixed
by these declarations. Endianness describes byte ordering and does not by
itself determine bit-field allocation order. Do not take a bit-field's
address, apply `sizeof` to the field, or use a struct's object representation
as a portable instruction format.

**Host assumptions and guard:** the experiment requires 8-bit bytes,
32-bit `unsigned int` value range, equal `unsigned int` and `uint32_t`
object sizes, and a structure exactly the size of a `uint32_t`. It also
checks the actual object representation of all-zero and all-one fields
and every one-hot field value (32 positions). For each, it assigns unsigned
field values to a live, aligned structure and copies the representation
into a separate `uint32_t` with `memcpy`. The expected word is specified
independently from the ISA's bit positions. Matching all positions on the
intended ABIs provides evidence for the assumed 32-bit field mapping, with
no spare bits. It is a host-layout experiment, not a C-standard guarantee
about arbitrary implementations or future compiler settings.

`isa_bitfield_probe` reports the observed size, alignment, and compatibility.
`isa_bitfield_decode` checks the probe before copying a word into a live,
properly aligned structure of equal size. On the supported representation,
all 32 bits belong to unsigned fields and every field bit pattern is valid.
It reads the members normally, validates the extracted fields through
`isa_encode` (which shares validation with `isa_decode`), and checks that
re-encoding a valid candidate reproduces the original word. Null output,
unsupported layout, invalid instructions and representation disagreement
are separate result codes; failures leave the output unchanged. The
`decode_status` member is non-OK only for an invalid instruction.

`memcpy` avoids accessing a `uint32_t` through an incompatible struct
lvalue and avoids alignment hazards from pointer casts. It does not make
bit-field layout portable, and size equality alone is insufficient. This
experiment probes on each call for simplicity; no speed claim is made.
The actual execution engine never calls this decoder. It continues to use
portable shifts and masks and works even if the experiment is unsupported.

Tests compare all 65,536 three-register ADD/MUL combinations, all 16,384
LOAD/STORE register-address combinations, boundary JNZ targets, independent
golden words, invalid words, one-hot words and 4,096 deterministic mixed
words. A separate test build adds an oversized member to the private
structure, exercising the unsupported-layout path without changing the
normal build. It checks that failure preserves output and that the portable
decoder remains independent. Unsupported real host layouts skip the
comparisons but still test the rejection path; disagreement on a compatible
layout fails the suite. Linux x86-64 Clang 17 observed size 4, alignment 4,
and a matching field mapping in both builds. Apple Silicon verification
is a separate local observation, not inferred from Linux results.
