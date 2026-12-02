# Command-line interface contract

Run from the repository root, or supply a path relative to the current working
directory or an absolute path. The executable is `build/debug/tinyisa` or
`build/release/tinyisa`.

```text
Usage: tinyisa [--max-steps N] [--] FILE
       tinyisa --help
```

`--help` is accepted alone. The optional `--max-steps` must precede the file
(and `--`, if present). Its argument is a nonempty ASCII decimal string in
1..18446744073709551615 inclusive; leading zeroes are accepted, but signs,
spaces, suffixes and hexadecimal are not. Default: 100000 instructions,
including HALT. `--` ends option processing; use it for paths beginning with
`-`. Exactly one nonempty file path is required. There is no stdin special
case, interactive mode or per-step tracing. Files use the format in
[isa.md](isa.md#program-file-format-and-ownership).

## Output and exit status

Every line ends with LF; values are decimal except eight-digit lowercase
hexadecimal data words, with a `0x` prefix. No timestamps, absolute paths,
compiler details or OS-specific error messages enter the output. The process
exit codes below are the CLI contract on the supported macOS/Linux hosts.

| Event | Stream | Exact line (placeholders in braces) | Exit |
| --- | --- | --- | --- |
| Help | stdout | Both usage lines above | 0 |
| Invalid arguments | stderr | `ERROR usage` followed by both usage lines | 2 |
| Invalid budget | stderr | `ERROR invalid step limit` followed by both usage lines | 2 |
| Load failure | stderr | `ERROR load code={load_code} line={line}` | 3 |
| Successful load | stdout | `LOADED words={length}` | continues |
| HALT | stdout | `HALTED steps={steps} pc={pc}` | 0 |
| Execution failure | stderr | `ERROR execution code={exec_code} decode={decode_status} steps={steps} pc={pc}` | 4 |
| State header | stdout | `STATE (omitted words are zero)` | continues |
| Nonzero register | stdout | `R[{index}]=0x{word}` | continues |
| Nonzero memory word | stdout | `M[{index}]=0x{word}` | continues |
| Detected stdout failure | stderr | `ERROR output` | 5 |

Load and execution code names are exactly those returned by the existing
`isa_load_code_name`, `isa_exec_code_name` and `isa_status_name` functions.
Line zero denotes a file-level error. No stdout is emitted for argument or
load errors. For every loaded program, the stdout load line is followed by
HALT (if successful) and the state header, then every nonzero register in
ascending index order, then every nonzero memory word in ascending address
order. Zero entries are omitted, even if explicitly initialized. The dump
represents the complete final architectural data; PC and successful step
count are in the HALT or execution-error line. On execution failure the state
is preserved after the last successful instruction. Decode status is `OK`
for errors not caused by instruction decoding. Ordering within each stream
is fixed, but stdout/stderr interleaving is not part of the contract. Output
failure takes precedence over the otherwise selected status if detected by
stdio; external termination (e.g. SIGPIPE) is outside the contract.

## Example

```sh
./build/release/tinyisa --max-steps 15 examples/countdown.hex
```

stdout (stderr empty, exit 0):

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

Four LOADs initialize registers 1 through 4, three iterations of MUL, ADD,
JNZ consume nine steps, STORE consumes one, and HALT consumes one. R1 reaches
zero and the accumulator reaches 8; memory word 4 becomes 8. Every other
register and memory word is zero except the explicitly listed words.

`tests/test_cli.sh` checks exact stdout, stderr and exit status independently
for success, execution errors, malformed input and argument boundaries.
It uses a private temporary directory and runs for both build configurations.
