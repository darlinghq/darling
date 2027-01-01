#!/bin/sh
# Copyright (C) 2026 Lubos Dolezel
# cgl_renderer_accelerated.sh <x86_64 program> <other program>... : run with $DARLING_RUNNER, each must report the renderer
# that the x86_64 one does. Skipped (77) where x86_64 has no accelerated renderer (no graphics card to find).
expected=$($DARLING_RUNNER "$1") || { echo "FAIL $1: $expected"; exit 1; }
echo "$1: $expected"
case $expected in
	"accelerated 1,"*) ;;
	*) echo "SKIP no accelerated renderer here"; exit 77 ;;
esac
shift
status=0
for program; do
	got=$($DARLING_RUNNER "$program")
	echo "$program: $got"
	[ "$got" = "$expected" ] || { echo "FAIL $program differs from x86_64"; status=1; }
done
exit $status
