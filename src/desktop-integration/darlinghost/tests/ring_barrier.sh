#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Usage: ring_barrier.sh INCLUDE_DIR. Two cases on the compiler barrier at the end of dh_shared_out. Nothing is executed.
# Without the barrier clang may take a record from shared memory a second time, after the caller has checked its private copy. It does so
# when it hands the record on by value (seen with clang 17, arm64, -O2), and only the compiler's output shows it.
# It knows today's shape of that second copy. After a compiler change, check that this script still catches a second copy (plant one in the ring and run it).
set -uo pipefail
src='#include "dh_ring.h"
typedef struct { uint32_t n, off[40]; } rec;
void sink(rec r);
int copied(const uint8_t *shared, uint32_t i) { rec t; dh_shared_out(&t, shared, sizeof t); if (t.off[i % 40] > 24) return -1; sink(t); return 0; }
int peeked(uint32_t *h, uint32_t *t, void *shared, uint32_t i) {
	dh_ring r; rec x; uint32_t l, n;
	if (dh_ring_init_bytes(&r, DH_RING_CONSUMER, h, t, shared, 4096, sizeof x) || dh_ring_peek(&r, &x, &l, &n) || !n || x.off[i % 40] > 24) return -1;
	sink(x); return (int)l;
}'
ir=$(perl -e 'alarm 60; exec @ARGV' clang -arch arm64 -std=c11 -O2 -S -emit-llvm -I"$1" -x c - -o - <<<"$src") || { echo "FAIL barrier: compile: got $?, want 0"; exit 1; } # arch-lint: guest
# Per function: how many memcpy calls read through the parameter, and whether the last one before sink() reads a local (an alloca) or not.
out=$(awk '/^define/ { f = $0; sub(/^[^@]*@/, "", f); sub(/\(.*/, "", f); split("", loc); n = 0; from = "none" }
	/= alloca/ { loc[$1] = 1 }
	/@llvm\.memcpy/ { s = $0; sub(/, i64 [0-9]+, i1.*/, "", s); sub(/.* /, "", s); if (s == "%0") n++; from = (s in loc) ? "private" : "shared" }
	/@sink\(/ && !/^declare/ { print f, n, from }' <<<"$ir")
bad=0
check() { if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: got $2, want $3"; bad=1; fi; }
check "barrier: no memcpy reads shared memory in dh_shared_out" "$(awk '$1 == "copied" { print $2 }' <<<"$out")" 0
check "barrier: the record passed on after dh_ring_peek comes from its copy" "$(awk '$1 == "peeked" { print $3 }' <<<"$out")" private
exit $bad
