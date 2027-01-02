#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Checks DARLING_PPC_TRACE (src/startup/mldr/emu/ppc/emu_ppc_trace.h, src/frameworks/Carbon/LaunchCFMApp/cfm_trace.h) in the guest of
# an installed Darling that has ppc in DARLING_EMU_GUESTS:
# - calls: the calls of PEF code to bridge routines, to InterfaceLib's functions and to StdCLib's, with the arguments and the
#   results (the fixtures of tests/ppc-cfm), and the calls of a Mach-O program to the host library bridge (ppc_host_libs of
#   tests/ppc-hostlibs/build.sh, which must be built into the same directory);
# - syscalls: the system calls of a program, with the numbers of the i386 Linux ABI the guest speaks;
# - pcdump: the dump of a program that spins in guest code on two threads and waits in a system call on a third, asked for by
#   the signal mldr reserves and by the interval of pcdump=<seconds>, on every core of the backend (interpreter, cached, jit);
# - nothing is traced, and nothing is written, with DARLING_PPC_TRACE unset.
#
#   run.sh <output directory of build.sh> <scratch directory>
#
# DPREFIX and PATH must name the installation to test, as for `darling shell`. The scratch directory is a directory of the host
# that the guest can write (it sees it as /Volumes/SystemRoot/<path>). Prints a line for each check and PASS or FAIL at the end.
BIN=$(realpath "$1")
WORK=$(realpath -m "$2")
mkdir -p "$WORK"
GUEST_BIN=/Volumes/SystemRoot$BIN
GUEST_WORK=/Volumes/SystemRoot$WORK
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
failures=0

# run <name> <timeout> <environment assignments...> -- <command...>: runs it in the guest, standard output and error in $WORK/<name>.log,
# the trace in $WORK/<name>.trace
run() {
	local name=$1 secs=$2
	shift 2
	local env=()
	while [ "$1" != "--" ]; do env+=("$1"); shift; done
	shift
	: > "$WORK/$name.trace"
	timeout -s KILL "$secs" darling shell env "${env[@]}" "$@" > "$WORK/$name.log" 2>&1
	echo $? > "$WORK/$name.rc"
	darling shutdown > /dev/null 2>&1
}

# expect <name> <file> <extended regular expression> [<count>]: the pattern matches at least <count> (1) lines
expect() {
	local name=$1 file=$2 pattern=$3 count=${4:-1}
	local found
	found=$(grep -c -E -e "$pattern" "$file")
	if [ "$found" -ge "$count" ]; then
		echo "ok   $name"
	else
		echo "FAIL $name: $file has $found lines matching $pattern, wanted $count"
		failures=$((failures + 1))
	fi
}

absent() {
	local name=$1 file=$2 pattern=$3
	if grep -q -E -e "$pattern" "$file"; then
		echo "FAIL $name: $file has a line matching $pattern"
		failures=$((failures + 1))
	else
		echo "ok   $name"
	fi
}

