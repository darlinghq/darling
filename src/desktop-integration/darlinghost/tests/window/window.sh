#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Window channel unit proofs: one section per piece (shm, evq, proto, win, draw, wdraw), each with its mutations.
# Usage: window.sh [--host arm64|x86_64] [--san address|thread|undefined] [--no-mut] [--mut-from N] [section...]   default: every section
# Prints one line per case (ok, or FAIL name), then one line per mutation (caught, or NOT CAUGHT). Exit 1 if any case failed, a case count
# differs from the expected one, or a mutation was not caught. A mutation is caught only if the test exits 1 and prints "FAIL <case>": a signal
# (rc 128 and up, rc 137 included) is a harness error. Each mutation is built in a fresh directory, never over a built file.
set -uo pipefail
D="$(cd "$(dirname "$0")/../.." && pwd)"; REPO="$(cd "$D/../../.." && pwd)"
. "$REPO/src/startup/mldr/macos/host/host_arch.sh"
ARCH=$HOST_ARCH; SAN=(); MUTS=1; SECTIONS=(); MUTFROM=1; mn=0
usage() { echo "usage: window.sh [--host arm64|x86_64] [--san address|thread|undefined] [--no-mut] [--mut-from N] [shm|evq|proto|win|draw|wdraw|hostile|menu|input]..." >&2; exit 2; }
while [ $# -gt 0 ]; do
	case "$1" in
	--host) shift; ARCH=${1:-}; case "$ARCH" in arm64 | x86_64) ;; *) usage ;; esac ;;
	--san) shift; case "${1:-}" in address | thread | undefined) SAN=(-fsanitize="$1" -g); [ "$1" != undefined ] || SAN+=(-fno-sanitize-recover=undefined) ;; *) usage ;; esac ;;
	--no-mut) MUTS=0 ;;
	--mut-from) shift; MUTFROM=${1:-}; case "$MUTFROM" in '' | *[!0-9]* | 0) usage ;; esac ;;
	shm | evq | proto | win | draw | wdraw | hostile | menu | input) SECTIONS+=("$1") ;;
	*) usage ;;
	esac
	shift
