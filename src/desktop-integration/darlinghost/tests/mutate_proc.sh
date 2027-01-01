#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Red proofs for the limits per client process (channel.sh, mode proc): each mutant weakens one check in a scratch copy of the tree, and a named
# case must then FAIL. Usage: mutate_proc.sh [NAME...]   (no name: all). Prints "red NAME" when caught, "GREEN NAME" when not.
set -uo pipefail
D="$(cd "$(dirname "$0")/.." && pwd)"; REPO="$(cd "$D/../../.." && pwd)"
bad=0; ONLY="$*"
# mut NAME FILE SED-EXPRESSION CASE-REGEX
mut() {
	local name=$1 file=$2 expr=$3 re=$4
	if [ -n "$ONLY" ] && [[ " $ONLY " != *" $name "* ]]; then return; fi
	local S; S=$(mktemp -d "${TMPDIR:-/tmp}/mutproc.XXXXXX") || return
	mkdir -p "$S/src/desktop-integration" && cp -R "$D" "$S/src/desktop-integration/darlinghost" && ln -s "$REPO/src/startup" "$S/src/startup"
	local F="$S/src/desktop-integration/darlinghost/$file"
	sed -i '' -e "$expr" "$F"
	if cmp -s "$F" "$D/$file"; then echo "BROKEN $name: the expression changed nothing"; bad=$((bad + 1)); rm -rf "$S"; return; fi
	local out; out=$("$S/src/desktop-integration/darlinghost/tests/channel.sh" ${ARCHFLAG:-} --quick --only proc 2>&1)
	if grep -q "^FAIL build" <<<"$out"; then echo "BROKEN $name: the mutant does not build"; bad=$((bad + 1))
	elif grep -qE "^FAIL .*($re)" <<<"$out"; then echo "red   $name ($(grep -c '^FAIL' <<<"$out") cases)"; else echo "GREEN $name"; bad=$((bad + 1)); fi
	rm -rf "$S"
}
mut proc-chan-limit provider/dh_channel.c 's/pn >= proc_chan_cap ||/(pn >= proc_chan_cap \&\& 0) ||/' 'per process: a third connection'
mut proc-kind-maximum provider/dh_channel.c 's/(k->max_per_process && pk >= k->max_per_process)/0/' 'kind maximum'
mut proc-memory-limit provider/dh_channel.c 's/bytes > proc_mem_cap - pb ||/(bytes > proc_mem_cap - pb \&\& 0) ||/' 'memory per process: one byte more'
mut proc-closing-not-counted provider/dh_channel.c 's/c->phase == CH_FREE ||/c->phase != CH_LIVE ||/' 'a channel that is closing still counts'
mut proc-ended-not-counted provider/dh_provider.c 's/^\tdh_chan_close_all(&c->o);$/\tdh_chan_close_all(\&c->o); c->o.pid = -1;/' 'ended connection: its closing channels still count'
mut proc-key-pidversion-only provider/dh_channel.c 's/c->o->pid != o->pid ||//' 'its pid differs'
mut proc-key-pid-only provider/dh_channel.c 's/ || c->o->pidversion != o->pidversion) continue/) continue/' 'another process: still gets channels|real process'
echo "== $bad not red"
[ "$bad" -eq 0 ]
