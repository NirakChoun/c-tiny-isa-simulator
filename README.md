# Tiny ISA Simulator (C23)

A deliberately small architectural instruction interpreter written in C. It
models 32-bit instructions, registers, data memory, and program-counter-driven
execution. It is **not** a pipeline, cycle-accurate CPU, or RISC-V emulator.

## Project status

**Increment 01:** The complete six-opcode ISA format and portable, validated
encode/decode API are implemented. Debug and release tests verify the exact
encoded words, invalid operands, canonical encodings, boundaries, and all
65,536 combinations of three-register operands across ADD and MUL.

**Increment 02:** Machine state now has zero-initialized registers and data
memory, a program counter, running/halted/error status, and checked register
and memory accessors. Tests cover every valid register and memory index,
initialization/reset, invalid arguments, unchanged state on error, and
independent machine instances.

**Increment 03:** Single-instruction execution implements all six opcodes,
including modular arithmetic, conditional branches, HALT, PC updates, and
precise error classification. Tests compare the entire architectural state
against independent expected values.

**Increment 04:** A checked function-pointer table dispatches all six opcodes.
The run API fetches from a read-only program, executes branches and loops,
counts successful instructions, and enforces a positive step limit. A complete
in-memory countdown program demonstrates all six instructions.

**Increment 05:** File loading supports hexadecimal machine words, register
and memory initialization records, bounded dynamic storage, line-specific
errors, and transactional replacement of a previously loaded program. Tests
exercise allocation growth, malformed files, and injected allocation and I/O
failures.

**Increment 06:** A separate experimental bit-field decoder probes the host
object layout, compares valid fields and invalid-instruction diagnostics with
the portable decoder, and refuses unsupported layouts. Execution continues
to use the portable decoder.

**Increment 07:** The `tinyisa` command-line simulator loads external programs,
executes them with a configurable instruction budget, reports the final
architectural state, and returns distinct error statuses. End-to-end tests
verify complete stdout, stderr and exit status. Final portfolio documentation
and continuous integration remain for Increment 08.

## Architecture contract

See [docs/isa.md](docs/isa.md) for the explicit architectural rules and opcode
encoding. The portable mask-based decoder is authoritative; the experimental
bit-field decoder is a platform-dependent demonstration only.

## Build and test

Prerequisites: Clang with C23 (or its draft C2x mode) and GNU Make.
On Apple Silicon, use Homebrew LLVM 22 explicitly, especially for sanitizer
builds. The system Apple Clang ASan runtime has hung in the developer's
previous local tests; this is an observed environment issue, not a general
claim about Apple Clang.

```sh
make clean && make -j4 CC="$(brew --prefix llvm@22)/bin/clang" CSTD=c23 CFLAGS=-Werror test
make CC="$(brew --prefix llvm@22)/bin/clang" CSTD=c23 CFLAGS=-Werror demo-debug demo-release
```

On other platforms, use the installed Clang; for older versions that recognize
C23 only as `c2x`, override the standard:

```sh
make clean && make -j4 CC=clang CSTD=c2x CFLAGS=-Werror test
```

`make` builds both configurations; `make debug` and `make release` build
one each. `make test` (also `make check`) executes both test configurations.
`make clean` removes generated files. Object files and automatic header
dependencies live in separate `build/debug/` and `build/release/` trees.
Clean before changing compilers or flags because Make does not track changes
in command-line variable values. `compile_flags.txt` configures clangd for
C23 and the project's include directory and diagnostics.

Strict diagnostics: `-Wall -Wextra -Wpedantic -Wconversion -Wshadow
-Wstrict-prototypes -Werror`. Debug binaries use `-O0 -g` with ASan and UBSan
and non-recovering UBSan; release binaries use `-O2`. Assertions are enabled
in both configurations (`-UNDEBUG`). `CFLAGS`, `CPPFLAGS`, `LDFLAGS`, and
`LDLIBS` are configurable.

Expected test output from each configuration (parallel output may interleave):

```text
PASS: 65608 ISA assertions
PASS: 2071 machine assertions
PASS: 151 execution assertions
PASS: 99 run assertions
PASS: 65628 program assertions
PASS: 9 program fault assertions
PASS: 86268 bit-field assertions
PASS: 4 unsupported-layout assertions
PASS: 49 CLI cases
```

The demo encodes and decodes known instruction words, but does **not** execute
them. See the tool's output for the exact fields. The execution test suite
exercises actual instruction semantics by supplying individual words and the
program length to `isa_execute_word`. The full simulator CLI is described below.

