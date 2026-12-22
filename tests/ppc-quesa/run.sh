#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds the Quesa tests (build.sh) and runs them in the guest: the load test and the render test of Quesa's OpenGL renderer into
# a memory pixmap. Needs a Darling installed with DARLING_PPC, the `darling` command on PATH (DPREFIX set) and a host with an OpenGL
# implementation reachable through EGL (a software one is enough); the render test skips (exit 77) when there is none.
#
#   run.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<installed Darling root>]
set -u
HERE=$(dirname "$(realpath "$0")")
OUT=$(realpath -m "$3")
"$HERE/build.sh" "$@" || exit 1
fail=0
for t in quesa_load quesa_render; do
	darling shell "/Volumes/SystemRoot$OUT/$t" </dev/null > "$OUT/$t.out" 2> "$OUT/$t.err"
	rc=$?
	tail -n 1 "$OUT/$t.out"
	case $rc in
	0) echo "PASS: $t" ;;
	77) echo "SKIP: $t" ;;
	*) echo "FAIL: $t (exit $rc)"; cat "$OUT/$t.out"; fail=1 ;;
	esac
done
exit $fail
