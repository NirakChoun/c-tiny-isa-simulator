# Tiny ISA Simulator (C23)

A deliberately small architectural instruction interpreter written in C. It
models 32-bit instructions, registers, data memory, and program-counter-driven
execution. It is **not** a pipeline, cycle-accurate CPU, or RISC-V emulator.

## Project status

**Increment 01:** The complete six-opcode ISA format and portable, validated
encode/decode API are implemented. Debug and release tests verify the exact
encoded words, invalid operands, canonical encodings, boundaries, and all
65,536 combinations of three-register operands across ADD and MUL.

**Not implemented yet:** Machine state, execution, function-pointer dispatch,
file loading, command-line simulator, or platform-specific bit-field comparison.
These will arrive in subsequent independently tested commits.

## Architecture contract

See [docs/isa.md](docs/isa.md) for the explicit architectural rules and opcode
encoding. The portable mask-based decoder is authoritative; the eventual
bit-field decoder is a platform-dependent demonstration only.

## Build and test

Prerequisites: a C23-capable Clang and `make`. Apple Clang versions that recognize
C23 as `-std=c2x` but not yet as `-std=c23` work with the default Makefile.

```sh
make check                 # Debug: ASan + UBSan. Release: -O2.
make demo-debug           # Show six encoded instruction words.
make demo-release
make clean
```

To use compilers that accept the final `c23` standard spelling:

```sh
make clean && make CSTD=c23 check
```

Strict diagnostics: `-Wall -Wextra -Wpedantic -Wconversion -Wshadow
-Wstrict-prototypes`. Debug binaries use `-O0 -g -fsanitize=address,undefined`;
release binaries use `-O2 -DNDEBUG`.

Expected test result (on both builds):

```text
PASS: 65608 ISA assertions
```

The demo encodes and decodes known instruction words, but does **not** execute
them. See the tool's output for the exact fields.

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
