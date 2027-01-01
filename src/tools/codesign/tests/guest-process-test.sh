#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling contributors
#
# Test of `codesign` with process ids, to run in a Darling guest or on macOS (the expected values were observed on macOS 26.7.3).
#
# usage: guest-process-test.sh <program> <empty scratch directory>
#
# <program> is an unsigned program that waits until it is killed, for example: int main(void) { for (;;) pause(); }
# On a Mac with Apple silicon it has to be signed to run at all; the cases for unsigned programs are skipped there.

set -u
PROGRAM=${1:?usage: $0 <program> <scratch directory>}
WORK=${2:?usage: $0 <program> <scratch directory>}
codesign=${CODESIGN:-codesign}
failures=0
pid=

fail() { echo "FAIL: $1"; failures=$((failures + 1)); }

# expect NAME STATUS PATTERN ARGUMENTS...: codesign ends with STATUS and says PATTERN (empty: says nothing)
expect() {
	name=$1; status=$2; pattern=$3; shift 3
	"$codesign" "$@" > out.txt 2>&1
	got=$?
	if [ $got -eq "$status" ] && { [ -n "$pattern" ] && grep -q -- "$pattern" out.txt || [ -z "$pattern$(cat out.txt)" ]; }; then
		echo "ok: $name"
	else
		fail "$name: status $got: $(head -3 out.txt)"
	fi
}

# start FILE: runs a copy of FILE as ./running, with its process id in $pid
start() {
	stop
	cp "$1" new && mv -f new running
	./running > /dev/null 2>&1 &
	pid=$!
	sleep 1
}
stop() { [ -n "$pid" ] && { kill -9 $pid; wait $pid; } 2> /dev/null; pid=; }
# replace FILE: puts a copy of FILE in the place of ./running, which the process keeps running
replace() { cp "$1" new && mv -f new running; }

if [ -n "$(ls -A "$WORK" 2> /dev/null)" ]; then echo "$WORK is not empty" >&2; exit 2; fi
mkdir -p "$WORK" && cp "$PROGRAM" "$WORK/program" && cd "$WORK" || exit 2
trap stop EXIT
for name in one two; do
	cp program $name
	"$codesign" -f -s - -i org.test.$name $name 2> /dev/null
done
changed='the code on disk does not match what is running'
unsatisfied='test-requirement: code failed to satisfy specified code requirement(s)'

start one
expect "a process" 0 "" --verify $pid
expect "a process with -v" 0 "" -v $pid
expect "a process with --deep and --strict" 0 "" --verify --deep --strict $pid
expect "a process after a plus sign" 0 "" --verify +$pid
for message in "dynamically valid" "valid on disk" "satisfies its Designated Requirement"; do
	expect "-vv reports: $message" 0 "^$pid: $message\$" -vv $pid
done
expect "a satisfied requirement" 0 "" --verify '-R=identifier "org.test.one"' $pid
expect "a satisfied requirement is reported with -vv" 0 "^$pid: explicit requirement satisfied\$" -vv '-R=identifier "org.test.one"' $pid
expect "an unsatisfied requirement" 3 "$unsatisfied" --verify '-R=identifier "org.test.two"' $pid
expect "display names the program" 0 "^Executable=.*/running\$" -d $pid
expect "display shows its signature" 0 "^Identifier=org.test.one\$" -dv $pid
expect "display with a plus sign" 0 "^Identifier=org.test.one\$" -dv +$pid

# a number is a process also if there is a file with that name, except when signing
cp two $pid
expect "a file named like the process" 0 "^Identifier=org.test.one\$" -dv $pid
expect "a file named like the process, given as a path" 0 "^Identifier=org.test.two\$" -dv ./$pid
cp two 99999999
expect "a file named like no process" 1 "^99999999: No such process\$" --verify 99999999
expect "signing takes a number as a path" 0 "replacing existing signature" -f -s - 99999999
cp two 1two
expect "a file whose name begins with a digit" 1 "^1two: " --verify 1two
cp two 0
expect "0 is a path" 0 "" --verify 0
expect "a number that is too large" 1 "^99999999999: No such process\$" --verify 99999999999
expect "a process that is not there after one that is" 1 "^99999999: No such process\$" --verify $pid 99999999

replace two
expect "the new file is valid" 0 "" --verify running
expect "another valid file in the place of the program" 1 "^$pid: $changed\$" --verify $pid
expect "the same with -vv" 1 "^$pid: $changed\$" -vv $pid
expect "the same with a requirement that the file satisfies" 1 "^$pid: $changed\$" --verify '-R=identifier "org.test.two"' $pid
expect "the same with a requirement that the process satisfied" 1 "^$pid: $changed\$" --verify '-R=identifier "org.test.one"' $pid
echo text > text
replace text
expect "a file that is not a program in its place" 1 "^$pid: " --verify $pid
rm -f running
expect "no file in its place" 1 "^$pid: " --verify $pid

start one
cat two > running
expect "the file written over with another valid program" 1 "^$pid: $changed\$" --verify $pid

ended=$pid
stop
expect "a process that has ended" 1 "^$ended: No such process\$" --verify $ended
expect "display of a process that has ended" 1 "^$ended: No such process\$" -d $ended

# the kernel of macOS ends such a process, so that there is none to check
cp one damaged
printf X | dd of=damaged bs=1 seek=900 conv=notrunc 2> /dev/null
start damaged
expect "a program that was changed before it started" 1 "^$pid: " --verify $pid
replace one
expect "the unchanged file in its place, which has the same hash" 1 "^$pid: " --verify $pid

if "$codesign" --verify program 2> /dev/null; then
	echo "skipped: unsigned programs"
else
	start program
	expect "an unsigned program" 1 "^$pid: code object is not signed at all\$" --verify $pid
	replace one
	expect "a valid file in the place of an unsigned program" 1 "^$pid: code object is not signed at all\$" --verify $pid
	expect "the same after a plus sign" 1 "^+$pid: code object is not signed at all\$" --verify +$pid
	expect "the same with a requirement that the file satisfies" 1 "^$pid: code object is not signed at all\$" --verify '-R=identifier "org.test.one"' $pid
fi

[ $failures -eq 0 ] && echo PASS || { echo "$failures failures"; exit 1; }