Run the complete in-memory program on Apple Silicon:

```sh
make CC="$(brew --prefix llvm@22)/bin/clang" CSTD=c23 CFLAGS=-Werror run-demo-debug run-demo-release
```

Expected output from each configuration:

```text
HALTED steps=15 pc=8
R1=0 R4=8 M[4]=8
```

The countdown starts at 3 and doubles R4 from 1 on each iteration. Adding
`UINT32_MAX` decrements R1 modulo 2^32. The loop executes three times and
stores 8 in memory word 4 before HALT. The instruction budget includes HALT.

Run the file-loading demonstration from the repository root:

```sh
make CC="$(brew --prefix llvm@22)/bin/clang" CSTD=c23 CFLAGS=-Werror load-demo-debug load-demo-release
```

Both configurations load [examples/countdown.hex](examples/countdown.hex)
and print:

```text
LOADED words=9
HALTED steps=15 pc=8
R1=0 R4=8 M[4]=8
```

The loader uses a unique owner initialized with `{0}`. Copy its initial
machine state (not the owner), borrow its words for execution, and call
`isa_program_destroy` after use. See [the program-file contract](docs/isa.md#program-file-format-and-ownership)
for syntax, limits, error behavior, and ownership details.

## Run the simulator

`make test` builds both CLI binaries and runs their end-to-end tests, in
addition to the eight C unit/regression suites. Use the same compiler and
flags as above, and run the following from the repository root:

```sh
./build/release/tinyisa --help
./build/release/tinyisa --max-steps 15 examples/countdown.hex
```

Expected stdout for the countdown (exit 0, empty stderr):

```text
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

Other examples:

| Program | Expected result |
| --- | --- |
| `examples/arithmetic.hex` | HALT after 4 steps, R4 and M[255] equal 60 |
| `examples/memory.hex` | HALT after 3 steps, R0 and M[0] equal 0x89abcdef |
| `examples/invalid_opcode.hex` | Exit 4, invalid opcode at PC 1, R1 and M[0] equal 42 |
| `examples/infinite_loop.hex` | Exit 4, step limit reached at PC 0 |

The default step budget is 100,000. A positive decimal `--max-steps N`
option overrides it. Usage errors exit 2, load errors exit 3, execution
errors exit 4, and detected stdout failures exit 5. On execution failure,
stdout still includes the final data state and stderr describes the failure.
Every omitted register or memory entry is zero. See the complete
[CLI contract](docs/cli.md) for argument grammar and exact output.

## Bit-field representation experiment

```sh
make CC="$(brew --prefix llvm@22)/bin/clang" CSTD=c23 CFLAGS=-Werror bitfield-demo-debug bitfield-demo-release
```

On the verified Linux x86-64 Clang 17 host, both builds print:

```text
BITFIELD size=4 alignment=4 layout=COMPATIBLE
MATCH 0x00000000 HALT  dst=0 src=0 imm=0
MATCH 0x04200007 LOAD  dst=1 src=0 imm=7
MATCH 0x084000ff STORE dst=2 src=0 imm=255
MATCH 0x0c610002 ADD   dst=3 src=1 imm=2
MATCH 0x10830002 MUL   dst=4 src=3 imm=2
MATCH 0x1440000f JNZ   dst=2 src=0 imm=15
MATCH 0xfc000000 error=INVALID_OPCODE
MATCH 0x04200100 error=MEMORY_OUT_OF_RANGE
```

The Apple Silicon layout must be checked rather than assumed. If the layout is
unsupported, the demo reports the observed size and alignment, then prints a
SKIP line; the normal comparison test reports `PASS: 5 bit-field assertions`
instead of 86,268. The separate oversized-layout regression still runs four
checks. A comparison disagreement on a compatible layout is a test failure.
See [decoder portability](docs/isa.md#decoder-portability) for the precise
representation assumptions. No decoding speed comparison is claimed.

## Development process

Each increment is distributed as an incremental Git patch and a ZIP of changed
files. Apply and inspect a patch, build and test locally on Apple Silicon,
then commit and push only after verifying the results. Sanitizer-clean tests do
not, by themselves, prove that all C behavior is defined.

## Limitations

Architectural word values are unsigned 32-bit values. This project assumes the
implementation provides `uint32_t` (available on the intended Apple Silicon
and tested Linux targets). The instruction format is defined by bit positions,
not by C structure layout or machine endianness.
