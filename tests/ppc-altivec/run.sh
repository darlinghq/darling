#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# The AltiVec tests, run in the guest on the files build.sh made:
#
#   DARLING_PPC_CPU=G4 darling shell <path>/run.sh <path of the output directory> G4
#
# and the same with G3. Without DARLING_PPC_CPU the second argument is the processor that is the default of the build.
# Prints PASS and exits with 0 when everything holds.
D=${1:?usage: run.sh <directory of the files of build.sh> G3|G4}
CPU=${2:?usage: run.sh <directory of the files of build.sh> G3|G4}
fails=0

# expect <files> <slice>: the program and its library run from the slices of that processor
expect() {
	local got
	got=$("$D/slices/$1/program" 2>&1)
	if [ "$got" = "program $2 library $2" ]; then
		echo "ok: slices $1: $2"
	else
		echo "FAIL: slices $1: $got, expected $2"
		fails=$((fails + 1))
	fi
}

"$D/ppc_altivec" "$CPU" || fails=$((fails + 1))
if [ "$CPU" = G4 ]; then
	expect all ppc7400
	expect all-g4 ppc7400
else
	expect all ppc750
	expect all-g4 ppc
fi
expect g3-g5 ppc750
expect all-g5 ppc
expect g4 ppc7400

if [ $fails -ne 0 ]; then
	echo "$fails test(s) failed"
	exit 1
fi
echo "PASS, slices and AltiVec on $CPU"
