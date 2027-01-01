#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Mutation probes of the loopback: each copy of the sources with one planted bug must make its suite fail (and the unmutated copy
# must pass it). Usage: mutants.sh [ARCH] (default: this host's); needs a V0 clip from ../v2/clips.sh (made here).
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
. "$HERE/../../../../../src/startup/mldr/macos/host/host_arch.sh"
ARCH=${1:-$HOST_ARCH}
export UBSAN_OPTIONS=print_stacktrace=1
ONLY=${2:-} # a substring of a mutant name: run just those
T=$(mktemp -d "${TMPDIR:-/tmp}/lbmut.XXXXXX")
trap 'rm -rf "$T"' EXIT
"$HERE/../v2/clips.sh" "$T/clips" >/dev/null
CLIP=$T/clips/a.mov
run() { if [ "$ARCH" = "$HOST_ARCH" ]; then timeout 240 "$@"; else timeout 240 arch -"$ARCH" "$@"; fi; }

# name | file | old | new | suite | sanitizer | what the failing run must print, so that a time limit under load is no kill
MUTANTS=(
'token off by one|dh_vdec_loopback.c|dh_set_u64(&f->token_lo, &f->token_hi, x.token);|dh_set_u64(\&f->token_lo, \&f->token_hi, x.token + 1);|rules|plain|dropped token'
'flush token high word lost|dh_vdec_loopback.c|dh_u64(token_lo, token_hi), kCMTimeInvalid|dh_u64(token_lo, token_hi & 0), kCMTimeInvalid|rules|plain|barrier token'
'flush queued ahead of earlier frames|dh_vdec_loopback.c|		if (s->tail)\n			s->tail->next = r;|		if (flags == VDEC_REC_BARRIER) {\n			r->next = s->head;\n			s->head = r;\n			if (!s->tail)\n				s->tail = r;\n		} else if (s->tail)\n			s->tail->next = r;|rules|plain|a frame after the barrier'
'FORMAT flag stripped from submit|dh_vdec_loopback.c|	r->flags = flags;|	r->flags = flags \& ~VDEC_REC_FORMAT;|rules|plain|dropped token'
'terminal flag masked out|dh_vdec_loopback.c|DH_VFF_TERMINAL);|0);|faults|plain|terminal: kind'
'poison does not break the ring|lb_io.c|			s->poisoned = 1;\n			*r = (vdec_rec){ 0 };\n			pthread_mutex_unlock(&lb_G);\n			return -1;|			*r = (vdec_rec){ 0 };\n			pthread_mutex_unlock(\&lb_G);\n			return 0;|faults|plain| 0 terminal'
'ring limit ignored|dh_vdec_loopback.c|s->used + total > s->ring_bytes)\n		if|0 \&\& s->used + total > s->ring_bytes)\n		if|rules|plain|the ring never filled'
'record size limit off|dh_vdec_loopback.c|total > s->ring_bytes / 2|total > s->ring_bytes|rules|plain|record above half the ring'
'timeouts return at once|lb_io.c|return pthread_cond_timedwait(&s->cv, &lb_G, &d->until) == ETIMEDOUT;|return 1;|rules|plain|create -'
'copy error keeps the slot|dh_vdec_loopback.c|	pthread_mutex_lock(&lb_G); /* the slot is released even when the copy was refused */|	if (bad) {\n		lb_unref(s);\n		return DH_E_INVAL;\n	}\n	pthread_mutex_lock(\&lb_G);|rules|plain|the slot was kept after a refused copy'
'create limit ignored|lb_session.c|lb_live + lb_creating >= lb_max_live|0|faults|plain|second session over the limit'
'injected create failure ignored|lb_session.c|lb_fail_n > 0|0|faults|plain|injected LIMIT'
'swallow ignored|dh_vdec_loopback.c|x.token == lb_swallow|0|faults|plain|tokens, token 2 1'
'gone does not wake waiters|lb_session.c|	for (session *s = lb_sessions; s; s = s->next) {\n		s->gone = 1;\n		pthread_cond_broadcast(&s->cv);\n	}|	for (session *s = lb_sessions; s; s = s->next)\n		s->gone = 1;|faults|plain|a blocked next did not return'
'a destroyed session is not reported|lb_io.c|s->gone ? DH_E_PROVIDER_GONE : s->dead ? DH_E_HANDLE : 0;|s->gone ? DH_E_PROVIDER_GONE : 0;|threads|plain|destroy did not wake next'
'no reference taken by a call|lb_io.c|				s->refs++;\n				*out = s;|				*out = s;|threads|asan|heap-use-after-free'
'the reference of create is not dropped|lb_session.c|		lb_unref(s); /* the reference of create */\n||rules|plain| sessions created, '
'poke without the lock|lb_io.c|	pthread_mutex_lock(&lb_G);\n	if (s->eng)\n		vdec_engine_poke(s->eng);\n	pthread_mutex_unlock(&lb_G);|	vdec_engine *e = s->eng;\n	nanosleep(\&(struct timespec){ 0, 20000000 }, NULL);\n	if (e)\n		vdec_engine_poke(e);|threads|asan|in vdec_engine_poke'
'a flags value breaks the ring|lb_io.c|if (x->poison)|if (x->poison + (x->flags == 0xFFFFFFFFu))|rules|plain|all flag bits: kind'
'a gone provider does not end a submit|dh_vdec_loopback.c|while (!(e = lb_state(s)) && s->used|while (!(e = s->dead ? DH_E_HANDLE : 0) \&\& s->used|faults|plain|a blocked submit did not return'
)

for m in "${MUTANTS[@]}"; do
	IFS='|' read -r name file old new suite san want <<<"$m"
	case "$name" in *"$ONLY"*) ;; *) continue ;; esac
	D=$T/m
	rm -rf "$D"
	mkdir "$D"
	cp "$HERE"/*.c "$HERE"/*.h "$D"/
	python3 - "$D/$file" "$old" "$new" <<'PY'
import sys
p, old, new = sys.argv[1:4]
old = old.replace('\\n', '\n').replace('s->cv', 's->cv')
new = new.replace('\\n', '\n').replace('\\&', '&')
t = open(p).read()
if old not in t:
    sys.exit("mutant does not apply: " + old)
open(p, 'w').write(t.replace(old, new, 1))
PY
	"$HERE/build.sh" "$ARCH" "$san" "$T/mut" "$D" 2>"$T/cc.log" || { cat "$T/cc.log"; echo "mutant '$name' does not build" >&2; exit 1; }
	if run "$T/mut" "$suite" "$CLIP" >"$T/out" 2>&1; then
		echo "SURVIVED: $name ($suite)"
		survived=1
	elif ! grep -qF -- "$want" "$T/out"; then
		echo "WRONG REASON: $name ($suite) does not print '$want': $(tail -1 "$T/out" | cut -c1-110)"
		survived=1
	else
		echo "killed: $name ($suite): $(grep -F -m1 -- "$want" "$T/out" | sed "s|$HERE/||" | cut -c1-110)"
	fi
done
"$HERE/build.sh" "$ARCH" plain "$T/mut" "$HERE"
for s in rules faults threads; do run "$T/mut" $s "$CLIP" >/dev/null || { echo "the unmutated build fails $s" >&2; exit 1; }; done
[ -z "${survived:-}" ] || exit 1
echo "loopback mutants: all killed on $ARCH"
