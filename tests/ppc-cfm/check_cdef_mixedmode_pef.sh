#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# The control definition fixture of check_cdef_pef.sh with definition resources that reach their routine through a Mixed Mode
# RoutineDescriptor, as the fat definition resources of programs do. Two resources, each run on its own through check_cdef_pef.sh with the same
# arguments and checks:
#   cdef_stub.s: a 68K stub that jumps to a descriptor whose routine is PowerPC code; the PowerPC routine must run natively with the
#                descriptor's procedure information;
#   cdef_fat.s:  a 68K stub that copies a descriptor over itself and falls into it; the descriptor's 68K record names its routine with a
#                relative procDescriptor (an offset from the descriptor), which must be resolved against the descriptor.
#   check_cdef_mixedmode_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -u
HERE=$(dirname "$(realpath "$0")")
MAKE=$1
OUT=$2
shift 2
fail=0
CDEF_SRC="$HERE/cdef_stub.s" CDEF_WHAT="a 68K stub that jumps to a routine descriptor of a PowerPC 'CDEF' draws and hit tests a PowerPC application's control" \
	"$HERE/check_cdef_pef.sh" "$MAKE" "$OUT/stub" "$@" || fail=1
CDEF_SRC="$HERE/cdef_fat.s" CDEF_WHAT="a 68K stub that falls into a fat routine descriptor draws and hit tests a PowerPC application's control through the 68K record's relative routine" \
	"$HERE/check_cdef_pef.sh" "$MAKE" "$OUT/fat" "$@" || fail=1
exit $fail