done
[ ${#SECTIONS[@]} -gt 0 ] || SECTIONS=(shm evq proto win draw wdraw hostile menu input)
RUN="$(mktemp -d "${TMPDIR:-/tmp}/dh-window-$ARCH.XXXXXX")" || exit 2
trap 'rm -rf "$RUN"' EXIT
SRC="$RUN/src"; mkdir "$SRC" && cp "$D"/include/*.h "$D"/provider/window/*.[hcm] "$D"/provider/dh_channel.h "$D"/provider/dh_region.[ch] "$D"/provider/dh_pbell.h "$D"/provider/dh_log.[ch] "$D"/tests/dh_hostile.h "$D"/tests/window/*.[chm] "$D"/tests/window/standin/*.[ch] "$SRC/" 2> /dev/null
# the real region code, with its dh_region_create renamed in this copy only, so that standin/region_wrap.c can sit in front of it
sed -i '' 's/dh_region_create(/dh_region_create_real(/' "$SRC/dh_region.c"
MUT="$D/../macos-bridge/mutate.py"
# symbolize=0 by default (atos can hang on a live process); DH_SYMBOLIZE=1 or the variables themselves override it
export ASAN_OPTIONS="detect_leaks=0:symbolize=${DH_SYMBOLIZE:-0}${ASAN_OPTIONS:+:$ASAN_OPTIONS}"
export TSAN_OPTIONS="symbolize=${DH_SYMBOLIZE:-0}${TSAN_OPTIONS:+:$TSAN_OPTIONS}"
export UBSAN_OPTIONS="symbolize=${DH_SYMBOLIZE:-0}${UBSAN_OPTIONS:+:$UBSAN_OPTIONS}"
bad=0; n=0
CF=(-arch "$ARCH" -std=c11 -O2 -Wall -Wextra -Werror -DDHW_TEST_HOOKS)
bounded() { perl -e 'alarm shift; exec @ARGV' "$@"; }
# case_expect: cases a section prints; a wrong count (a test that stopped early) fails the run
XSRC=() # more files of the same directory for the test being built (the window kind and the stand-ins)
build() { # draw_test also needs the engine and the host frameworks
	local dir=$1 test=$2 x=(); shift 2
	[ ${#XSRC[@]} -eq 0 ] || x=(-std=gnu11 "${XSRC[@]/#/$dir/}")
	[ "$test" = draw_test ] && x=("$dir/dh_draw.c" -framework IOSurface -framework CoreFoundation)
	{ [ "$test" = win_draw ] || [ "$test" = win_hostile ]; } && x+=(-framework IOSurface -framework CoreFoundation)
	local src="$dir/$test.c"; [ "$test" = menu_app_test ] && { src="$dir/$test.m"; x=(-std=gnu11 -fobjc-arc "$dir/dh_log.c" -framework AppKit); }
	[ "$test" = input_test ] && { src="$dir/$test.m"; x=(-fobjc-arc -framework AppKit -framework Carbon); }
	clang "${CF[@]}" -I"$dir" "$@" "$src" ${x[@]+"${x[@]}"} -o "$dir/$test" 2> "$dir/build.log"
}
section() { # name test expected_cases
	local name=$1 t=$2 want=$3 out="$RUN/out-$1" rc
	echo "== $name ($ARCH${SAN[*]:+ ${SAN[*]}})"
	build "$SRC" "$t" ${SAN[@]+"${SAN[@]}"} -lpthread || { echo "FAIL build $name: $(head -5 "$SRC/build.log")"; bad=$((bad + 1)); return; }
	bounded 300 "$SRC/$t" > "$out" 2>&1; rc=$?
	cat "$out" | grep -v '^ok ' | grep -v '_test: ok'
	# a sanitizer report anywhere in the output (the test, or a helper process that writes into it) is a failure, whatever the exit status and the case lines say
	if sanrep "$out"; then echo "FAIL $name: a sanitizer or runtime error report is in the output"; bad=$((bad + 1)); fi
	local got skip; got=$(grep -c '^ok ' "$out"); skip=$(grep -c '^skip ' "$out"); n=$((n + got)) # a "skip" line is a measured row that cannot run here, said out loud
	grep '^skip ' "$out"
	[ $rc -eq 0 ] && [ $((got + skip)) -eq "$want" ] || { echo "FAIL $name: exit $rc, $got ok cases, expected $want"; bad=$((bad + 1)); }
	grep -q '^FAIL ' "$out" && bad=$((bad + 1))
	echo "$name: $got cases ok, $skip skipped"
}
sanrep() { grep -v '^ok ' "$1" | grep -q 'Sanitizer\|runtime error:'; }
nm=0
plant() { # kind test file label old new...: the section's own check on a planted fault: all case lines stay ok, and the report must be found
	local kind=$1 t=$2 file=$3 label=$4; shift 4; local dir="$RUN/plant-$((++nm))" rc
	python3 -I "$MUT" "$SRC" "$dir" "$file" "$@" || { echo "FAIL harness: plant $label does not apply"; bad=$((bad + 1)); return; }
	build "$dir" "$t" -fsanitize="$kind" -g -lpthread || { echo "NOT CAUGHT (does not build): plant $label"; bad=$((bad + 1)); return; }
	bounded 300 "$dir/$t" > "$dir/out" 2>&1; rc=$?
	if sanrep "$dir/out" || [ $rc -ne 0 ]; then echo "caught (section check: exit $rc, report in the output: $(sanrep "$dir/out" && echo yes || echo no)): plant $label"
	else echo "NOT CAUGHT: plant $label (rc $rc)"; bad=$((bad + 1)); fi
}
mut() { # test file expect old new [old new]: one mutation, built fresh
	[ $MUTS = 1 ] || return 0
	local t=$1 file=$2 expect=$3; shift 3; local dir="$RUN/mut-$((++nm))" rc; mn=$((mn + 1)); [ $mn -ge $MUTFROM ] || return 0
	python3 -I "$MUT" "$SRC" "$dir" "$file" "$@" || { echo "FAIL harness: mutation $nm does not apply"; bad=$((bad + 1)); return; }
	build "$dir" "$t" -lpthread || { echo "NOT CAUGHT[$mn] (does not build): $expect"; bad=$((bad + 1)); return; }
	bounded 300 "$dir/$t" > "$dir/out" 2>&1; rc=$?
	if [ $rc -eq 1 ] && grep -q "^FAIL $expect" "$dir/out"; then echo "caught[$mn]: $expect"
	else echo "NOT CAUGHT[$mn]: $expect (rc $rc)"; bad=$((bad + 1)); fi
}
muttsan() { # test file label old new: built under ThreadSanitizer; caught only by a data race report (rc 137 is a harness error, the abort after a report is expected)
	[ $MUTS = 1 ] || return 0
	local t=$1 file=$2 label=$3; shift 3; local dir="$RUN/mut-$((++nm))" rc; mn=$((mn + 1)); [ $mn -ge $MUTFROM ] || return 0
	python3 -I "$MUT" "$SRC" "$dir" "$file" "$@" || { echo "FAIL harness: mutation $nm does not apply"; bad=$((bad + 1)); return; }
	build "$dir" "$t" -fsanitize=thread -g -lpthread || { echo "NOT CAUGHT[$mn] (does not build): $label"; bad=$((bad + 1)); return; }
	for try in 1 2 3; do # a race shows only when the threads overlap: up to three runs
		TSAN_OPTIONS="halt_on_error=1:$TSAN_OPTIONS" bounded 300 "$dir/$t" > "$dir/out" 2>&1; rc=$?
		[ $rc -ne 137 ] && grep -q "WARNING: ThreadSanitizer: data race" "$dir/out" && break
	done
	if [ $rc -ne 137 ] && grep -q "WARNING: ThreadSanitizer: data race" "$dir/out"; then echo "caught[$mn] (ThreadSanitizer): $label"
	else echo "NOT CAUGHT[$mn]: $label (rc $rc)"; bad=$((bad + 1)); fi
}
mutasan() { # test file label old new [old new]: built under AddressSanitizer; caught only by a memory error report in the output
	[ $MUTS = 1 ] || return 0
	local t=$1 file=$2 label=$3; shift 3; local dir="$RUN/mut-$((++nm))" rc; mn=$((mn + 1)); [ $mn -ge $MUTFROM ] || return 0
	python3 -I "$MUT" "$SRC" "$dir" "$file" "$@" || { echo "FAIL harness: mutation $nm does not apply"; bad=$((bad + 1)); return; }
	build "$dir" "$t" -fsanitize=address -g -lpthread || { echo "NOT CAUGHT[$mn] (does not build): $label"; bad=$((bad + 1)); return; }
	bounded 300 "$dir/$t" > "$dir/out" 2>&1; rc=$?
	if [ $rc -ne 137 ] && grep -q "ERROR: AddressSanitizer" "$dir/out"; then echo "caught[$mn] (AddressSanitizer): $label"
	else echo "NOT CAUGHT[$mn]: $label (rc $rc)"; bad=$((bad + 1)); fi
}
for s in "${SECTIONS[@]}"; do
	XSRC=(); mn=0 # mn: the number of the mutation inside its section, printed with each result; --mut-from N skips the ones before N
	case $s in
	shm)
		section shm shm_test 99
		mut shm_test dh_window_shm.h "16 rects: those pixels" 'int full = n_rects == 0 ||' 'int full = 1 ||'
		mut shm_test dh_window_shm.h "a new width alone" '|| cw != w || ch != h ||' '|| ch != h ||'
		mut shm_test dh_window_shm.h "a new height alone" '|| cw != w || ch != h ||' '|| cw != w || ch == 12345u ||'
		mut shm_test dh_window_shm.h "a new scale copies the whole frame" '|| cs != dd.scale_pct || cw == 0' '|| cs == 12345u || cw == 0'
		mut shm_test dh_window_shm.h "a present holds the lock during the copy" '	uint32_t ds = dhw_stride(max_w), ss = sp * 4;' '	dhw_unlock(r, DHW_LOCK_GUEST); uint32_t ds = dhw_stride(max_w), ss = sp * 4;'
		mut shm_test dh_window_shm.h "take while the guest holds the lock" 'if (!dhw_lock_try(r, DHW_LOCK_PROVIDER)) return DHW_BUSY;' ''
		mut shm_test dh_window_shm.h "take: box past the frame is clipped" '	if (f.x1 > f.w) f.x1 = f.w;
	if (f.y1 > f.h) f.y1 = f.h;
' ''
		mut shm_test dh_window_shm.h "take reads every shared field exactly once" 'f.w = DHW_LOAD(&r->w); f.h' 'f.w = DHW_LOAD(&r->w); (void)DHW_LOAD(&r->w); f.h'
		mut shm_test dh_window_shm.h "merged presents" 'if (notify) DHW_STORE(&r->notify, DHW_LOAD(&r->notify) | 1u);' 'DHW_STORE(&r->notify, notify ? 1u : 0u);'
		mut shm_test dh_window_shm.h "hostile present: buffer one byte short" '> src_bytes) return DH_E_INVAL;' '> (uint64_t)src_bytes + 1) return DH_E_INVAL;'
		mut shm_test dh_window_shm.h "hostile present: rect x + w past the frame" '(int64_t)q->x + q->w > w' '(int64_t)q->x > w'
		mut shm_test dh_window_shm.h "a guest that ignores the lock: the take still completes" 'static inline void dhw_unlock(dhw_region *r, uint32_t who) { __atomic_store_n(dhw_own_word(r, who), 0u, __ATOMIC_RELEASE); }' 'static inline void dhw_unlock(dhw_region *r, uint32_t who) { (void)who; __atomic_store_n(&r->lock_g, 0u, __ATOMIC_RELEASE); __atomic_store_n(&r->lock_p, 0u, __ATOMIC_RELEASE); }'
		mut shm_test dh_window_shm.h "lock: two threads trying at the same moment" '	DHW_SET_OWN(own);
	DHW_FENCE();
	if (!DHW_LOAD_OTHER(dhw_other_word(r, who))) return 1;' '	DHW_SET_OWN(own);
	if (!DHW_LOAD_OTHER(dhw_other_word(r, who))) return 1;'
		mut shm_test dh_window_shm.h "lock between two threads: never both inside" '	DHW_SET_OWN(own);
	DHW_FENCE();
	for (uint32_t i = 0; i < wt->max_tries; i++) {
		if (!DHW_LOAD_OTHER(other)) return DH_OK;' '	DHW_SET_OWN(own);
	for (uint32_t i = 0; i < wt->max_tries; i++) {
		if (!DHW_LOAD_OTHER(other)) return DH_OK;'
		# BY REASONING, not run: the acquire on the load of the other side's word (DHW_LOAD_OTHER). The two-thread cases (test_exclusion, test_litmus) did not
		# catch a relaxed load on arm64 in three runs of 400,000 and 2,000,000 rounds, so no row is faked. Why it is needed: the guest writes its
		# fields, then releases its word; the provider loads that word, and the acquire is what orders its reads of the fields after that load.
		echo "by reasoning, not run: the lock's acquire load of the other word (no case turns red for it on arm64)"
		mut shm_test dh_window_shm.h "both sides at once: the provider looks" '	__atomic_store_n(own, 0u, __ATOMIC_RELEASE);
	return 0;' '	return 0;'
		mut shm_test dh_window_shm.h "holder stalls: a present times out after max_tries pauses, and gives" '	__atomic_store_n(own, 0u, __ATOMIC_RELEASE);
	return DH_E_TIMEOUT;
}' '	return DH_E_TIMEOUT;
}'
		mut shm_test dh_window_shm.h "readback ARGB_BE gives" 'a = s[0]; r = s[1]; g = s[2]; b = s[3];' 'a = s[3]; r = s[2]; g = s[1]; b = s[0];'
		mut shm_test dh_window_shm.h "readback OPAQUE_X sets alpha" 'alpha == DH_ALPHA_OPAQUE_X ? 255 : a' 'a'
		mut shm_test dh_window_shm.h "readback into 31 bytes" '> out_bytes)' '> (uint64_t)out_bytes + 64)'
		mut shm_test dh_window_shm.h "a rect changed while waiting for the lock" 'uint32_t qx = (uint32_t)lr[i].x, qy = (uint32_t)lr[i].y, qw = (uint32_t)lr[i].w, qh = (uint32_t)lr[i].h;' 'uint32_t qx = (uint32_t)rects[i].x, qy = (uint32_t)rects[i].y, qw = (uint32_t)rects[i].w, qh = (uint32_t)rects[i].h;'
		mut shm_test dh_window_shm.h "hostile present: rect y + h overflows int32" '(int64_t)q->y + q->h > h' '(int32_t)((uint32_t)q->y + (uint32_t)q->h) > (int32_t)h'
		mut shm_test dh_window_shm.h "hostile present: rect x + w overflows int32" '(int64_t)q->x + q->w > w' '(int32_t)((uint32_t)q->x + (uint32_t)q->w) > (int32_t)w'
		mut shm_test dh_window_shm.h "a pending box that is garbage" '} else { x0 = 0; y0 = 0; x1 = w; y1 = h; }' '}'
		mut shm_test dh_window_shm.h "readback honours stride_px" 'px + (size_t)j * dhw_stride(max_w)' 'px + (size_t)j * 64'
		mut shm_test dh_window_shm.h "readback honours stride_px" '(size_t)j * stride_px * 4,' '(size_t)j * fw * 4,'
		mut shm_test dh_window_shm.h "readback: a stride below the width" 'else if (stride_px < fw) st = DH_E_INVAL;' ''
		mut shm_test dh_window_shm.h "take before the first present" 'if (!(f.w | f.h | f.count)) { *out = f; return DHW_NONE; }' ''
		mut shm_test dh_window_shm.h "readback: a present that landed in the copy is a retry" ' && DHW_LOAD(&r->present_count) == fc' ''
		mut shm_test dh_window_shm.h "readback: a present that holds its word at the end of the copy is a retry" 'if (__atomic_load_n(&r->lock_g, __ATOMIC_ACQUIRE) == 0 && DHW_LOAD(&r->present_count) == fc) {' 'if (DHW_LOAD(&r->present_count) == fc) {'
		mut shm_test dh_window_shm.h "a pause that reports a dead provider" 'if (st != DH_OK) { __atomic_store_n(own, 0u, __ATOMIC_RELEASE); return st; } }' '(void)st; }'
		mut shm_test dh_window_shm.h "a descriptor changed while waiting" 'DHW_STORE(&r->w, w);' 'DHW_STORE(&r->w, d->w);'
		mut shm_test dh_window_shm.h "a descriptor changed while waiting" 'DHW_STORE(&r->h, h);' 'DHW_STORE(&r->h, d->h);'
		mut shm_test dh_window_shm.h "a descriptor changed while waiting" 'DHW_STORE(&r->scale_pct, dd.scale_pct);' 'DHW_STORE(&r->scale_pct, d->scale_pct);'
		muttsan shm_test dh_window_shm.h "the lock is released without release ordering" 'static inline void dhw_unlock(dhw_region *r, uint32_t who) { __atomic_store_n(dhw_own_word(r, who), 0u, __ATOMIC_RELEASE); }' 'static inline void dhw_unlock(dhw_region *r, uint32_t who) { __atomic_store_n(dhw_own_word(r, who), 0u, __ATOMIC_RELAXED); }'

		muttsan shm_test dh_window_shm.h "the present does not take the lock" '	int32_t st = dhw_lock_wait(r, DHW_LOCK_GUEST, wt);
	if (st != DH_OK) return st;
	uint8_t *px' '	(void)wt;
	uint8_t *px'
		;;
	evq)
		section evq evq_test 94
		mut evq_test dh_evq.h "a drag of another button does not join" 'if (l->type == e->type && l->code == e->code) return (int32_t)idx;' 'if (l->type == e->type) return (int32_t)idx;'
		mut evq_test dh_evq.h "two moves with nothing waiting stay two" 'if (!q->blocked || (!move' 'if ((!move'
		mut evq_test dh_evq.h "keys and button downs never join" 'int move = e->type == DH_EV_MOUSE_MOVE || e->type == DH_EV_MOUSE_DRAG;' 'int move = e->type == DH_EV_MOUSE_MOVE || e->type == DH_EV_MOUSE_DRAG || e->type == DH_EV_MOUSE_DOWN;'
		mut evq_test dh_evq.h "a scroll position is clamped" 'e->type > DH_EV_SCROLL) return;' 'e->type > DH_EV_MOUSE_DRAG) return;'
		mut evq_test dh_evq.h "key events are not clamped" 'e->type > DH_EV_SCROLL) return;' 'e->type > DH_EV_KEY_DOWN) return;'
		mut evq_test dh_evq.h "4096 events are accepted" 'if (q->count >= DHQ_MAX) return' 'if (q->count >= DHQ_MAX - 1) return'
		mut evq_test dh_evq.h "the 4097th reports overflow" 'if (q->count >= DHQ_MAX) return' 'if (q->count > DHQ_MAX) return'
		mut evq_test dh_evq.h "a RESIZE changes the clamping only for later events" '	dhq_clamp(&e, &q->told);
	if (dhq_drops' '	if (dhq_drops' 'r = push(ctx, &q->ev[q->head]);' 'dhq_clamp(&q->ev[q->head], &q->told); r = push(ctx, &q->ev[q->head]);'
		mut evq_test dh_evq.h "one report per window" 'q->done[i].x != x) i++;' '0) i++;'
		mut evq_test dh_evq.h "they are delivered once" '		q->n_done--; n++;' '		n++;'
		mut evq_test dh_evq.h "a push that returns -1 is reported" 'if (r <= 0) { q->blocked = 1; return r < 0 ? r : n; }' 'if (r <= 0) { q->blocked = 1; return n; }'
		mut evq_test dh_evq.h "with no events, a report refused as invalid" 'if (r <= 0) return r < 0 ? r : n;' 'if (r == 0) return n;'
		mut evq_test dh_evq.h "a RESIZE pushed like any event" 'if (e.type == DH_EV_RESIZE) return dhq_resize(' 'if (0) return dhq_resize('
		mut evq_test dh_evq.h "a move that joins a waiting move is clamped too" 'return dhq_append(q, &e);
}' 'return dhq_append(q, ev);
}'
		mut evq_test dh_evq.h "a pushed RESIZE keeps the event's time stamp" 'dh_u64(e.time_lo, e.time_hi));' '0);'
		mut evq_test dh_evq.h "a RESIZE on a full queue overflows" 'if (dhq_put_resize(q, &e) != DHQ_OK) return DHQ_OVERFLOW;
	q->told = g;' 'q->told = g;
	if (dhq_put_resize(q, &e) != DHQ_OK) return DHQ_OVERFLOW;'
		mut evq_test dh_evq.h "a RESIZE on a full queue overflows" '
	if (dhq_put_resize(q, &e) != DHQ_OK) return DHQ_OVERFLOW;' '
	if (dhq_put_resize(q, &e) != DHQ_OK) return DHQ_OK;'
		mut evq_test dh_evq.h "the report table holds DHQ_DONE_MAX windows" 'if (i >= DHQ_DONE_MAX) return DHQ_OVERFLOW;' 'if (i > DHQ_DONE_MAX) return DHQ_OVERFLOW;'
		mut evq_test dh_evq.h "a FRAME updates the told size" 'q->told.w = dhq_clampd(w, q->max_w); q->told.h = dhq_clampd(h, q->max_h); }' '(void)q; (void)w; (void)h; }'
		mut evq_test dh_evq.h "the same size and scale again is no event" 'if (g.w == q->told.w &&' 'if (0 && g.w == q->told.w &&'
		mut evq_test dh_evq.h "a RESIZE above the maximum is clamped" 'dhq_geom g = { dhq_clampd(w, q->max_w), dhq_clampd(h, q->max_h), scale_pct };' 'dhq_geom g = { w, h, scale_pct };'
		mut evq_test dh_evq.h "scroll: a waiting scroll with the same mods takes" 'e.code = DH_SCROLL_CODE(dx, dy);' '(void)dx; (void)dy;'
		mut evq_test dh_evq.h "scroll: other mods do not join" 'return l->mods == e->mods ? (int32_t)idx : -1;' 'return (int32_t)idx;'
		mut evq_test dh_evq.h "scroll: nothing joins while the ring took everything" 'if (!q->blocked || (!move' 'if ((!move'
		mut evq_test dh_evq.h "scroll: each axis is limited" 'int32_t dx = dhq_sat16(DH_SCROLL_DX(l->code) + DH_SCROLL_DX(e.code)), dy' 'int32_t dx = (DH_SCROLL_DX(l->code) + DH_SCROLL_DX(e.code)), dy'
		mut evq_test dh_evq.h "scroll: amounts that cancel out" 'if (dx == 0 && dy == 0) return DHQ_OK; // cancelled out: nothing to send' ''
		mut evq_test dh_evq.h "cross: a move joins an earlier move across a scroll" 'if (l->type != DH_EV_SCROLL) return -1; }' 'return -1; }'
		mut evq_test dh_evq.h "cross: a move joins an earlier move across a scroll" 'for (uint32_t i = idx; i + 1 < q->count; i++)' 'for (uint32_t i = idx; 0; i++)'
		mut evq_test dh_evq.h "cross: a move never passes a key" 'if (l->type != DH_EV_SCROLL) return -1; }' 'if (l->type == DH_EV_MOUSE_DOWN || l->type == DH_EV_RESIZE) return -1; }'
		mut evq_test dh_evq.h "cross: a move never passes a button" 'if (l->type != DH_EV_SCROLL) return -1; }' 'if (l->type == DH_EV_KEY_DOWN || l->type == DH_EV_RESIZE) return -1; }'
		mut evq_test dh_evq.h "cross: a move never passes a RESIZE" 'if (l->type != DH_EV_SCROLL) return -1; }' 'if (l->type == DH_EV_MOUSE_DOWN || l->type == DH_EV_KEY_DOWN) return -1; }'
		mut evq_test dh_evq.h "cross: a scroll joins an earlier scroll across moves" 'if (l->type != DH_EV_MOUSE_MOVE && l->type != DH_EV_MOUSE_DRAG) return -1; }' 'return -1; }'
		mut evq_test dh_evq.h "cross: a scroll never passes a key" 'if (l->type != DH_EV_MOUSE_MOVE && l->type != DH_EV_MOUSE_DRAG) return -1; }' 'if (l->type == DH_EV_MOUSE_DOWN) return -1; }'
		mut evq_test dh_evq.h "cross: a scroll with other mods stops at the scroll it finds" 'if (l->type == DH_EV_SCROLL) return l->mods == e->mods ? (int32_t)idx : -1;' 'if (l->type == DH_EV_SCROLL) { if (l->mods != e->mods) continue; return (int32_t)idx; }'
		mut evq_test dh_evq.h "cross: a join looks back over at most 8 entries" 'DHQ_SCAN 8u' 'DHQ_SCAN 64u'
		mut evq_test dh_evq.h "cross: a scroll never passes a RESIZE" 'if (l->type != DH_EV_MOUSE_MOVE && l->type != DH_EV_MOUSE_DRAG) return -1; }' 'if (l->type != DH_EV_MOUSE_MOVE && l->type != DH_EV_MOUSE_DRAG && l->type != DH_EV_RESIZE) return -1; }'
		mut evq_test dh_evq.h "cross: a scroll never passes FOCUS" 'if (l->type != DH_EV_MOUSE_MOVE && l->type != DH_EV_MOUSE_DRAG) return -1; }' 'if (l->type != DH_EV_MOUSE_MOVE && l->type != DH_EV_MOUSE_DRAG && l->type != DH_EV_FOCUS) return -1; }'
		mut evq_test dh_evq.h "cross: a scroll never passes a button up" 'if (l->type != DH_EV_MOUSE_MOVE && l->type != DH_EV_MOUSE_DRAG) return -1; }' 'if (l->type != DH_EV_MOUSE_MOVE && l->type != DH_EV_MOUSE_DRAG && l->type != DH_EV_MOUSE_UP) return -1; }'
		mut evq_test dh_evq.h "cross: a move never passes TEXT" 'if (l->type != DH_EV_SCROLL) return -1; }' 'if (l->type != DH_EV_SCROLL && l->type != DH_EV_TEXT) return -1; }'
		mut evq_test dh_evq.h "cross: a drag never passes a drag of another button" 'if (l->type != DH_EV_SCROLL) return -1; }' 'if (l->type != DH_EV_SCROLL && l->type != DH_EV_MOUSE_DRAG) return -1; }'
		mut evq_test dh_evq.h "cross: removing across the end of the array" '% DHQ_MAX] = q->ev[(q->head + i + 1) % DHQ_MAX];' '% DHQ_MAX] = q->ev[(q->head + i + 1) % (DHQ_MAX - 1)];'
		mut evq_test dh_evq.h "scroll: a joined scroll has the flags and the time of the newest" 'e.code = DH_SCROLL_CODE(dx, dy);' 'e = *l; e.code = DH_SCROLL_CODE(dx, dy);'
		mut evq_test dh_evq.h "frame: a height that is not what was asked" '|| h != req_h ||' '|| 0 * req_h ||'
		mut evq_test dh_evq.h "frame: a width above the maximum is clamped" 'dhq_geom g = { dhq_clampd(w, q->max_w), dhq_clampd(h, q->max_h), q->told.scale_pct };' 'dhq_geom g = { w, h, q->told.scale_pct };'
		mut evq_test dh_evq.h "repeat: one minute of a held key" 'q->blocked && (e->type == DH_EV_KEY_DOWN || e->type == DH_EV_TEXT)' 'q->blocked && (e->type == DH_EV_KEY_DOWN)'
		mut evq_test dh_evq.h "repeat: a first press and its text are never dropped" ' && (e->flags & DH_EVF_REPEAT);' ' && ((e->flags & DH_EVF_REPEAT) || e->type == DH_EV_TEXT);'
		mut evq_test dh_evq.h "resize: a RESIZE that joins a waiting last RESIZE" 'if (q->blocked && q->count > 0 && dhq_last(q)->type == DH_EV_RESIZE)' 'if (0)'
		mut evq_test dh_evq.h "resize: nothing joins while the ring took everything" 'if (q->blocked && q->count > 0 && dhq_last(q)->type == DH_EV_RESIZE)' 'if (q->count > 0 && dhq_last(q)->type == DH_EV_RESIZE)'
		mut evq_test dh_evq.h "frame: once it is read" '		if (q->ev[q->head].type == DH_EV_RESIZE) q->n_resize--;
' ''
		mut evq_test dh_evq.h "frame: the result is what was asked" 'if (w != req_w ||' '(void)req_w; if (1 ||'
		mut evq_test dh_evq.h "frame: a scale of the call" 'q->told.scale_pct != req_scale ||' '0 * req_scale ||'
		mut evq_test dh_evq.h "frame: an unread RESIZE in the ring" '|| ring_unread) {' '|| 0 * ring_unread) {'
		mut evq_test dh_evq.h "frame: a RESIZE waiting in the queue" '|| q->n_resize > 0 ||' '||'
		;;
	proto)
		section proto proto_test 241
		if clang++ -arch "$ARCH" -std=c++17 -Wall -Wextra -Werror -fsyntax-only -I"$D/include" -I"$D/provider/window" -x c++ - 2> "$RUN/cxx.log" <<< '#include "dh_window_shm.h"
#include "dh_window_proto.h"
#include "dh_evq.h"'; then echo "ok   c++: the headers compile as C++"; n=$((n + 1)); else echo "FAIL c++: $(head -3 "$RUN/cxx.log")"; bad=$((bad + 1)); fi
		if clang -arch "$ARCH" -fsyntax-only -D__ORDER_BIG_ENDIAN__=4321 -U__BYTE_ORDER__ -D__BYTE_ORDER__=4321 -I"$D/include" -x c - <<< '#include "dh_window_shm.h"' 2> /dev/null; then echo "FAIL big-endian: dh_window_shm.h compiled"; bad=$((bad + 1)); else echo "ok   big-endian: dh_window_shm.h refuses to compile"; n=$((n + 1)); fi
		LS="$REPO/src/startup/mldr/macos/libsystem"; RES="$(clang -print-resource-dir)/include"
		GA=(-arch arm64 -mmacosx-version-min=11.0) # arch-lint: guest
		if clang "${GA[@]}" -O2 -fPIC -fno-stack-protector -ffreestanding -fno-builtin -Wall -Wextra -Werror -nostdinc \
			-isystem "$LS/libc/include" -isystem "$RES" -I"$D/include" -c "$D/tests/window/guest_hdr.c" -o "$RUN/guest_hdr.o" 2> "$RUN/guest_hdr.log"; then echo "ok   guest: the headers build with the private libc"; n=$((n + 1))
		else echo "FAIL guest: the headers do not build with the private libc: $(head -3 "$RUN/guest_hdr.log")"; bad=$((bad + 1)); fi
		T=$'\t' # remove each check in turn: the test must name the case that needed it
		del() { mut proto_test dh_window_proto.h "$1" "$2" ''; }
		del "create: max_w 4097" 'if (d->max_w < 1 || d->max_w > DHW_MAX_DIM) return DH_E_INVAL;'
		del "create: max_h 4097" 'if (d->max_h < 1 || d->max_h > DHW_MAX_DIM) return DH_E_INVAL;'
		del "create: w max+1" 'if (d->w < 1 || d->w > d->max_w) return DH_E_INVAL;'
		del "create: scale 49" 'if (!dhw_scale_valid(d->scale_pct)) return DH_E_INVAL;'
		del "create: order 0" 'if (d->pixel_order != DH_PIX_BGRA_LE && d->pixel_order != DH_PIX_ARGB_BE) return DH_E_INVAL;'
		del "create: alpha 0" 'if (d->alpha != DH_ALPHA_PREMUL && d->alpha != DH_ALPHA_OPAQUE_X) return DH_E_INVAL;'
		del "create: style unknown bit" 'if (d->style & ~DHW_STYLE_ALL) return DH_E_INVAL;'
		del "create: x 1" 'if (d->x != 0 || d->y != 0) return DH_E_INVAL;'
		del "create: a second queue" 'if (c->has_queue) return DH_E_INVAL;'
		mut proto_test dh_window_proto.h "create: a window on a connection that is not offscreen" "if (!c->offscreen && !c->can_show) return DH_E_UNSUPPORTED;"$'\n\t'"if (d->max_w" 'if (d->max_w'
		mut proto_test dh_window_proto.h "inject: a scroll of 0 and 0 is refused" 'if (e->type == DH_EV_SCROLL && DH_SCROLL_DX(e->code) == 0 && DH_SCROLL_DY(e->code) == 0) return DH_E_INVAL;' ''
		mut proto_test dh_window_proto.h "create: queue with desc word" 'for (uint32_t i = 0; i < sizeof *d / 4; i++) if (w[i]) return DH_E_INVAL;' '(void)w;'
		del "set: title_len 513" 'if (b->title_len > DHW_TITLE_MAX) return DH_E_INVAL;'
		del "set: FRAME x -1000001" 'if (b->x < -DHW_COORD_MAX || b->x > DHW_COORD_MAX) return DH_E_INVAL;'
		del "set: FRAME h 601" 'if (b->h < 1 || b->h > c->max_h) return DH_E_INVAL;'
		mut proto_test dh_window_proto.h "screen: index 1 of 1" 'if (b->index >= c->n_screens) return DH_E_INVAL;' '(void)b;'
		mut proto_test dh_window_proto.h "screen: a window handle" 'if (!c->is_queue) return DH_E_INVAL;
	if (b->index' 'if (b->index'
		del "inject: a target on a connection that is not DH_TEST" "${T}${T}if (!c->test) return DH_E_INVAL;"
		del "inject: a target through a window handle" "${T}${T}if (!c->is_queue) return DH_E_INVAL;"
		del "inject: RESIZE scale 49" 'if (!dhw_scale_valid(e->code)) return DH_E_INVAL;'
		mut proto_test dh_window_proto.h "attach: a queue as the target" 'if (b->target.win == 0) return DH_E_INVAL;' '(void)b;'
		mut proto_test dh_window_proto.h "utf8: E0 80 80 overlong" 'if (cp < min) return 0;' '(void)min;'
		del "utf8: above U+10FFFF" 'if (cp > 0x10FFFF) return 0;'
		del "utf8: surrogate" 'if (cp >= 0xD800 && cp <= 0xDFFF) return 0;'
		mut proto_test dh_window_proto.h "utf8: a 2-byte form cut by one byte" 'if (n - i <= need) return 0;' 'if (n - i < need) return 0;'
		mut proto_test dh_window_proto.h "set: what 3 on a queue handle" '	if (c->is_queue) return DH_E_INVAL;
' ''
		mut proto_test dh_window_proto.h "inject: own window, type 10" ' && t != DH_EV_APP_ACTIVATE)' ')'
		mut proto_test dh_window_proto.h "set: bad UTF-8 after title_len is not looked at" 'dhw_utf8_ok(b->title, b->title_len)' 'dhw_utf8_ok(b->title, DHW_TITLE_MAX)'
		mut proto_test dh_window_proto.h "key down: x past U+10FFFF" 'v <= 0x10FFFFu' 'v <= 0x110000u'
		mut proto_test dh_window_proto.h "key down: x a surrogate" '&& !(v >= 0xD800u && v <= 0xDFFFu)' ''
		mut proto_test dh_window_proto.h "key down: x past U+10FFFF" '(e->x && !dhw_scalar_ok((uint32_t)e->x)) || ' ''
		mut proto_test dh_window_proto.h "key down: y a surrogate" ' || (e->y && !dhw_scalar_ok((uint32_t)e->y))' ''
		mut proto_test dh_window_proto.h "key down: modifier key 54 with x" 'if (mod_key && (e->x || e->y ||' 'if (mod_key && (e->y ||'
		mut proto_test dh_window_proto.h "key down: modifier key 63 with y" 'if (mod_key && (e->x || e->y ||' 'if (mod_key && (e->x ||'
		mut proto_test dh_window_proto.h "key down: modifier key with REPEAT" ' || (e->flags & DH_EVF_REPEAT))) return' ')) return'
		mut proto_test dh_window_proto.h "key down: modifier key 63" 'e->code <= 63;' 'e->code <= 62;'
		mut proto_test dh_window_proto.h "key down: modifier key 54 with x" 'e->code >= 54 &&' 'e->code >= 55 &&'
		mut proto_test dh_window_proto.h "key down: code 64 is not a modifier key" 'e->code <= 63;' 'e->code <= 64;'
		mut proto_test dh_window_proto.h "key up: x 5" 'if (e->type == DH_EV_KEY_UP && (e->x || e->y))' 'if (e->type == DH_EV_KEY_UP && e->y)'
		mut proto_test dh_window_proto.h "key up: y 5" 'if (e->type == DH_EV_KEY_UP && (e->x || e->y))' 'if (e->type == DH_EV_KEY_UP && e->x)'
		mut proto_test dh_window_proto.h "text: code 0" 'return v >= 1 &&' 'return v >= 0 &&'
		mut proto_test dh_window_proto.h "text: a surrogate" 'if (e->type == DH_EV_TEXT && !dhw_scalar_ok(e->code)) return DH_E_INVAL;' ''
		;;
	win)
		XSRC=(dh_window.c dh_region.c region_wrap.c mock_core.c dh_log.c)
		section win win_test 76
		section life win_life 25
		W=dh_window.c
		mut win_test $W "bell: a port of our own as the doorbell is refused" '	if (!dh_bell_target_ok(q->ports[0])) return DH_E_INVAL;' '	(void)0;'
		mut win_test $W "create: a window on a connection that is not offscreen" '.offscreen = !!(q->conn_flags & DH_OFFSCREEN)' '.offscreen = 1'
		mut win_test $W "open: the bytes charged are the rounded size" '	if ((st = dh_chan_reserve(ch, dh_region_round(bytes)))) return st; // the core takes it back when this open fails
' ''
		mut win_test $W "no rule of dh_channel.h was broken" 'dh_chan_reserve(ch, dh_region_round(bytes))' 'dh_chan_reserve(ch, bytes)'
		mut win_test $W "open: status, handle and the rounded region size" 'r->body[2] = w->region.size;' 'r->body[2] = (uint32_t)bytes;'
		mut win_test $W "close: the region entry and the doorbell are gone" '	dh_region_destroy(&w->region);
	mach_port_deallocate' '	mach_port_deallocate'
		mut win_test $W "close: the guest's doorbell right was released once" 'mach_port_deallocate(mach_task_self(), w->guest_bell);' '(void)0;'
		mut win_test $W "close: the region entry and the doorbell are gone" '	dh_pbell_close(&w->bell);
	put(w); // the source' '	put(w); // the source'
		mut win_test $W "present: the provider's bell is empty again after it ran" '	dh_bell_wait(w->bell.rx, 0); // take' '	(void)0; // take'
		mut win_test $W "lock: released with no doorbell, present-done still arrives" '		look_in(w, w->backoff_ms);' ''
		mut win_test $W "ring: a tail past the head ends the connection, once" 'if (n < 0) { win_disconnect(w, DHW_DISC_BAD_RING_TAIL, "bad ring tail"); return; }' 'if (n < 0) return;'
		mut win_test $W "ring: the 4,097th waiting event" '} else if (dhq_push(&w->evq, &j->ev) == DHQ_OVERFLOW) win_disconnect(w, DHW_DISC_QUEUE_OVERFLOW, "event queue overflow");' '} else if (dhq_push(&w->evq, &j->ev) == DHQ_OVERFLOW) (void)0;'
		mut win_test $W "inject: a target for another process" '	if (!dhw_target_zero(&b.target)) return DH_E_UNSUPPORTED; // another process'"'"'s window: W8
' ''
		mut win_test $W "events: a FRAME changes the clamp" 'if (dhq_frame_set(&w->evq, j->fw, j->fh, j->scale, j->fw, j->fh, resize_unread(w), now_ns()) == DHQ_OVERFLOW)' 'if (resize_unread(w) > 1)'
		mut win_test $W "frame: the size and scale asked for" '	if (!w->have_resize) return 0;
' ''
		mut win_test $W "frame: a hostile tail counts as unread" 'if (dh_ring_avail(&w->ring, &n) != DH_OK) return 1;' '(void)dh_ring_avail(&w->ring, &n);'
		mut win_test $W "frame: a RESIZE that is still unread" 'if ((int32_t)(w->ring.seen - w->last_resize) > 0) {' 'if ((int32_t)(w->ring.seen - w->last_resize) >= 0) {'
		mut win_test $W "frame: once the guest has read it" 'w->last_resize = at; w->have_resize = 1;' 'w->last_resize = at + 1; w->have_resize = 1;'
		mut win_test $W "frame: a RESIZE that is still unread" 'done && ev->type == DH_EV_RESIZE' 'done && 0'
		mut win_test $W "screen: the fixed offscreen screen" '1440, 900, 100, 60000,' '1440, 900, 100, 60,'
		mut win_test $W "present: a present with notify gets its present-done" 'if (f.notify && dhq_done' 'if (0 && f.notify && dhq_done'
		mut win_test $W "present: a frame with a size past the maximum" '		return;
	case DHW_TAKEN: break;' '		f = (dhw_frame){ .count = 7, .notify = 1 }; // the bad frame is reported done
	case DHW_TAKEN: break;'
		mut win_test $W "events: an event rings the guest's doorbell" 'if (n > 0) dh_bell_ring(w->guest_bell);' '(void)n;'
		mut win_test $W "queue: a second one on the connection" '.has_queue = queue_exists(q->conn_id)' '.has_queue = queue_exists(q->conn_id) & 0'
		mut win_life $W "stream: 20,000 events" '	dh_bell_wait(w->bell.rx, 0); // take the message first. Whatever it says, look again: DH_OK only means something came
	pump(w);' '	pump(w);
	usleep(3000);
	dh_bell_wait(w->bell.rx, 0);'
		mut win_life $W "seam: close() runs on the window's own queue" '	dispatch_async_f(w->q, w, final_close);' '	dispatch_async_f(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), w, final_close);'
		mut win_life $W "gap: a present 0 ms after a draw is not drawn yet" 'if (now < w->next_draw_ns) {' 'if (0) {'
		mut win_life $W "gap: after a draw that took 20 ms" 'w->next_draw_ns = t1 + (dur > DHW_MIN_DRAW_GAP_NS ? dur : DHW_MIN_DRAW_GAP_NS);' 'w->next_draw_ns = t1 + (dur > DHW_MIN_DRAW_GAP_NS ? 0 : DHW_MIN_DRAW_GAP_NS);'
		mut win_life $W "seam: no draw starts after close" 'if (w->draw_due) {' 'if (w->draw_due || w->redraw_ns) {'
		mut win_life $W "seam: a present does not wait for a later retry of the seam" 'w->look_ns && (!w->redraw_ns || w->look_ns < w->redraw_ns) ?' 'w->look_ns && !w->redraw_ns ?'
		mut win_life $W "seam: a failing open gives its status" 'if ((st = w->seam->open(&sc, &w->draw))) goto fail;' 'w->seam->open(&sc, &w->draw);'
		mut win_life $W "cycles: every cycle released" '	dh_region_destroy(&w->region);
	mach_port_deallocate' '	mach_port_deallocate'
		mutasan win_test $W "dh_chan_closed in close() (use after free)" '	dispatch_source_cancel(w->src);' '	dh_chan_closed(ch); dispatch_source_cancel(w->src);'
		mutasan win_life $W "the timer without a reference (use after free)" '	hold(w); // the timer' '	(void)0; // the timer'
		;;
	draw)
		[ ${#SAN[@]} -eq 0 ] && export DH_BENCH=1 # timings are only taken without a sanitizer
		section draw draw_test 119
		unset DH_BENCH
		d() { mut draw_test dh_draw.c "$@"; }
		d "damage: a surface gets the damage drawn into the other one too" 'd->sf[k].dmg = (box){ 0, 0, 0, 0 };' 'd->sf[0].dmg = d->sf[1].dmg = (box){ 0, 0, 0, 0 };'
		d "a size change drawn with a small box gives the whole frame" '(surf){ ns[i], S_FREE, 0, w, h, each, { 0, 0, w, h } }' '(surf){ ns[i], S_FREE, 0, w, h, each, { 0, 0, 0, 0 } }' 'd->pend = full;' '(void)full;'
		d "a size that comes back draws the whole frame" 'd->pend = full;' '(void)full;'
		d "a handed-over surface that reports not in use is not drawn into" 'if (s->state == S_RETIRED && !IOSurfaceIsInUse(s->s)) s->state = S_FREE;' 'if (s->s && !IOSurfaceIsInUse(s->s)) s->state = S_FREE;'
		d "a surface still in use is not drawn into" 'if (s->state == S_RETIRED && !IOSurfaceIsInUse(s->s)) s->state = S_FREE;' 'if (s->state == S_RETIRED) s->state = S_FREE;' '&& !IOSurfaceIsInUse(d->sf[i].s)) { d->sf[i].state = S_DRAWING;' ') { d->sf[i].state = S_DRAWING;'
		d "new surfaces are written before the region lock is taken" 'dhw_unlock(r, DHW_LOCK_PROVIDER);
			int st = resize(d, w, h, o);' 'int st = resize(d, w, h, o);
			dhw_unlock(r, DHW_LOCK_PROVIDER);'
		d "new surfaces are resident" 'memset(IOSurfaceGetBaseAddress(ns[i]), 0, IOSurfaceGetAllocSize(ns[i]));' ''
		d "a size that changes twice: no more than one restart" 'attempt < 2' 'attempt < 3'
		d "ARGB_BE words become BGRA" 'dhw_row_to_bgra(dst + j * ds + (size_t)b->x0 * 4, row, b->x1 - b->x0, d->c.order, d->c.alpha);' 'memcpy(dst + j * ds + (size_t)b->x0 * 4, row, (size_t)(b->x1 - b->x0) * 4);'
		d "limit: free gives all the bytes back" 'unreserve2(d, d->sf[i].bytes);' ''
		d "limit: a provider refusal gives back the connection's share" 'if (!reserve(d->c.lim_prov, n)) { unreserve(d->c.lim_conn, n); return 0; }' 'if (!reserve(d->c.lim_prov, n)) return 0;'
		d "a surface set as contents does not free a newer one" ' && d->sf[j].seq < d->sf[i].seq' ''
		d "free: the surface pair is released on close" 'rel[i] = d->sf[i].s;' 'rel[i] = NULL;'
		d "after a failure there is no spin" 'd->spin_ok = got;' 'd->spin_ok = 1;'
		d "a held lock: the spin lasts about 2 ms" '#define SPIN_NS 2000000ull' '#define SPIN_NS 500000ull'
		d "bad frame: w 0 is skipped and the lock released" 'dhw_unlock(r, DHW_LOCK_PROVIDER);
			memset(&d->pend' 'memset(&d->pend'
		d "hostile box" '	if (b->x1 > w) b->x1 = w;
	if (b->y1 > h) b->y1 = h;' '	(void)w; (void)h;'
		d "changed field" 'box_clip(&d->pend, w, h);' 'box_clip(&d->pend, DHW_LOAD(&r->w), DHW_LOAD(&r->h));' 'box_clip(&dmg, w, h);' 'box_clip(&dmg, DHW_LOAD(&r->w), DHW_LOAD(&r->h));'
		d "crc: the result is the CRC of the finished surface" 'c = crc_tab[(c ^ p[j * stride + i]) & 0xFF] ^ (c >> 8);' 'c = crc_tab[(c ^ p[j * stride + i]) & 0xFF] ^ (c >> 7);'
		d "the crc is not computed unless asked" 'if (d->c.want_crc) o->crc' 'if (1) o->crc'
		d "the handed-over scale is the region's" 'd->c.host.handover(d->c.host.ctx, sk, w, h, sc);' 'd->c.host.handover(d->c.host.ctx, sk, w, h, 100);'
		d "a scale changed after it was read" 'd->c.host.handover(d->c.host.ctx, sk, w, h, sc);' 'd->c.host.handover(d->c.host.ctx, sk, w, h, DHW_LOAD(&r->scale_pct));'
		d "only the damaged box is copied" 'int ok = copy_box(d, sk, &dmg);' 'box whole = { 0, 0, w, h }; int ok = copy_box(d, sk, &whole);'
		d "the surface is handed over after the region lock was released" 'int ok = copy_box(d, sk, &dmg);
		dhw_unlock(r, DHW_LOCK_PROVIDER);' 'int ok = copy_box(d, sk, &dmg);' 'd->c.host.handover(d->c.host.ctx, sk, w, h, sc);' 'd->c.host.handover(d->c.host.ctx, sk, w, h, sc); dhw_unlock(r, DHW_LOCK_PROVIDER);'
		d "a surface is counted before it is created" 'if (!reserve_with_credit(d, n * each, &credit)) {' 'if (0 && !reserve_with_credit(d, n * each, &credit)) {'
		d "limit: the damage kept pending is drawn" 'if (st != DHD_DREW) { o->status = st; return st; }' 'if (st != DHD_DREW) { memset(&d->pend, 0, sizeof d->pend); o->status = st; return st; }'
		d "backoff: a guest that only resizes waits" 'if (d->streak >= 2 && now && now < d->next_resize)' 'if (0)'
		d "stall: main never runs, alternating sizes: at most 4 surfaces live" '#define NS 4' '#define NS 8'
		d "progress: a failed creation is ERR and leaves" '		unreserve2(d, n * each);
		return st;' '		return st;'
		d "progress: random walk, closing gives every byte back and no private lock" 'os_unfair_lock_unlock(&d->mu);
	release_all(d, rel);
	int st = grow(d, w, h, credit);' 'release_all(d, rel);
	os_unfair_lock_unlock(&d->mu);
	int st = grow(d, w, h, credit);'
		d "progress: a window holding nothing while others hold the limit gets LIMIT" 'int why = live > have ? DHD_LATER : DHD_LIMIT;' 'int why = DHD_LATER;'
		d "limit: a larger pair waits while the surface on screen is still counted" 'int why = live > have ? DHD_LATER : DHD_LIMIT;' 'int why = DHD_LIMIT;'
		d "limit: a pair that can never fit is refused" '&& !have && live && reserve_with_credit' '&& !have && reserve_with_credit'
		d "limit: a shrinking window keeps its reclaimed bytes until the smaller pair is reserved" 'reclaim_ex(d, w, h, rel, &credit);' 'reclaim(d, w, h, rel);'
		d "progress: main running again, the window gets its second surface" 'if (d->sw && (f || d->tf < TF_MAX || (d->tf_tries <= TF_TRIES && now >= d->tf_at))) {' 'if (0) {'
		d "progress: a pair that does not fit makes only the surface that fits" 'if (!reserve_with_credit(d, n * each, &credit)) {' '{ if (d->c.host.trace) d->c.host.trace(d->c.host.ctx, DHD_T_CREATE); } if (!reserve_with_credit(d, n * each, &credit)) {'
		d "progress: a window on one surface with no room for a second answers LIMIT" 'if (d->topup_st == DHD_LIMIT) {' 'if (0) {'
		d "progress: an idle window gives back the bytes of its retired surfaces" 'reclaim(d, d->sw, d->sh, rel);
		for (int i = 0; i < NS; i++) left' 'for (int i = 0; i < NS; i++) left'
		d "progress: the second surface failing 3 times in a row gives ERR" 'if (d->tf >= TF_MAX) { // the second surface keeps failing in IOSurface: the caller tries again after a while, a few times' 'if (0) { // x'
		d "progress: a surface that came back into use after an idle call is not drawn into" '&& !IOSurfaceIsInUse(d->sf[i].s)) { d->sf[i].state = S_DRAWING;' ') { d->sf[i].state = S_DRAWING;'
		d "progress: a surface freed by an idle call that is in use again is not let go by a resize" '&& !IOSurfaceIsInUse(s->s)) empty_slot_ex' ') empty_slot_ex'
		d "progress: an idle call keeps a retired surface that is in use counted" 'if (s->state == S_RETIRED && !IOSurfaceIsInUse(s->s)) s->state = S_FREE;' 'if (s->state == S_RETIRED) s->state = S_FREE;' '&& !IOSurfaceIsInUse(s->s)) empty_slot_ex' ') empty_slot_ex'
		d "progress: an idle call does not let the surface on screen be drawn into" 'if (s->state == S_RETIRED && !IOSurfaceIsInUse(s->s)) s->state = S_FREE;' 'if ((s->state == S_RETIRED || s->state == S_SCREEN) && !IOSurfaceIsInUse(s->s)) s->state = S_FREE;'
		d "progress: an idle call keeps a retired surface that is in use counted, and says when to call again" 'left ? IDLE_RETRY_MS : 0' 'left * 0'
		d "progress: and lets it go, with no retry time" 'left ? IDLE_RETRY_MS : 0' 'IDLE_RETRY_MS + left * 0'
		d "progress: the failure count starts again with a size change" 'd->sw = d->sh = 0; d->tf = d->tf_tries = 0;' 'd->sw = d->sh = 0;'
		d "progress: that ERR carries a retry time of 1000 ms" 'd->tf_tries <= TF_TRIES && now && now < d->tf_at ?' '0 ?'
		d "progress: a retry that is not due creates nothing" '(d->tf_tries <= TF_TRIES && now >= d->tf_at)))' '(d->tf_tries <= TF_TRIES)))'
		d "progress: six timed retries, each creates once and doubles the time" '((uint64_t)TF_FIRST_MS << d->tf_tries++)' '((uint64_t)TF_FIRST_MS + 0 * d->tf_tries++)'
		d "progress: after the sixth only a present tries again" '(d->tf_tries <= TF_TRIES && now >= d->tf_at)))' '(now >= d->tf_at)))'
		d "progress: IOSurface works again, no present: the pending frame appears" '|| (d->tf_tries <= TF_TRIES && now >= d->tf_at)))' '))'
		d "progress: a present gives the whole set of six tries again" 'if (f) d->tf_tries = 0;' ''
		d "progress: a free surface is drawn into after the second surface failed while the lock was taken" 'if (k < 0) {' 'if (k < 0 || d->tf >= TF_MAX) {'
		d "progress: the last frame after a timed retry that drew is LATER" '} else d->tf = 0;' '} else d->tf += 0;'
		d "progress: an idle call that still holds a surface of an old size in use says when to call again" 'left += d->sf[i].state == S_RETIRED || (d->sf[i].state == S_FREE && (d->sf[i].w != d->sw || d->sf[i].h != d->sh));' 'left += d->sf[i].state == S_RETIRED;'
		d "progress: the retry time of a stalled window grows" 'return 8u << s; }' 'return 8u + 0 * s; }'
		d "stall: main never runs, alternating sizes: at most 4 surfaces live" 'if (s->state == S_FREE && (s->w != w || s->h != h) && !IOSurfaceIsInUse(s->s)) empty_slot_ex(d, i, rel, keep_credit);' 'if (s->s && (s->w != w || s->h != h)) empty_slot_ex(d, i, rel, keep_credit);'
		d "leak: 1,000 windows" 'if (dict) { s = IOSurfaceCreate(dict); CFRelease(dict); }' 'if (dict) { s = IOSurfaceCreate(dict); }'
		d "leak: 1,000 windows" 'for (int i = 0; i < n; i++) if (ns[i]) CFRelease(ns[i]);' ''
		muttsan draw_test dh_draw.c "a draw copies without the region lock" '		if (!lock_region(d)) {' '		if (!lock_region(d) && 0) {'
		muttsan draw_test dh_draw.c "contents are set without the private lock" 'void dhd_contents_set(dhd *d, IOSurfaceRef s) {
	os_unfair_lock_lock(&d->mu);' 'void dhd_contents_set(dhd *d, IOSurfaceRef s) {' '		break;
	}
	os_unfair_lock_unlock(&d->mu);
}' '		break;
	}
}'
		muttsan draw_test dh_draw.c "the limit counter is not atomic in reserve" '	do { if (n > l->cap || u > l->cap - n) return 0; } while (!__atomic_compare_exchange_n(&l->used, &u, u + n, 1, __ATOMIC_RELAXED, __ATOMIC_RELAXED));' '	if (n > l->cap || u > l->cap - n) return 0; l->used = u + n;'
		muttsan draw_test dh_draw.c "the limit counter is not atomic" 'static void unreserve(dhd_limit *l, uint64_t n) { if (l) __atomic_fetch_sub(&l->used, n, __ATOMIC_RELAXED); }' 'static void unreserve(dhd_limit *l, uint64_t n) { if (l) l->used -= n; }'
		;;
	wdraw)
		XSRC=(dh_window.c dh_region.c region_wrap.c mock_core.c dh_log.c dh_window_draw.c dh_draw.c)
		section wdraw win_draw 20
		W=dh_window_draw.c
		mut win_draw $W "draw: released with no doorbell, the retry draws the frame" '		*retry_ms = x->backoff_ms;
		return DHW_DRAW_RETRY;' '		return DHW_DRAW_DONE;'
		mut win_draw $W "draw: a present with a rect changes only the rect" 'atomic_store(&last_crc, r.crc);' 'atomic_store(&last_crc, r.crc ^ 1);'
		mut win_draw $W "draw: a frame is drawn at its size" 'atomic_store(&last_w, r.w); atomic_store(&last_h, r.h);' 'atomic_store(&last_w, r.h); atomic_store(&last_h, r.w);'
		mut win_draw $W "draw: BUSY retries double" 'x->backoff_ms = x->backoff_ms ? (x->backoff_ms < 64 ? x->backoff_ms * 2 : 64) : 1;' 'x->backoff_ms = 1;'
		mut win_draw $W "draw: one idle call follows each hand-over" '	x->idle_due = 1; x->idle_tries = 0; x->idle_ms = 0;' '	x->idle_tries = 0; x->idle_ms = 0;'
		mut win_draw $W "draw: a window at LIMIT draws when another window closes" '	lim_after(x, before, before_c);
	conn_put(x->conn_slot);' '	(void)before; (void)before_c;
	conn_put(x->conn_slot);'
		mut win_draw $W "draw: a window at LIMIT draws when another window shrinks" '	dhd_draw(x->d, f, &r);
	lim_after(x, before, before_c);' '	dhd_draw(x->d, f, &r);'
		mut win_draw $W "seam: IDLE retries double" 'x->idle_ms = x->idle_ms ? (x->idle_ms < 512 ? x->idle_ms * 2 : 512) : 16;' 'x->idle_ms = 16;'
		mut win_draw $W "seam: IDLE stops after 6 tries" 'if (r.retry_ms && x->idle_tries < 6) {' 'if (r.retry_ms && x->idle_tries < 60) {'
		mut win_draw $W "seam: ERR with no retry time waits for the next present" '		if (r.retry_ms) { *retry_ms = r.retry_ms; return DHW_DRAW_RETRY; }' '		{ *retry_ms = r.retry_ms ? r.retry_ms : 1000; return DHW_DRAW_RETRY; }'
		mut win_draw $W "draw: a window over its connection's limit draws when its connection's other window closes" '.lim_conn = x->cl, ' ''
		mut win_draw $W "draw: a window at LIMIT draws when another window closes" '.lim_conn = x->cl, .lim_prov = &prov_lim,' '.lim_conn = x->cl,'
		mutasan win_draw dh_window.c "the timer without a reference (use after free)" '	hold(w); // the timer' '	(void)0; // the timer'
		mutasan win_draw dh_window.c "the seam closed in close() under a draw (use after free)" '	dispatch_source_cancel(w->src);' '	if (w->seam->close) w->seam->close(w->draw); dispatch_source_cancel(w->src);'
		;;
	menu) # the format and the rules of a guest's menu, then a real NSMenu; nothing is shown, no question and no sound
		section menu menu_test 81
		mut menu_test dh_menu_state.h "5 seconds without an answer bring the provider's question" 'now >= s->deadline ? DHM_ASK_USER : DHM_NOTHING; }' 'now > s->deadline + 1 ? DHM_ASK_USER : DHM_NOTHING; }'
		mut menu_test dh_menu_state.h "Quit without a program to tell asks the user" 'if (!s->owner) return DHM_ASK_USER;' 'if (!s->owner) return DHM_NOTHING;'
		mut menu_test dh_menu_state.h "no choice from the old menu while a new one waits" 's->owner && s->shown == s->newest;' 's->owner && s->shown;'
		mut menu_test dh_menu_state.h "another connection is refused" 'if (s->owner && s->owner != who) return 0;' ''
		mut menu_test dh_menu_state.h "has all the time" 's->asked && !s->asking && now' 's->asked && now'
		section menuapp menu_app_test 30
		W=dh_window_menu.m
		mut menu_app_test $W "a choice from the old menu while the new one waits does nothing but beep" '	if (!ok) DHS_BEEP();' ''
		mut menu_app_test $W "before the program's menu stand the provider's own Hide and Quit" '	NSApp.mainMenu = plain_menu();
	NSNotificationCenter' '	NSNotificationCenter'
		mut menu_app_test $W "its menu goes, Hide and Quit stay" 'if (gone) { free(b); NSApp.mainMenu = plain_menu(); return; }' 'if (gone) { free(b); NSApp.mainMenu = nil; return; }'
		mut menu_app_test $W "then the user is asked and the program goes on" 'if (t == DHM_ASK_USER) [self ask:@"It does not answer. Unsaved work is lost."];' '(void)t;'
		mut menu_app_test $W "an item of the menu before does nothing" 'dhm_choice_ok(&st) && [i.representedObject unsignedIntValue] == st.shown;' 'dhm_choice_ok(&st);'
		mut menu_app_test $W "an open menu is not changed" '	if (open_menus) return; // the end' '	// the end'
		mut menu_app_test $W "an item with Cmd-Q of the guest has no shortcut" 'if (!key || dhw_menu_key_reserved(key, mods)) continue;' 'if (!key) continue;'
		;;
	hostile)
		XSRC=(dh_window.c dh_region.c region_wrap.c mock_core.c dh_log.c dh_window_draw.c dh_draw.c)
		section hostile win_hostile 41
		mut win_hostile dh_window_shm.h "hostile: the provider was ended" 'static inline int dhw_lock_try(dhw_region *r, uint32_t who) {
	uint32_t *own = dhw_own_word(r, who);' 'static inline int dhw_lock_try(dhw_region *r, uint32_t who) {
	uint32_t *own = dhw_own_word(r, who);
	if (who == DHW_LOCK_PROVIDER) { uint32_t e = 0; return __atomic_compare_exchange_n(own, &e, 1u, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED); }'
		mut win_hostile win_proc.h "helper: ended by" 'case WP_QUIT: _exit(0);' 'case WP_QUIT: _exit(7);'
		mut win_hostile dh_draw.c "hostile: the provider was ended" 'dh_shared_out(row, src + (size_t)j * ss + (size_t)b->x0 * 4, (size_t)(b->x1 - b->x0) * 4);' 'memcpy(row, src + (size_t)j * ss + (size_t)b->x0 * 4, (size_t)(b->x1 - b->x0) * 4);'
		;;
	input)
		section input input_test 280
		M() { mut input_test dh_host_input.h "$@"; }
		M2() { mut input_test input_test.m "$@"; }
		M "text input: Command bypasses inputContext" 'return active && !drop_text && !(modifier_flags & NSEventModifierFlagCommand);' 'return active && !drop_text;'
		M "text input: dropText bypasses inputContext" 'return active && !drop_text && !(modifier_flags & NSEventModifierFlagCommand);' 'return active && !(modifier_flags & NSEventModifierFlagCommand);'
		M "text input: inactive bypasses inputContext" 'return active && !drop_text && !(modifier_flags & NSEventModifierFlagCommand);' 'return !drop_text && !(modifier_flags & NSEventModifierFlagCommand);'
		M "f7: a key-up with Command in the key window of ours is forwarded" 'return is_key_up && (modifier_flags & NSEventModifierFlagCommand) && key_window_is_ours;' 'return 0 && is_key_up && (modifier_flags & NSEventModifierFlagCommand) && key_window_is_ours;'
		M "f7: not a key-down" 'return is_key_up && (modifier_flags' 'return (modifier_flags'
		M "f7: not without Command" 'return is_key_up && (modifier_flags & NSEventModifierFlagCommand) &&' 'return is_key_up && ((modifier_flags & NSEventModifierFlagCommand) || modifier_flags != 0) &&'
		M "f7: not when the key window is not ours" '(modifier_flags & NSEventModifierFlagCommand) && key_window_is_ours;' '(modifier_flags & NSEventModifierFlagCommand) && (key_window_is_ours || 1);'
		M "f7: a key whose down was not sent gets no up" '		if (!held) return 0;' ''
		M "mouse: y is flipped" '(view.height - pt.y) * scale_pct' 'pt.y * scale_pct'
		M "mouse: points times the told scale" '*x = dhi_sat(pt.x * scale_pct / 100.0);' '*x = dhi_sat(pt.x);'
		M "mouse: INSIDE is decided before clamping" 'pt.x < view.width && pt.y > 0' 'pt.x < view.width * 2 && pt.y >= -1e9'
		M "mouse: top edge is the first row" 'pt.y <= view.height ? DH_EVF_INSIDE : 0' 'pt.y < view.height ? DH_EVF_INSIDE : 0'
		M "mouse: bottom edge is outside" 'pt.y > 0 &&' 'pt.y >= 0 &&'
		M "mouse: the time stamp is split" '(uint32_t)(ns >> 32);' '0;'
		M "time: dhi_now_ns is CLOCK_UPTIME_RAW" 'clock_gettime_nsec_np(CLOCK_UPTIME_RAW); }
static inline int dhi_key_held' 'clock_gettime_nsec_np(CLOCK_REALTIME); }
static inline int dhi_key_held'
		M "close request is type 11" 'dhi_put(o, DH_EV_CLOSE_REQUEST,' 'dhi_put(o, DH_EV_APP_ACTIVATE,'
		M "scroll: lines, dx high and dy low" 'code = DH_SCROLL_CODE(dx, dy);' 'code = DH_SCROLL_CODE(dy, dx);'
		M "scroll: the int16 limit, direct" 'if (w > 32767.0) { w = 32767.0; *acc = 0; } else if (w < -32768.0) { w = -32768.0; *acc = 0; } else *acc = t - w;' '*acc = t - w;'
		M "scroll: a fraction of a line sends nothing yet" 'if (dx == 0 && dy == 0) return 0;' ''
		M "scroll: slow scrolling adds up" 'double t = *acc + d, w = trunc(t);' 'double t = d, w = trunc(t);'
		M "scroll: a reversal drops the remainder" 'if (d * *acc < 0) *acc = 0;' ''
		M "scroll: losing the key drops the remainder" '	st->acc_x = st->acc_y = 0;
	o = dhi_put(o, DH_EV_FOCUS' '	o = dhi_put(o, DH_EV_FOCUS'
		M "key: up while Command is held" '		if (!held) return 0;' '		if (!held || (e.modifierFlags & NSEventModifierFlagCommand)) return 0;'
		M "key: Enter on the keypad (76) gives 3" 'uint32_t x = code == 76 ? 3 : dhi_char(chars, code)' 'uint32_t x = dhi_char(chars, code)'
		M "key: arrows, function keys, Help" 'if (dhi_no_char(code) || dhi_scalars' '(void)code; if (dhi_scalars'
		M "key: a function-key value (U+F700) gives 0" '(v[0] >= 0xF700 && v[0] <= 0xF7FF)) return 0;' '0) return 0;'
		M "key: U+F8FF of Option Shift K is kept in x" '(v[0] >= 0xF700 && v[0] <= 0xF7FF)) return 0;' 'v[0] >= 0xF700) return 0;'
		M "key: one scalar above the BMP is in x" '(v[0] >= 0xF700 && v[0] <= 0xF7FF)) return 0;' 'v[0] >= 0xF700) return 0;'
		M "key: up has x and y 0" 'dhi_put(out, DH_EV_KEY_UP, 0, 0, 0, kc, mods, ns);' 'dhi_put(out, DH_EV_KEY_UP, 0, (int32_t)dhi_char(e.characters, kc), 0, kc, mods, ns);'
		M "key: shift and repeat: x the produced character, y the one without" 'dhi_char(e.charactersIgnoringModifiers, code)' 'dhi_char(chars, code)'
		M "text: several characters are TEXT events" 'dhi_scalars(s, v, 2) != 1 ||' 'dhi_scalars(s, v, 2) < 1 ||'
		M "text: the TEXT carries the repeat flag" 'o = dhi_put(o, DH_EV_TEXT, fl, 0, 0, v[i]' 'o = dhi_put(o, DH_EV_TEXT, 0, 0, 0, v[i]'
		M "text: none with command" 'if (code != 76 && total > 1 && !(e.modifierFlags & (NSEventModifierFlagControl | NSEventModifierFlagCommand))) {' 'if (code != 76 && total > 1 && !(e.modifierFlags & NSEventModifierFlagControl)) {'
		M "modifier: left shift down" '	case NSEventTypeFlagsChanged: return dhi_flags_changed(st, e, ns, out);
' ''
		M "focus lost: the letter, the button and Command" 'if (st->buttons >> b & 1)' 'if (0)'
		M "focus lost: the letter, the button and Command" 'if (dhi_key_held(st, c) && !dhi_modkey_of(c)) {' 'if (0) {'
		M "focus lost: the letter, the button and Command" 'if (c != DHI_CAPS && dhi_key_held(st, c)) {' 'if (0) {'
		M "focus gained with Shift down" 'if (want == dhi_key_held(st, k->code)) continue;' 'if (want) continue;'
		M "im table: method: composition starts" 'if (!layout) return DHI_KEY_USED;' 'if (0) return DHI_KEY_USED;'
		M "im table: method: other text with nothing composing" 'layout ? DHI_KEY_TEXT_FOLLOWS : DHI_KEY_USED' 'DHI_KEY_TEXT_FOLLOWS'
		M "im table: method: plain typing" 'if (!mb && !ma) {' 'if (!mb && !ma && layout) {'
		M "im table: method: a command with text keeps the text and the key" 'if (cmd) return ins > 0 && !(own && !mb && ins == 1) ? DHI_KEY_TEXT_THEN_KEY : DHI_KEY_PLAIN;' 'if (0 && cmd) return DHI_KEY_PLAIN;'
		M "im table: layout: a command with inserted text and no composition keeps the text" 'if (cmd) return ins > 0 && !(own && !mb && ins == 1) ? DHI_KEY_TEXT_THEN_KEY : DHI_KEY_PLAIN;' 'if (cmd) return DHI_KEY_PLAIN;'
		M "im table: layout: a command with the key's own text is plain" '!(own && !mb && ins == 1) ?' '1 ?'
		M "im table: layout: Option E as an empty event" 'if (ins == 0) return DHI_KEY_PLAIN;' 'if (ins == 0 && 0) return DHI_KEY_PLAIN;'
		M "im table: layout: plain typing" 'if (ins == 1 && own) return DHI_KEY_PLAIN;' 'if (ins == 1 && own && 0) return DHI_KEY_PLAIN;'
		M "im table: layout: two characters equal to the key" 'if (ins == 1 && own)' 'if (own)'
		M "im table: layout: a dead key itself" 'if (!mb) return ins > 0 ? DHI_KEY_TEXT_FOLLOWS : DHI_KEY_DEAD;' 'if (!mb) return DHI_KEY_USED;'
		M "im table: layout: a second dead key with the first one" 'if (ma) return ins > 0 ? DHI_KEY_TEXT_FOLLOWS : DHI_KEY_DEAD;' 'if (ma) return DHI_KEY_DEAD;'
		M "im table: layout: Backspace after a dead key" 'if (!ins) return DHI_KEY_PLAIN;' ''
		M "im table: layout: a character after a dead key" 'if (!ins) return DHI_KEY_PLAIN;' 'if (!ins) return DHI_KEY_PLAIN; if (ins) return DHI_KEY_TEXT_THEN_KEY;'
		M "dead (reasoning): Option E that makes marked text is DEAD" 'mode == DHI_KEY_TEXT_FOLLOWS || mode == DHI_KEY_DEAD ? DHI_X_ZERO' 'mode == DHI_KEY_TEXT_FOLLOWS ? DHI_X_ZERO'
		M "dead key then Return, characters hold the accent and CR" 'mode == DHI_KEY_TEXT_THEN_KEY ? DHI_X_LAST : DHI_X_CHAR' 'mode == DHI_KEY_TEXT_THEN_KEY ? DHI_X_ZERO : DHI_X_CHAR'
		M "dead key then a function-key value" 'x = l != 0 && !(l >= 0xF700 && l <= 0xF7FF) ?' 'x = l != 0 && !(0 && l >= 0xF700 && l <= 0xF7FF) ?'
		M "dead key then Left with a letter" 'uint32_t l = dhi_no_char(code) ? 0 : dhi_last_scalar(chars);' 'uint32_t l = dhi_last_scalar(chars);'
		M "dead key then Return, characters hold the accent and CR" '? l : 0;' '? 0 : 0;'
		M "dead key then Return with a very long characters string" 'uint32_t c = [s characterAtIndex:n - 1];' 'uint32_t c = [s characterAtIndex:0];'
		M "last scalar: a surrogate pair at the end" 'if (c >= 0xDC00 && c <= 0xDFFF && n >= 2)' 'if (0)'
		M "dead key then Shift Tab" 'if (x == 9 && y == 25) x = 25;' ''
		M "measured: dead key, then Shift Tab" 'if (x == 9 && y == 25) x = 25;' ''
		M "im (measured): the input source of this process" 'int r = dhi_type_is_layout(t);' 'int r = dhi_type_is_layout(t) && 0;'
		M "source type: an input mode is not" 'static inline int dhi_type_is_layout(CFStringRef t) { return t && CFEqual(t, kTISTypeKeyboardLayout); }' 'static inline int dhi_type_is_layout(CFStringRef t) { (void)t; return 1; }'
		M "im insert: two inserts add up" 'im->inserted += n;' 'im->inserted = n;'
		M "im insert: a later insert equal to the key" 'im->own = im->inserted == 0 && key &&' 'im->own = key &&'
		M "im insert: two inserts add up" 'im->own = im->inserted == 0 && key && [str isEqualToString:key.characters];' 'im->own = im->own || (im->inserted == 0 && key && [str isEqualToString:key.characters]);'
		M "im table: layout: text and a new dead key at once" 'if (!mb) return ins > 0 ? DHI_KEY_TEXT_FOLLOWS : DHI_KEY_DEAD;' 'if (!mb) return DHI_KEY_DEAD;'
		M "im table: method: text with a new composition" 'if (!layout) return DHI_KEY_USED;' 'if (!layout && !(ins > 0 && !mb)) return DHI_KEY_USED;'
		M "text insert: exactly 200 scalars" '*truncated = total > DHI_TEXT_MAX;' '*truncated = total >= DHI_TEXT_MAX;'
		M "im table: layout: own text completing a dead key, with a command" '!(own && !mb && ins == 1) ?' '!(own && ins == 1) ?'
		M "im table: layout: two characters equal to the key's, with a command" '!(own && !mb && ins == 1) ?' '!(own && !mb) ?'
		M2 "measured harness: a child that crashes" 'if (!WIFEXITED(st_) || WEXITSTATUS(st_) != 0) {' 'if (0) {'
		M2 "measured harness: a child that prints nothing" '*layout < 0 || ends != 1 || slines != nk' '0'
		M2 "measured harness: a child that prints one line too many" 'else if (!bad) { bad = 1;' 'else if (0) { bad = 1;'
		M2 "measured harness: no skips where Option E is a dead key" 'return sscanf(first_line, "S %d %d %d", &m, &mb, &ma) == 3 && ma == 0;' 'return sscanf(first_line, "S %d %d %d", &m, &mb, &ma) == 3 && ma >= 0;'
		M2 "measured harness: skips are allowed where the source is not a layout" 'int m, mb, ma; if (!layout) return 1;' 'int m, mb, ma; if (!layout) return 0;'
		M2 "measured harness: skips are allowed where Option E makes no marked text" 'first_line, "S %d %d %d", &m, &mb, &ma) == 3 && ma == 0;' 'first_line, "S %d %d %d", &m, &mb, &ma) == 3 && ma < 0;'
		M2 "measured harness: no skip when marked text appears but the mode is not DEAD" 'first_line, "S %d %d %d", &m, &mb, &ma) == 3 && ma == 0;' 'first_line, "S %d %d %d", &m, &mb, &ma) == 3 && m != 3;'
		M2 "measured harness: a child with a sanitizer report" 'if (san) {' 'if (0 && san) {'
		M "dead key then keypad Enter with only the accent" 'if (xmode == DHI_X_LAST && code != 76)' 'if (xmode == DHI_X_LAST)'
		M "held: a DEAD key is remembered" 'dhi_key_set(st, kc, 1);' 'if (mode != DHI_KEY_DEAD) dhi_key_set(st, kc, 1);'
		M "held: a TEXT_THEN_KEY key is remembered" 'dhi_key_set(st, kc, 1);' 'if (mode != DHI_KEY_TEXT_THEN_KEY) dhi_key_set(st, kc, 1);'
		M "held: a TEXT_FOLLOWS key is remembered" 'dhi_key_set(st, kc, 1);' 'if (mode != DHI_KEY_TEXT_FOLLOWS) dhi_key_set(st, kc, 1);'
		M "held: a USED key is not remembered" 'if (mode == DHI_KEY_USED) return 0;' 'if (mode == DHI_KEY_USED) { dhi_key_set(st, kc, 1); return 0; }'
		M "dead (reasoning): E that completes it is TEXT_FOLLOWS" 'xmode == DHI_X_ZERO ? 0 : (int32_t)x' '(int32_t)x'
		M "dead (reasoning): several characters inserted by a key are sent once" 'dhi_no_char(code) || xmode ? 0' 'dhi_no_char(code) ? 0'
		M "dead (reasoning): a dead key completed without marked text" 'im->own = im->inserted == 0 && key && [str isEqualToString:key.characters];' 'im->own = key != nil;'
		M "input method (reasoning): Korean Return commits" 'static inline void dhi_im_command(dhi_im *im) { im->cmd = 1; }' 'static inline void dhi_im_command(dhi_im *im) { (void)im; }'
		M "text insert: TAB, LF and CR are text" 'if ((v[i] < 0x20 && v[i] != 9 && v[i] != 10 && v[i] != 13) ||' 'if (v[i] < 0x20 ||'
		M "text insert: NUL, control characters, DEL and U+F700" 'if ((v[i] < 0x20 && v[i] != 9 && v[i] != 10 && v[i] != 13) || v[i] == 0x7F || (v[i] >= 0xF700 && v[i] <= 0xF7FF)) continue;
		dhi_put(&out[n++]' 'dhi_put(&out[n++]'
		M "text insert: U+F8FF is text" 'v[i] <= 0xF7FF)) continue;
		dhi_put(&out[n++]' 'v[i] <= 0xF8FF)) continue;
		dhi_put(&out[n++]'
		M "text: U+F8FF in several characters is TEXT" 'v[i] <= 0xF7FF)) continue;
			o = dhi_put' 'v[i] <= 0xF8FF)) continue;
			o = dhi_put'
		M "im: dhi_text_insert is cut at 200 scalars" '*truncated = total > DHI_TEXT_MAX;' '*truncated = 0;'
		M "mouse: the right edge is outside" 'pt.x < view.width && pt.y > 0 &&' 'pt.x <= view.width && pt.y > 0 &&'
		M "button 32 is not input" 'if (button && (code >= 32 ||' 'if (button && (code > 32 ||'
		M "focus lost: the release is where a plain move last was" 'st->last_x = x; st->last_y = y; st->last_fl = fl;' 'if (type != DH_EV_MOUSE_MOVE) { st->last_x = x; st->last_y = y; st->last_fl = fl; }'
		M "held: the up with an unusable view has INSIDE" 'dhi_put(out, type, st->last_fl, st->last_x' 'dhi_put(out, type, 0, st->last_x'
		M "mouse: pixels round down" '(int32_t)floor(v);' '(int32_t)ceil(v);'
		M "held: a left up without a down is dropped" '(type != DH_EV_MOUSE_DOWN && !(st->buttons >> code & 1))' '0'
		M "held: a drag without a down is dropped" '(type != DH_EV_MOUSE_DOWN && !(st->buttons >> code & 1))' '(type == DH_EV_MOUSE_UP && !(st->buttons >> code & 1))'
		M "held: a drag of another button than the held one is dropped" '(type != DH_EV_MOUSE_DOWN && !(st->buttons >> code & 1))' '(type != DH_EV_MOUSE_DOWN && !st->buttons)'
		M "held: after the up" '	else if (type == DH_EV_MOUSE_UP) st->buttons &= ~(1u << code);' ''
		M "held: a key up without a down is dropped" '		if (!held) return 0;' ''
		M "held: a second key up is dropped" '		dhi_key_set(st, kc, 0);
		dhi_put(out, DH_EV_KEY_UP' '		dhi_put(out, DH_EV_KEY_UP'
		M "held: a repeat of a key the guest does not have is a first press" 'fl = e.isARepeat && held ? ' 'fl = (e.isARepeat && held) || e.isARepeat ? '
		M "held: a key code from 128 is not input" '		if (kc >= 128) return 0;' ''
		M "button 40 is not input" 'if (button && (code >= 32 ||' 'if (button && (0 ||'
		M "held: an up with an unusable view still releases" 'if (type != DH_EV_MOUSE_UP) return 0; // the release' 'return 0; // the release'
		M "held: a down with an unusable view is not held" 'if (type != DH_EV_MOUSE_UP) return 0; // the release' 'if (0) return 0; // the release'
		M "focus lost: the release is at the last pointer position" 'st->last_x = x; st->last_y = y; st->last_fl = fl;' 'if (type == DH_EV_MOUSE_DOWN) { st->last_x = x; st->last_y = y; st->last_fl = fl; }'
		M "focus lost: the release is at the last pointer position, inside" 'st->last_x = x; st->last_y = y; st->last_fl = fl;' 'st->last_x = x; st->last_y = y;'
		M "focus lost: the release is not inside when the pointer was not" 'o = dhi_put(o, DH_EV_MOUSE_UP, st->last_fl,' 'o = dhi_put(o, DH_EV_MOUSE_UP, DH_EVF_INSIDE,'
		M "im: a consumed key-down is not sent" '			if (mode == DHI_KEY_USED) return 0;' '			if (mode == DHI_KEY_USED && 0) return 0;'
		M "im: a key whose down was sent still gets its up" '		if (!held) return 0;' '		if (!held || mode == DHI_KEY_USED) return 0;'
		M "im: modifier keys are reported during a composition" 'case NSEventTypeFlagsChanged: return dhi_flags_changed' 'case NSEventTypeFlagsChanged: if (mode == DHI_KEY_USED) return 0; return dhi_flags_changed'
		M "im: dhi_text_insert gives one TEXT per scalar" 'v[i], dhi_mods(mods), ns);' 'v[i], 0 * mods, ns);'
		M "im: dhi_text_insert carries the repeat flag" 'DH_EV_TEXT, repeat ? DH_EVF_REPEAT : 0,' 'DH_EV_TEXT, 0 * repeat,'
		M "im: dhi_text_insert is cut at 200 scalars" '#define DHI_TEXT_MAX 200u' '#define DHI_TEXT_MAX 100u'
		M "text: a key-down of 201 characters" '#define DHI_TEXT_MAX 200u' '#define DHI_TEXT_MAX 100u'
		M "key: keypad Clear (71) gives 0 and 0" '113, 106, 64, 79, 80, 90, 71 };' '113, 106, 64, 79, 80, 90 };'
		M "key: Shift and Tab gives 25 and 25" 'v[0] == 0 || (v[0]' 'v[0] < 0x20 || (v[0]'
		M "text: with Option the text is sent" 'NSEventModifierFlagControl | NSEventModifierFlagCommand))) {' 'NSEventModifierFlagControl | NSEventModifierFlagCommand | NSEventModifierFlagOption))) {'
		M "focus gained with fn down" '(!k->devs || ((flags & k->devs) ? (flags & k->dev) != 0 : i % 2 == 0))' '(k->mod && (!k->devs || ((flags & k->devs) ? (flags & k->dev) != 0 : i % 2 == 0)))'
		M "focus lost releases fn" 'if (c != DHI_CAPS && dhi_key_held(st, c)) {' 'if (c != DHI_CAPS && dhi_modkeys[i].mod && dhi_key_held(st, c)) {'
		M "focus gained: FOCUS 1 carries the mods" 'DH_EV_FOCUS, 0, 0, 0, 1, dhi_mods(flags), ns);' 'DH_EV_FOCUS, 0, 0, 0, 1, 0, ns);'
		M "modifier: each of the 8 left and right keys" '{ 56, NSEventModifierFlagShift, 0x2, 0x6,' '{ 56, NSEventModifierFlagShift, 0x4, 0x6,'
		M "modifier: each of the 8 left and right keys" '{ 60, NSEventModifierFlagShift, 0x4, 0x6,' '{ 60, NSEventModifierFlagShift, 0x2, 0x6,'
		M "modifier: each of the 8 left and right keys" '{ 59, NSEventModifierFlagControl, 0x1, 0x2001,' '{ 59, NSEventModifierFlagControl, 0x2000, 0x2001,'
		M "modifier: each of the 8 left and right keys" '{ 62, NSEventModifierFlagControl, 0x2000, 0x2001,' '{ 62, NSEventModifierFlagControl, 0x1, 0x2001,'
		M "modifier: each of the 8 left and right keys" '{ 58, NSEventModifierFlagOption, 0x20, 0x60,' '{ 58, NSEventModifierFlagOption, 0x40, 0x60,'
		M "modifier: each of the 8 left and right keys" '{ 61, NSEventModifierFlagOption, 0x40, 0x60,' '{ 61, NSEventModifierFlagOption, 0x20, 0x60,'
		M "modifier: each of the 8 left and right keys" '{ 55, NSEventModifierFlagCommand, 0x8, 0x18,' '{ 55, NSEventModifierFlagCommand, 0x10, 0x18,'
		M "modifier: each of the 8 left and right keys" '{ 54, NSEventModifierFlagCommand, 0x10, 0x18,' '{ 54, NSEventModifierFlagCommand, 0x8, 0x18,'
		M "scroll: a gesture start drops the remainder" 'if (e.phase & (NSEventPhaseBegan | NSEventPhaseMayBegin)) st->acc_x = st->acc_y = 0;' ''
		M "scroll: a gesture that may begin drops it too" '(NSEventPhaseBegan | NSEventPhaseMayBegin)' 'NSEventPhaseBegan'
		M "scroll: dx and dy keep their own remainders" 'dhi_lines(&st->acc_y, e.deltaY)' 'dhi_lines(&st->acc_x, e.deltaY)'
		M "mouse: pixels round down" '(int32_t)floor(v);' '(int32_t)lround(v);'
		M "button 2: down, code 2" 'case NSEventTypeOtherMouseDown: type = DH_EV_MOUSE_DOWN; code = (uint32_t)e.buttonNumber;' 'case NSEventTypeOtherMouseDown: type = DH_EV_MOUSE_DOWN; code = 1;'
		M "button 2: drag, code 2" 'case NSEventTypeOtherMouseDragged: type = DH_EV_MOUSE_DRAG; code = (uint32_t)e.buttonNumber;' 'case NSEventTypeOtherMouseDragged: type = DH_EV_MOUSE_DRAG; code = 1;'
		M "button 2: up" 'case NSEventTypeOtherMouseUp: type = DH_EV_MOUSE_UP; code = (uint32_t)e.buttonNumber;' 'case NSEventTypeOtherMouseUp: type = DH_EV_MOUSE_UP; code = 1;'
		M "random:" '		if (!held) return 0;' ''
		M "random:" 'fl = e.isARepeat && held ? ' 'fl = (e.isARepeat && held) || e.isARepeat ? '
		M "random:" '	else if (type == DH_EV_MOUSE_UP) st->buttons &= ~(1u << code);' ''
		M "random:" '		if (c != DHI_CAPS && dhi_key_held(st, c)) {' '		if (0) {'
		;;
	esac
done
if [ ${#SAN[@]} -gt 0 ]; then case "${SAN[0]}" in # the plants run with every sanitizer run: a report must turn a section red even with all case lines ok
	-fsanitize=undefined) XSRC=(); plant undefined shm_test shm_test.c "undefined: a signed overflow in the parent" 'int main(void) {' 'int main(void) { volatile int ov = 2147483647; ov = ov + 1;' ;;
	-fsanitize=thread) XSRC=(dh_window.c dh_region.c region_wrap.c mock_core.c dh_log.c dh_window_draw.c dh_draw.c); plant thread win_hostile win_proc.h "thread: a data race in the helper process only" '// ---- the helper process ----' 'static int wp_g; static void *wp_race(void *a) { (void)a; for (int i = 0; i < 200000; i++) wp_g++; return 0; }
// ---- the helper process ----' '		case WP_DRAIN: // the guest reads' '		case WP_DRAIN: { pthread_t t; pthread_create(&t, 0, wp_race, 0); for (int i = 0; i < 200000; i++) wp_g++; pthread_join(t, 0); }
			// the guest reads' ;;
	esac; fi
echo "== $n cases ok, $bad failed"
[ "$MUTFROM" -le 1 ] || [ $MUTS = 0 ] || echo "PARTIAL from $MUTFROM: the mutations before number $MUTFROM of each section were not run; this is not a full run"
[ $bad -eq 0 ]
