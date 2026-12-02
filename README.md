# Tiny ISA Simulator

[![CI](https://github.com/NirakChoun/c-tiny-isa-simulator/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/NirakChoun/c-tiny-isa-simulator/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

A small instruction-set simulator written in C23. It defines a six-instruction, 32-bit ISA, then encodes, decodes, loads and executes programs for it, with every architectural rule checked and tested.

I built it to understand what a CPU does at the architectural level (fetch, decode, execute, update the program counter) and to practice writing careful C: fixed-width integers, bit fields, function-pointer dispatch, ownership of dynamic memory and precise error handling.

It is an **architectural** model: no pipeline, caches or cycle timing, and not RISC-V.

```console
$ ./build/release/tinyisa --max-steps 15 examples/countdown.hex
LOADED words=9
HALTED steps=15 pc=8
STATE (omitted words are zero)
R[2]=0xffffffff
R[3]=0x00000002
R[4]=0x00000008
M[0]=0x00000003
M[1]=0xffffffff
M[2]=0x00000002
M[3]=0x00000001
M[4]=0x00000008
```

That program computes 2³ with a loop, using all six instructions.

## Features

- Six-opcode, 32-bit ISA with an exact written specification
- Portable encoder/decoder using shifts and masks, which rejects non-canonical and invalid words
- Machine state with 32 registers, 256 data words, a program counter, and running/halted/error status
- Execution through a function-pointer dispatch table, with a step budget to stop infinite loops
- Text program loader with line-numbered errors and safe, growing dynamic storage
- Command-line simulator with distinct exit codes for usage, load, execution and output errors
- An experiment comparing C bit-field decoding against the portable decoder

## Getting started

### Requirements

- Clang with C23 support (or GCC 13+, using `CSTD=c2x`)
- GNU Make and a POSIX shell
- Sanitizer runtime libraries for debug builds

### Build and test

```sh
git clone https://github.com/NirakChoun/c-tiny-isa-simulator.git
cd c-tiny-isa-simulator
make test
```

`make test` builds a debug version (AddressSanitizer + UBSan) and a release version (`-O2`), and runs every test suite against both.

```sh
# macOS (Homebrew LLVM)
make CC="$(brew --prefix llvm)/bin/clang" CFLAGS=-Werror test

# Ubuntu 24.04
make CC=clang-18 CSTD=c2x CFLAGS=-Werror test
```

Run `make clean` after changing the compiler or flags. On my Mac, Apple's system Clang hung when running AddressSanitizer builds, so I use Homebrew LLVM.

## Usage

```text
tinyisa [--max-steps N] [--] FILE
tinyisa --help
```

The default step budget is 100,000 instructions (HALT counts as a step). On success, the simulator prints the final non-zero registers and memory words.

| Exit code | Meaning |
|---|---|
| 0 | Program halted normally |
| 2 | Usage error |
| 3 | Load error (bad file, syntax, limits) |
| 4 | Execution error (invalid instruction, bad branch, step limit) |
| 5 | Writing output failed |

On an execution error, stdout still shows the final state, and stderr says what went wrong:

```console
$ ./build/release/tinyisa examples/invalid_opcode.hex
ERROR execution code=INVALID_INSTRUCTION decode=INVALID_OPCODE steps=1 pc=1
LOADED words=3
STATE (omitted words are zero)
R[1]=0x0000002a
M[0]=0x0000002a
```

The example programs are `arithmetic.hex`, `memory.hex`, `countdown.hex`, `invalid_opcode.hex` and `infinite_loop.hex` in [examples/](examples/). See [docs/cli.md](docs/cli.md) for the exact CLI contract.

## The ISA

```text
 31        26 25     21 20     16 15                0
+------------+---------+---------+-------------------+
|   opcode   |   dst   |   src   |     immediate     |
+------------+---------+---------+-------------------+
    6 bits     5 bits    5 bits        16 bits
```

| Opcode | Instruction | Meaning |
|---|---|---|
| 0 | `HALT` | Stop successfully |
| 1 | `LOAD dst, imm` | `R[dst] = M[imm]` |
| 2 | `STORE dst, imm` | `M[imm] = R[dst]` |
| 3 | `ADD dst, src, imm` | `R[dst] = R[src] + R[imm]` (mod 2³²) |
| 4 | `MUL dst, src, imm` | `R[dst] = R[src] * R[imm]` (mod 2³²) |
| 5 | `JNZ dst, imm` | If `R[dst] != 0`, jump to instruction `imm` |

For `ADD` and `MUL`, `imm` is a register number, not a constant. Unused fields must be zero, and opcodes 6–63 are invalid. A failing instruction changes nothing except putting the machine into the error state. Running off the end of the program without `HALT` is an error, not success.

Full rules, including error behavior: [docs/isa.md](docs/isa.md).

## Program files

Programs are plain text, one record per line, with `#` comments:

```text
# Registers and memory can be initialized before the first instruction.
reg 1 0x00000005
mem 0 0x0000002a
0x04200000    # LOAD R1, M[0]
0x00000000    # HALT
```

Values must be `0x` plus exactly eight hex digits. There's no assembler: instructions are raw machine words. The loader checks syntax and limits, and the executor checks each instruction when it runs. Line-specific load errors report the line number.

## Bit-field experiment

C bit-fields look like a natural way to decode instructions, but their layout is chosen by the compiler, not the C standard. `bitfield_demo` checks the host's actual layout first. If it's compatible, it compares the bit-field decoder against the portable decoder on 86,268 checks; if not, it skips the comparison and says why.

```sh
make release && ./build/release/bitfield_demo
```

On Linux x86-64, both decoders agree on every check. The simulator itself always uses the portable decoder.

## Project structure

```text
include/tinyisa/   Public headers: isa, machine, execute, program, bitfield
src/               Encoder/decoder, machine state, executor, loader, bit-field experiment
tools/             tinyisa CLI and smaller demos
tests/             Unit tests, fault injection, CLI tests
examples/          Sample programs
docs/              ISA specification and CLI contract
```

## Testing

- **Encoder/decoder:** golden encodings, every invalid case, and all 65,536 register combinations for `ADD` and `MUL`
- **Machine and executor:** every valid register and memory index, each instruction checked against independently computed full machine state, branches and step limits
- **Loader:** malformed files, line limits, buffer growth up to 65,536 words, plus injected allocation and I/O failures
- **CLI:** 49 end-to-end cases comparing exact stdout, stderr and exit codes
- **CI:** debug and release on Ubuntu 24.04 with Clang 18 and `-Werror`

Measured with gcov (GCC 13), the tests cover 93% of lines in `src/` and the CLI. Most of the rest is unreachable defensive code and name lookups for rarely used error codes.

## Limitations

- Architectural model only: no pipeline, caches, timing or interrupts
- No assembler or labels; programs are raw hex words
- Unsigned 32-bit arithmetic only; no signed operations or flags
- The bit-field experiment depends on the compiler's layout and is only a demonstration

## License

[MIT](LICENSE)
