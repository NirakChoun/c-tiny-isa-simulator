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

**Not implemented yet:** Program fetch/run loop, function-pointer dispatch,
file loading, command-line simulator, or platform-specific bit-field comparison.
These will arrive in subsequent independently tested commits.

## Architecture contract

See [docs/isa.md](docs/isa.md) for the explicit architectural rules and opcode
encoding. The portable mask-based decoder is authoritative; the eventual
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
```

The demo encodes and decodes known instruction words, but does **not** execute
them. See the tool's output for the exact fields. The execution test suite
exercises actual instruction semantics by supplying individual words and the
program length to `isa_execute_word`; no program file or full simulator CLI
is available yet.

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
