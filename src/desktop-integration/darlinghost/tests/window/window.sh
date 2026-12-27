#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Window channel unit proofs: one section per piece (shm, evq, proto), each with its mutations.
# Usage: window.sh [--host arm64|x86_64] [--san address|thread|undefined] [--no-mut] [section...]   default: every section
# Prints one line per case (ok, or FAIL name), then one line per mutation (caught, or NOT CAUGHT). Exit 1 if any case failed, a case count
# differs from the expected one, or a mutation was not caught. A mutation is caught only if the test exits 1 and prints "FAIL <case>": a signal
# (rc 128 and up, rc 137 included) is a harness error. Each mutation is built in a fresh directory, never over a built file.
set -uo pipefail
D="$(cd "$(dirname "$0")/../.." && pwd)"; REPO="$(cd "$D/../../.." && pwd)"
. "$REPO/src/startup/mldr/macos/host/host_arch.sh"
ARCH=$HOST_ARCH; SAN=(); MUTS=1; SECTIONS=()
usage() { echo "usage: window.sh [--host arm64|x86_64] [--san address|thread|undefined] [--no-mut] [shm|evq|proto]..." >&2; exit 2; }
while [ $# -gt 0 ]; do
	case "$1" in
	--host) shift; ARCH=${1:-}; case "$ARCH" in arm64 | x86_64) ;; *) usage ;; esac ;;
	--san) shift; case "${1:-}" in address | thread | undefined) SAN=(-fsanitize="$1" -g) ;; *) usage ;; esac ;;
	--no-mut) MUTS=0 ;;
	shm | evq | proto) SECTIONS+=("$1") ;;
	*) usage ;;
	esac
	shift
