#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Red proofs for the limits per client process (channel.sh, modes proc procq plain and the option cases): each mutant weakens one check in a scratch copy of the tree, and a named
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
	local out; out=$("$S/src/desktop-integration/darlinghost/tests/channel.sh" ${ARCHFLAG:-} --quick --only "proc procq plain" 2>&1)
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
mut proc-kind-closing-not-counted provider/dh_channel.c 's/\*nk += c->ops == k;/*nk += c->ops == k \&\& c->phase == CH_LIVE;/' 'kind maximum: (a channel that is closing|the channels of an ended)'
mut proc-memory-in-open provider/dh_channel.c 's/bytes > proc_mem_cap - pb ||/(bytes > proc_mem_cap - pb \&\& ch->phase != CH_OPENING) ||/' 'an open\(\) that reserves over the rest'
mut proc-opening-not-counted provider/dh_channel.c 's/c->phase == CH_FREE ||/c->phase == CH_FREE || c->phase == CH_OPENING ||/' 'reserves twice'
mut proc-default-quarter provider/dh_provider.c 's/proc_mem_cap = total \/ 4;/proc_mem_cap = total;/' 'default memory per process'
mut proc-relabel-ungated provider/dh_channel.c 's/if (mode & DH_MODE_TEST) { if (pid)/{ if (pid)/' 'plain: a connection relabelled'
mut proc-options-need-test provider/dh_provider.c 's/(have_mem || have_conn || have_proc || have_chans) \&\& !test/(have_mem || have_conn) \&\& !test/' 'without --test is refused|shipped provider refuses'
mut proc-chans-clamp provider/dh_provider.c 's/(!want_chans || want_chans > DH_CHAN_MAX_TOTAL)/0/' '(--test --test-proc-chans (257|0)) is refused'
mut proc-mem-clamp provider/dh_provider.c 's/want_proc > total/0/' 'proc-mem-cap 1099511627776|proc-mem-cap 524289'
mut proc-memory-own-kind-only provider/dh_channel.c 's/\*bytes += c->bytes;/*bytes += c->ops == k ? c->bytes : 0;/' 'memory per process: 3 more units'
mut proc-pid-not-stored provider/dh_provider.c 's/c->o.pid = pid; //' 'pid: the real pid is stored'
echo "== $bad not red"
[ "$bad" -eq 0 ]
