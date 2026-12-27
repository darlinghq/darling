#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling contributors
#
# Test of `codesign --verify -R`, to run in a Darling guest or on macOS (the expected values were observed on macOS 26.7.3).
#
# usage: guest-requirement-test.sh <darlingserver tests/fixtures/codesign directory> <empty scratch directory>

set -u
FIXTURES=${1:?usage: $0 <fixtures directory> <scratch directory>}
WORK=${2:?usage: $0 <fixtures directory> <scratch directory>}
codesign=${CODESIGN:-codesign}
failures=0

# expect NAME STATUS PATTERN ARGUMENTS...: codesign ends with STATUS and says PATTERN (empty: says nothing)
expect() {
	name=$1; status=$2; pattern=$3; shift 3
	"$codesign" "$@" > "$WORK/out.txt" 2>&1
	got=$?
	if [ $got -eq "$status" ] && { [ -n "$pattern" ] && grep -q -- "$pattern" "$WORK/out.txt" || [ -z "$pattern$(cat "$WORK/out.txt")" ]; }; then
		echo "ok: $name"
	else
		echo "FAIL: $name: status $got: $(head -3 "$WORK/out.txt")"
		failures=$((failures + 1))
	fi
}

if [ -n "$(ls -A "$WORK" 2> /dev/null)" ]; then echo "$WORK is not empty" >&2; exit 2; fi
mkdir -p "$WORK"
unsatisfied='test-requirement: code failed to satisfy specified code requirement(s)'
good='identifier "org.test.requirement"'
bad='identifier "org.test.other"'
code=$WORK/code
cp "$FIXTURES/unsigned" "$code"
"$codesign" -f -s - -i org.test.requirement "$code" 2> /dev/null

expect "a satisfied requirement" 0 "" --verify "-R=$good" "$code"
expect "an unsatisfied requirement" 3 "$unsatisfied" --verify "-R=$bad" "$code"
expect "the text as an argument of its own" 3 "$unsatisfied" --verify -R "=$bad" "$code"
expect "the long option" 3 "$unsatisfied" --verify --test-requirement "=$bad" "$code"
expect "the long option with its value" 3 "$unsatisfied" --verify "--test-requirement==$bad" "$code"
expect "-R after another short option" 3 "$unsatisfied" "-vR=$bad" "$code"
expect "the last requirement counts" 0 "" --verify "-R=$bad" "-R=$good" "$code"
expect "a satisfied requirement is reported with -vv" 0 "explicit requirement satisfied" -vv "-R=$good" "$code"

echo "$good" > "$WORK/good.txt"
echo "$bad" > "$WORK/bad.txt"
# the compiled form of: identifier "abcd"
printf '\372\336\014\000\000\000\000\030\000\000\000\001\000\000\000\002\000\000\000\004abcd' > "$WORK/abcd.bin"
expect "a satisfied requirement in a file" 0 "" --verify -R "$WORK/good.txt" "$code"
expect "an unsatisfied requirement in a file" 3 "$unsatisfied" --verify -R "$WORK/bad.txt" "$code"
expect "an unsatisfied compiled requirement" 3 "$unsatisfied" --verify -R "$WORK/abcd.bin" "$code"
cp "$FIXTURES/unsigned" "$WORK/abcd"
"$codesign" -f -s - -i abcd "$WORK/abcd" 2> /dev/null
expect "a satisfied compiled requirement" 0 "" --verify -R "$WORK/abcd.bin" "$WORK/abcd"

hash=$("$codesign" --display --verbose=4 "$code" 2>&1 | sed -n 's/^CDHash=//p')
expect "the code directory hash" 0 "" --verify --deep --strict "-R=cdhash H\"$hash\"" "$code"
expect "another code directory hash" 3 "$unsatisfied" --verify --deep --strict '-R=cdhash H"0000000000000000000000000000000000000000"' "$code"
fat=$("$codesign" --display --verbose=4 "$FIXTURES/fat-adhoc" 2>&1 | sed -n 's/^CDHash=//p' | head -1)
expect "every slice has to satisfy the requirement" 3 "$unsatisfied" --verify "-R=cdhash H\"$fat\"" "$FIXTURES/fat-adhoc"

expect "a requirement with a syntax error" 1 "invalid or corrupted code requirement" --verify '-R=nonsense here' "$code"
expect "an empty requirement" 1 "invalid or corrupted code requirement" --verify '-R=' "$code"
expect "a requirement file that is not there" 1 "invalid requirement specification" --verify -R "$WORK/none" "$code"
expect "-R needs a value" 2 "R" --verify -R

# only code that is valid is measured by the requirement, and a failure of the code itself wins over status 3
expect "code that is not there" 1 "No such file" --verify "-R=$bad" "$code" "$WORK/none"
printf X | dd of="$code" bs=1 seek=4096 conv=notrunc 2> /dev/null
expect "changed code with a satisfied requirement" 1 "$code" --verify "-R=$good" "$code"
expect "changed code with an unsatisfied requirement" 1 "$code" --verify "-R=$bad" "$code"

[ $failures -eq 0 ] && echo PASS || { echo "$failures failures"; exit 1; }