done
[ ${#SECTIONS[@]} -gt 0 ] || SECTIONS=(shm evq proto)
RUN="$(mktemp -d "${TMPDIR:-/tmp}/dh-window-$ARCH.XXXXXX")" || exit 2
trap 'rm -rf "$RUN"' EXIT
SRC="$RUN/src"; mkdir "$SRC" && cp "$D"/include/*.h "$D"/provider/window/*.h "$D"/tests/window/*.c "$SRC/" 2> /dev/null
MUT="$D/../macos-bridge/mutate.py"
export ASAN_OPTIONS=detect_leaks=0
bad=0; n=0
CF=(-arch "$ARCH" -std=c11 -O2 -Wall -Wextra -Werror)
bounded() { perl -e 'alarm shift; exec @ARGV' "$@"; }
# case_expect: cases a section prints; a wrong count (a test that stopped early) fails the run
build() { local dir=$1 test=$2; shift 2; clang "${CF[@]}" -I"$dir" "$@" "$dir/$test.c" -o "$dir/$test" 2> "$dir/build.log"; }
section() { # name test expected_cases
	local name=$1 t=$2 want=$3 out="$RUN/out-$1" rc
	echo "== $name ($ARCH${SAN[*]:+ ${SAN[*]}})"
	build "$SRC" "$t" ${SAN[@]+"${SAN[@]}"} -lpthread || { echo "FAIL build $name: $(head -5 "$SRC/build.log")"; bad=$((bad + 1)); return; }
	bounded 300 "$SRC/$t" > "$out" 2>&1; rc=$?
	cat "$out" | grep -v '^ok ' | grep -v '_test: ok'
	local got; got=$(grep -c '^ok ' "$out"); n=$((n + got))
	[ $rc -eq 0 ] && [ "$got" -eq "$want" ] || { echo "FAIL $name: exit $rc, $got ok cases, expected $want"; bad=$((bad + 1)); }
	grep -q '^FAIL ' "$out" && bad=$((bad + 1))
	echo "$name: $got cases ok"
}
nm=0
mut() { # test file expect old new [old new]: one mutation, built fresh
	[ $MUTS = 1 ] || return 0
	local t=$1 file=$2 expect=$3; shift 3; local dir="$RUN/mut-$((++nm))" rc
	python3 -I "$MUT" "$SRC" "$dir" "$file" "$@" || { echo "FAIL harness: mutation $nm does not apply"; bad=$((bad + 1)); return; }
	build "$dir" "$t" -lpthread || { echo "NOT CAUGHT (does not build): $expect"; bad=$((bad + 1)); return; }
	bounded 300 "$dir/$t" > "$dir/out" 2>&1; rc=$?
	if [ $rc -eq 1 ] && grep -q "^FAIL $expect" "$dir/out"; then echo "caught: $expect"
	else echo "NOT CAUGHT: $expect (rc $rc)"; bad=$((bad + 1)); fi
}
for s in "${SECTIONS[@]}"; do
	case $s in
	shm)
		section shm shm_test 67
		mut shm_test dh_window_shm.h "16 rects: those pixels" 'int full = n_rects == 0 ||' 'int full = 1 ||'
		mut shm_test dh_window_shm.h "a new width alone" '|| cw != w || ch != h ||' '|| ch != h ||'
		mut shm_test dh_window_shm.h "a new height alone" '|| cw != w || ch != h ||' '|| cw != w || ch == 12345u ||'
		mut shm_test dh_window_shm.h "a new scale copies the whole frame" '|| cs != d->scale_pct || cw == 0' '|| cs == 12345u || cw == 0'
		mut shm_test dh_window_shm.h "a present holds the lock during the copy" '	uint32_t ds = dhw_stride(max_w), ss = sp * 4;' '	dhw_unlock(r, DHW_LOCK_GUEST); uint32_t ds = dhw_stride(max_w), ss = sp * 4;'
		mut shm_test dh_window_shm.h "take while the lock is held" 'if (!dhw_lock_try(r, DHW_LOCK_PROVIDER)) return DHW_BUSY;' ''
		mut shm_test dh_window_shm.h "take: box past the frame is clipped" '	if (f.x1 > f.w) f.x1 = f.w;
	if (f.y1 > f.h) f.y1 = f.h;
' ''
		mut shm_test dh_window_shm.h "take reads every shared field exactly once" 'f.w = DHW_LOAD(&r->w); f.h' 'f.w = DHW_LOAD(&r->w); (void)DHW_LOAD(&r->w); f.h'
		mut shm_test dh_window_shm.h "merged presents" 'if (notify) DHW_STORE(&r->notify, DHW_LOAD(&r->notify) | 1u);' 'DHW_STORE(&r->notify, notify ? 1u : 0u);'
		mut shm_test dh_window_shm.h "hostile present: buffer one byte short" '> src_bytes) return DH_E_INVAL;' '> (uint64_t)src_bytes + 1) return DH_E_INVAL;'
		mut shm_test dh_window_shm.h "hostile present: rect x + w past the frame" '(int64_t)q->x + q->w > w' '(int64_t)q->x > w'
		mut shm_test dh_window_shm.h "garbage written while the provider holds" '__atomic_compare_exchange_n(&r->lock, &e, DHW_LOCK_FREE, 0, __ATOMIC_RELEASE, __ATOMIC_RELAXED);' '(void)e; __atomic_store_n(&r->lock, DHW_LOCK_FREE, __ATOMIC_RELEASE);'
		mut shm_test dh_window_shm.h "readback ARGB_BE gives" 'a = s[0]; r = s[1]; g = s[2]; b = s[3];' 'a = s[3]; r = s[2]; g = s[1]; b = s[0];'
		mut shm_test dh_window_shm.h "readback OPAQUE_X sets alpha" 'alpha == DH_ALPHA_OPAQUE_X ? 255 : a' 'a'
		mut shm_test dh_window_shm.h "readback into 31 bytes" '> out_bytes)' '> (uint64_t)out_bytes + 64)'
		;;
	evq)
		section evq evq_test 33
		mut evq_test dh_evq.h "a drag of another button does not join" 'return l->type == e->type && l->code == e->code;' 'return l->type == e->type;'
		mut evq_test dh_evq.h "two moves with nothing waiting stay two" 'if (!q->blocked || q->count == 0 ||' 'if (q->count == 0 ||'
		mut evq_test dh_evq.h "keys and button downs never join" '(e->type != DH_EV_MOUSE_MOVE && e->type != DH_EV_MOUSE_DRAG)) return 0;' '0) return 0;'
		mut evq_test dh_evq.h "4096 events are accepted" 'if (q->count >= DHQ_MAX) return' 'if (q->count >= DHQ_MAX - 1) return'
		mut evq_test dh_evq.h "the 4097th reports overflow" 'if (q->count >= DHQ_MAX) return' 'if (q->count > DHQ_MAX) return'
		mut evq_test dh_evq.h "a RESIZE changes the clamping only for later events" '	dhq_clamp(&e, &q->told);
' '' 'if (!push(ctx, &q->ev[q->head]))' 'if (dhq_clamp(&q->ev[q->head], &q->told), !push(ctx, &q->ev[q->head]))'
		mut evq_test dh_evq.h "the present-done is the newest count" 'q->done_count = count;' 'if (!q->done_pending) q->done_count = count;'
		mut evq_test dh_evq.h "it is delivered once" 'if (push(ctx, &e)) { q->done_pending = 0; n++; }' 'if (push(ctx, &e)) { n++; }'
		mut evq_test dh_evq.h "a refused flush keeps the present-done pending" 'if (push(ctx, &e)) { q->done_pending = 0; n++; }' 'q->done_pending = 0; if (push(ctx, &e)) { n++; }'
		mut evq_test dh_evq.h "a FRAME updates the told size" 'q->told.w = dhq_clampd(w, q->max_w); q->told.h = dhq_clampd(h, q->max_h); }' '(void)q; (void)w; (void)h; }'
		mut evq_test dh_evq.h "the same size and scale again is no event" 'if (g.w == q->told.w &&' 'if (0 && g.w == q->told.w &&'
		mut evq_test dh_evq.h "a RESIZE above the maximum is clamped" 'dhq_geom g = { dhq_clampd(w, q->max_w), dhq_clampd(h, q->max_h), scale_pct };' 'dhq_geom g = { w, h, scale_pct };'
		;;
	esac
done
echo "== $n cases ok, $bad failed"
[ $bad -eq 0 ]