for core in interpreter cached jit; do
	# --- calls: PEF code, through the thunks of imports and the gate of the bridge routines
	run "calls-first-$core" 120 DARLING_PPC_CORE=$core DARLING_PPC_TRACE=calls DARLING_PPC_TRACE_OUT="$GUEST_WORK/calls-first-$core.trace" -- \
		"$LAUNCH" "$GUEST_BIN/toolbox_first.pef"
	t=$WORK/calls-first-$core.trace
	expect "calls-first-$core: the program still ends well" "$WORK/calls-first-$core.log" "first Toolbox call done"
	expect "calls-first-$core: an import of InterfaceLib's images" "$t" '^\[[0-9a-f]+\] call InterfaceLib:TickCount\(0x[0-9a-f]+, .*\) f1=0 lr=0x[0-9a-f]+$'
	expect "calls-first-$core: its result" "$t" '^\[[0-9a-f]+\] call InterfaceLib:TickCount = 0x[0-9a-f]+ \(r4 0x[0-9a-f]+, f1 0\)$'
	expect "calls-first-$core: a StdCLib function with its arguments" "$t" 'call StdCLib:write\(0x1, 0x[0-9a-f]+, 0x18,'
	expect "calls-first-$core: and its result" "$t" 'call StdCLib:write = 0x18 '

	run "calls-port-$core" 120 DARLING_PPC_CORE=$core DARLING_PPC_TRACE=calls DARLING_PPC_TRACE_OUT="$GUEST_WORK/calls-port-$core.trace" -- \
		"$LAUNCH" "$GUEST_BIN/port.pef"
	t=$WORK/calls-port-$core.trace
	expect "calls-port-$core: a bridge routine with its arguments" "$t" 'call InterfaceLib:SetGWorld\(0x2222, 0x3333,'
	expect "calls-port-$core: and its result" "$t" 'call InterfaceLib:SetGWorld = 0x2222$'
	expect "calls-port-$core: another routine" "$t" 'call InterfaceLib:SetPort\(0x1111,'

	# --- calls and syscalls of a Mach-O program: the host library bridge and the system calls
	if [ -x "$BIN/ppc_host_libs" ]; then
		run "host-$core" 120 DARLING_PPC_CORE=$core DARLING_PPC_TRACE=calls,syscalls DARLING_PPC_TRACE_OUT="$GUEST_WORK/host-$core.trace" -- \
			"$GUEST_BIN/ppc_host_libs"
		t=$WORK/host-$core.trace
		expect "host-$core: a host library function" "$t" '^\[[0-9]+\] +host FT_Init_FreeType\(0x[0-9a-f]+,'
		expect "host-$core: and its result" "$t" '^\[[0-9]+\] +host FT_Init_FreeType = 0x0 '
		expect "host-$core: system calls" "$t" '^\[[0-9]+\] +syscall [0-9]+\(0x[0-9a-f]+,' 10
		expect "host-$core: and their results" "$t" '^\[[0-9]+\] +syscall [0-9]+ = 0x[0-9a-f]+$' 10
	fi

	# --- pcdump: by the signal, then by the interval
	run "dump-signal-$core" 120 DARLING_PPC_CORE=$core DARLING_PPC_TRACE=pcdump DARLING_PPC_TRACE_OUT="$GUEST_WORK/dump-signal-$core.trace" -- \
		"$GUEST_BIN/ppc_trace_spin" 3 signal
	t=$WORK/dump-signal-$core.trace
	expect "dump-signal-$core: the program's own signal handler still ends it" "$WORK/dump-signal-$core.log" '^done$'
	expect "dump-signal-$core: one dump" "$t" 'PowerPC program counter dump' 1
	expect "dump-signal-$core: three threads" "$t" '^mldr: PowerPC thread [0-9]+ ' 3
	expect "dump-signal-$core: a thread in guest code, with its function" "$t" '^  pc  0x[0-9a-f]+  ppc_trace_spin`spin_(leaf|middle|top)\+0x[0-9a-f]+$' 2
	expect "dump-signal-$core: and its callers" "$t" '^  #[0-9]+  0x[0-9a-f]+  ppc_trace_spin`spin_(middle|top)\+0x' 2
	expect "dump-signal-$core: the thread that started it" "$t" 'ppc_trace_spin`main\+0x'
	expect "dump-signal-$core: a thread in a system call" "$t" 'is in mldr, in system call 0x3$'
	expect "dump-signal-$core: their registers" "$t" '^  ctr 0x[0-9a-f]+  cr 0x[0-9a-f]+ ' 3
	expect "dump-signal-$core: the stack pointer with its mapping" "$t" '^  (r[0-9]+, )*r1(, r[0-9]+)* +0x[0-9a-f]{8}  .+$' 3
	absent "dump-signal-$core: no stop for the program" "$WORK/dump-signal-$core.log" 'stopped on'

	run "dump-interval-$core" 120 DARLING_PPC_CORE=$core DARLING_PPC_TRACE=pcdump=1 DARLING_PPC_TRACE_OUT="$GUEST_WORK/dump-interval-$core.trace" -- \
		"$GUEST_BIN/ppc_trace_spin" 4
	t=$WORK/dump-interval-$core.trace
	expect "dump-interval-$core: dumps at the interval" "$t" 'PowerPC program counter dump' 2
	expect "dump-interval-$core: the program ends with its alarm" "$WORK/dump-interval-$core.log" '^done$'
done

# --- nothing traced, nothing written, and a word that names no option is reported
run "off" 60 DARLING_PPC_TRACE_OUT="$GUEST_WORK/off.trace" -- "$GUEST_BIN/ppc_trace_spin" quick
expect "off: the program runs" "$WORK/off.log" '^quick$'
absent "off: no trace output" "$WORK/off.trace" '.'
run "unknown" 60 DARLING_PPC_TRACE=bogus -- "$GUEST_BIN/ppc_trace_spin" quick
expect "unknown: an unknown option is reported" "$WORK/unknown.log" 'DARLING_PPC_TRACE: unknown option "bogus" ignored'
expect "unknown: and the program runs" "$WORK/unknown.log" '^quick$'

if [ "$failures" -eq 0 ]; then echo PASS; else echo "FAIL ($failures)"; exit 1; fi
