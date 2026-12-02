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

These semantic rules are specified now; the runtime implementing them arrives
in later increments.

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

A future comparison will inspect a C bit-field structure on specific compiler
and target combinations. Bit-field placement, padding, and storage allocation
are implementation-defined, so their observed layout will **never** determine
the canonical ISA format. No incompatible pointer casts or unchecked type
punning will be used.
