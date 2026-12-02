#!/bin/sh
# Each case verifies the complete process contract, not just matching substrings.
set -eu
if [ "$#" -ne 1 ]; then
    echo 'usage: sh tests/test_cli.sh BINARY' >&2
    exit 1
fi
case "$1" in
    /*) binary=$1 ;;
    *) binary=$PWD/$1 ;;
esac
root=$PWD
work=$(mktemp -d "${TMPDIR:-/tmp}/tinyisa-cli.XXXXXXXX")
trap 'rm -rf "$work"' EXIT
trap 'exit 1' HUP INT TERM
cd "$work"
checks=0

check() {
    name=$1; expected_status=$2; shift 2
    status=0
    "$binary" "$@" >actual.out 2>actual.err || status=$?
    if [ "$status" -ne "$expected_status" ]; then
        printf 'FAIL: %s: exit %s, expected %s\n' "$name" "$status" "$expected_status" >&2
        cat actual.err >&2
        exit 1
    fi
    if ! diff -u expected.out actual.out || ! diff -u expected.err actual.err; then
        printf 'FAIL: %s: output mismatch\n' "$name" >&2
        exit 1
    fi
    checks=$((checks + 1))
}

cat >usage <<'TEXT'
Usage: tinyisa [--max-steps N] [--] FILE
       tinyisa --help
TEXT
cp usage expected.out
: >expected.err
check help 0 --help
: >expected.out
{ echo 'ERROR usage'; cat usage; } >expected.err
check no-arguments 2
check extra-arguments 2 x y
check unknown-option 2 --unknown
check help-with-file 2 --help x
check missing-file-after-separator 2 --
check empty-path 2 ''
check repeated-limit 2 --max-steps 1 --max-steps 2 x
check option-after-file 2 x --max-steps 1
{ echo 'ERROR invalid step limit'; cat usage; } >expected.err
check missing-limit 2 --max-steps
for value in '' 0 000 -1 +1 ' 1' '1 ' 1x 0x10 18446744073709551616 999999999999999999999999999; do
    check invalid-limit 2 --max-steps "$value" x
done
{ echo 'ERROR usage'; cat usage; } >expected.err
check no-file-after-limit 2 --max-steps 1

: >expected.err
cat >expected.out <<'TEXT'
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
TEXT
check countdown-default 0 "$root/examples/countdown.hex"
check countdown-exact-budget 0 --max-steps 15 "$root/examples/countdown.hex"
check maximum-budget 0 --max-steps 18446744073709551615 "$root/examples/countdown.hex"
check leading-zero-budget 0 --max-steps 00015 "$root/examples/countdown.hex"
cp "$root/examples/countdown.hex" 'path with spaces.hex'
check path-with-spaces 0 'path with spaces.hex'
cp "$root/examples/countdown.hex" ./-program.hex
check option-terminator 0 -- -program.hex
check limit-and-terminator 0 --max-steps 15 -- -program.hex

cat >expected.out <<'TEXT'
LOADED words=4
HALTED steps=4 pc=3
STATE (omitted words are zero)
R[1]=0x00000007
R[2]=0x00000005
R[3]=0x0000000c
R[4]=0x0000003c
M[255]=0x0000003c
TEXT
check arithmetic 0 "$root/examples/arithmetic.hex"
cat >expected.out <<'TEXT'
LOADED words=3
HALTED steps=3 pc=2
STATE (omitted words are zero)
R[0]=0x89abcdef
M[0]=0x89abcdef
M[255]=0x89abcdef
TEXT
check memory 0 "$root/examples/memory.hex"
cat >halt.hex <<'TEXT'
0x00000000
TEXT
cat >expected.out <<'TEXT'
LOADED words=1
HALTED steps=1 pc=0
STATE (omitted words are zero)
TEXT
check halt 0 --max-steps 1 halt.hex
# Replace with independently encoded ADD R0,R0,R1, using max+1.
printf 'reg 0 0xffffffff\nreg 1 0x00000001\n0x0c000001\n0x00000000\n' >wrap.hex
cat >expected.out <<'TEXT'
LOADED words=2
HALTED steps=2 pc=1
STATE (omitted words are zero)
R[1]=0x00000001
TEXT
check wrap-to-zero 0 wrap.hex

: >expected.out
printf 'ERROR load code=OPEN_ERROR line=0\n' >expected.err
check missing-file 3 missing.hex
printf '# comment only\n' >empty.hex
printf 'ERROR load code=EMPTY line=0\n' >expected.err
check empty-file 3 empty.hex
printf '# comment\nnot-a-word\n' >bad.hex
printf 'ERROR load code=SYNTAX line=2\n' >expected.err
check malformed-file 3 bad.hex
printf 'reg 32 0x00000001\n0x00000000\n' >bad.hex
printf 'ERROR load code=INDEX_RANGE line=1\n' >expected.err
check invalid-initialization 3 bad.hex
printf '0x100000000\n' >bad.hex
printf 'ERROR load code=NUMBER_RANGE line=1\n' >expected.err
check numeric-overflow 3 bad.hex

cat >expected.out <<'TEXT'
LOADED words=3
STATE (omitted words are zero)
R[1]=0x0000002a
M[0]=0x0000002a
TEXT
printf 'ERROR execution code=INVALID_INSTRUCTION decode=INVALID_OPCODE steps=1 pc=1\n' >expected.err
check invalid-opcode 4 "$root/examples/invalid_opcode.hex"
cat >expected.out <<'TEXT'
LOADED words=1
STATE (omitted words are zero)
TEXT
printf '0x04200100\n' >bad.hex
printf 'ERROR execution code=INVALID_INSTRUCTION decode=MEMORY_OUT_OF_RANGE steps=0 pc=0\n' >expected.err
check invalid-memory 4 bad.hex
printf '0x0c610020\n' >bad.hex
printf 'ERROR execution code=INVALID_INSTRUCTION decode=REGISTER_OPERAND_OUT_OF_RANGE steps=0 pc=0\n' >expected.err
check invalid-register 4 bad.hex
printf '0x00000001\n' >bad.hex
printf 'ERROR execution code=INVALID_INSTRUCTION decode=RESERVED_FIELD steps=0 pc=0\n' >expected.err
check reserved-field 4 bad.hex
printf '0x04000000\n' >bad.hex
printf 'ERROR execution code=PC_OUT_OF_RANGE decode=OK steps=1 pc=1\n' >expected.err
check missing-halt 4 bad.hex
printf 'ERROR execution code=STEP_LIMIT decode=OK steps=1 pc=1\n' >expected.err
check budget-before-fetch 4 --max-steps 1 bad.hex
cat >expected.out <<'TEXT'
LOADED words=1
STATE (omitted words are zero)
R[0]=0x00000001
TEXT
printf 'reg 0 0x00000001\n0x14000001\n' >bad.hex
printf 'ERROR execution code=BRANCH_OUT_OF_RANGE decode=OK steps=0 pc=0\n' >expected.err
check invalid-taken-branch 4 bad.hex
printf 'ERROR execution code=STEP_LIMIT decode=OK steps=3 pc=0\n' >expected.err
check infinite-loop 4 --max-steps 3 "$root/examples/infinite_loop.hex"
printf 'ERROR execution code=STEP_LIMIT decode=OK steps=100000 pc=0\n' >expected.err
check default-budget 4 "$root/examples/infinite_loop.hex"
cat >expected.out <<'TEXT'
LOADED words=2
HALTED steps=2 pc=1
STATE (omitted words are zero)
TEXT
: >expected.err
printf '0x1400ffff\n0x00000000\n' >untaken.hex
check untaken-invalid-target 0 untaken.hex
printf '0x00000000\n0xfc000000\n' >unreachable.hex
sed 's/steps=2 pc=1/steps=1 pc=0/' expected.out >tmp.out
mv tmp.out expected.out
check unreachable-invalid-opcode 0 unreachable.hex

printf 'PASS: %s CLI cases\n' "$checks"
