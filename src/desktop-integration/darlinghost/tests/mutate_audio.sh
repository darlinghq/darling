#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Red proofs for the offscreen clock, its capture limit, the refusal of the fast mode and the close while the provider hangs (audio_channel.sh modes offscreen, clocked and seqlock):
# each mutant plants one defect in a scratch copy of the tree and the three modes must then not be green. Usage: mutate_audio.sh [NAME...]
# "red NAME" when caught, "GREEN NAME" when not, "BROKEN NAME" when the mutant does not build or changes nothing. Exits 1 unless every mutant ran and is red.
set -uo pipefail
D="$(cd "$(dirname "$0")/.." && pwd)"; REPO="$(cd "$D/../../.." && pwd)"
ONLY="$*"; bad=0; ran=0
run_tree() { # TREE: the three modes of audio_channel.sh; prints the lines that are not ok
	local T=$1 X="$1/src/desktop-integration/darlinghost" out
	out=$(perl -e 'alarm 900; exec @ARGV' bash "$X/tests/audio_channel.sh" --host arm64 --only "offscreen clocked seqlock" 2>&1)
	grep -q '^== .* cases' <<<"$out" || echo "FAIL: ended early"; grep -E '^(FAIL|BUILD)' <<<"$out"
}
mut() { # NAME FILE SED-EXPRESSION
	local name=$1 file=$2 expr=$3
	if [ -n "$ONLY" ] && [[ " $ONLY " != *" $name "* ]]; then return; fi
	local S; S=$(mktemp -d "${TMPDIR:-/tmp}/mutaudio.XXXXXX") || { echo "BROKEN $name: no scratch folder"; bad=$((bad + 1)); return; }
	mkdir -p "$S/src/desktop-integration" && cp -R "$D" "$S/src/desktop-integration/darlinghost" && ln -s "$REPO/src/startup" "$S/src/startup"
	local F="$S/src/desktop-integration/darlinghost/$file"
	if [ -n "$expr" ]; then sed -i '' -e "$expr" "$F"; if cmp -s "$F" "$D/$file"; then echo "BROKEN $name: the expression changed nothing"; bad=$((bad + 1)); rm -rf "$S"; return; fi; fi
	local out; out=$(run_tree "$S"); ran=$((ran + 1))
	if [ -z "$expr" ]; then if [ -z "$out" ]; then echo "clean the unchanged tree is green"; else echo "BROKEN the unchanged tree is not green: $out"; bad=$((bad + 1)); fi
	elif [ -n "$out" ]; then echo "red   $name"; else echo "GREEN $name"; bad=$((bad + 1)); fi
	rm -rf "$S"
}
A=provider/audio/dh_audio_channel.c
mut unchanged-tree $A ''
mut clock-twice-as-fast $A 's/1000000000ull \/ (s->d.rate_hz/500000000ull \/ (s->d.rate_hz/'
mut tick-does-not-pull $A 's/dh_aeng_pull(e, s->tbuf, s->tick_frames, &took);/took = 0;/'
mut no-catchup-cap $A 's/PACE_CATCHUP = 2,/PACE_CATCHUP = 100000,/'
mut capture-unlimited $A 's/s->cap_max > s->cap_frames ? s->cap_max - s->cap_frames : 0/(uint64_t)-1/; s/s->cap_frames >= s->cap_max ||/0 ||/; s/s->cap_bytes + fb > s->cap_bytes_max/0/'
mut fast-by-default $A 's/s->clocked = off \&\& !(x \& DHA_X_FAST);/s->clocked = 0; if (off) { s->scratch = (float *)(base2 + DHA_SCRATCH_OFF); s->scratch_frames = DHA_SCRATCH_BYTES \/ (d.channels * 4); }/'
mut fast-without-test $A 's/ || ((x \& DHA_X_FAST) \&\& !(q->provider_mode \& DH_MODE_TEST))//'
mut close-through-dh_call client/dh_client_audio.c 's/return dh_call_close(conn, &q.h, sizeof(dha_destroy_rep), 0, &m, CLOSE_MS);/return dh_call(conn, \&q.h, sizeof(dha_destroy_rep), 0, \&m);/'
[ -z "$ONLY" ] && echo "mutants run: $ran"
exit $((bad != 0))
