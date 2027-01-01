#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Red proofs for the stall cases of channel_test.c (modes stall, stalldead and stallclose, a provider stopped with SIGSTOP by its pid): each mutant plants one defect in a scratch copy
# of the tree, builds the host library, the test provider and channel_test there, and the three modes must then not be green. Usage: mutate_stall.sh [NAME...]
# "red NAME" when caught, "GREEN NAME" when not, "BROKEN NAME" when the mutant does not build or changes nothing. Exits 1 unless every mutant ran and is red.
set -uo pipefail
D="$(cd "$(dirname "$0")/.." && pwd)"; REPO="$(cd "$D/../../.." && pwd)"; . "$REPO/src/startup/mldr/macos/host/host_arch.sh"; ARCH=$HOST_ARCH
ONLY="$*"; bad=0; ran=0
run_tree() { # TREE: builds and runs both modes; prints the lines that are not ok
	local T=$1 X="$1/src/desktop-integration/darlinghost" M="$1/src/startup/mldr/macos/machsrv" O="$1/out"; mkdir -p "$O"
	local CF=(-arch "$ARCH" -g -Wall -Wextra -Wno-unused-parameter -Werror -I"$X/include" -I"$X/provider" -I"$X/tests" -I"$M" -O1)
	"$X/tools/build_client.sh" host "$ARCH" "$O/hl" -DDH_TEST_COUNTERS > "$O/b1" 2>&1 || { echo "BUILD hostlib"; return; }
	clang "${CF[@]}" -DDH_TEST_KIND -Dmach_msg=dh_test_mach_msg -c "$X/provider/dh_provider.c" -o "$O/p.o" > "$O/b2" 2>&1 &&
		clang "${CF[@]}" "$O/p.o" "$X/provider/dh_bootstrap_raw.c" "$X/tests/test_kind.c" "$X/tests/region_kind.c" "$X/provider/dh_region.c" -o "$O/prov" >> "$O/b2" 2>&1 || { echo "BUILD provider"; return; }
	clang "${CF[@]}" "$X/tests/channel_test.c" "$O/hl/libdarlinghost_host.a" "$M"/{machsrv,xpc_lookup,xpc_dict,proxy}.c -o "$O/ct" > "$O/b3" 2>&1 || { echo "BUILD test"; return; }
	local m; for m in stall stalldead stallclose; do
		perl -e 'alarm 120; exec @ARGV' "$O/ct" "$O/prov" "$O/$m.log" $m 10 > "$O/out-$m" 2>&1
		grep -q '^CASES' "$O/out-$m" || echo "FAIL $m: ended early"; grep '^FAIL' "$O/out-$m"
	done
}
mut() { # NAME FILE SED-EXPRESSION
	local name=$1 file=$2 expr=$3
	if [ -n "$ONLY" ] && [[ " $ONLY " != *" $name "* ]]; then return; fi
	local S; S=$(mktemp -d "${TMPDIR:-/tmp}/mutstall.XXXXXX") || { echo "BROKEN $name: no scratch folder"; bad=$((bad + 1)); return; }
	mkdir -p "$S/src/desktop-integration" && cp -R "$D" "$S/src/desktop-integration/darlinghost" && ln -s "$REPO/src/startup" "$S/src/startup"
	local F="$S/src/desktop-integration/darlinghost/$file"
	if [ -n "$expr" ]; then sed -i '' -e "$expr" "$F"; if cmp -s "$F" "$D/$file"; then echo "BROKEN $name: the expression changed nothing"; bad=$((bad + 1)); rm -rf "$S"; return; fi; fi
	local out; out=$(run_tree "$S"); ran=$((ran + 1))
	if grep -q '^BUILD' <<<"$out"; then echo "BROKEN $name: $(grep '^BUILD' <<<"$out" | head -1)"; bad=$((bad + 1))
	elif [ -z "$expr" ]; then if [ -z "$out" ]; then echo "clean the unchanged tree is green"; else echo "BROKEN the unchanged tree is not green: $out"; bad=$((bad + 1)); fi
	elif [ -n "$out" ]; then echo "red   $name"; else echo "GREEN $name"; bad=$((bad + 1)); fi
	rm -rf "$S"
}
mut unchanged-tree provider/dh_log.h ''
mut never-marks client/dh_client.c 's/if (s \&\& !s->stalled) {$/if (0 \&\& s \&\& !s->stalled) {/'
mut always-marks client/dh_client.c 's/if (s \&\& answered) { pthread_mutex_unlock/if (0) { pthread_mutex_unlock/'
mut recovery-not-counted client/dh_client.c 's/__atomic_fetch_add(&g_recov\[i\], 1, __ATOMIC_ACQ_REL);/__atomic_fetch_add(\&g_recov[i], 0, __ATOMIC_ACQ_REL);/'
mut no-fast-fail client/dh_client.c 's/s->stalled ? DH_E_TIMEOUT : DH_OK;/DH_OK;/'
mut fork-keeps-the-mark client/dh_client.c 's/tab\[i\] = (struct slot){ .gen = g };/tab[i] = (struct slot){ .gen = g, .state = tab[i].state, .port = tab[i].port, .pidversion = tab[i].pidversion, .stalled = tab[i].stalled };/'
mut core-does-not-answer-the-ping provider/dh_provider.c 's/if (h->msgh_id == DH_MSG_CONN_PING \&\& MACH_MSGH_BITS_REMOTE(h->msgh_bits) == MACH_MSG_TYPE_PORT_SEND_ONCE)/if (0)/'
mut disconnect-keeps-the-probe client/dh_client.c 's/^	drop_recv(probe);$/	(void)probe;/'
mut handle-given-out-again provider/dh_channel.c 's/\.handle = next_handle++/.handle = DH_FIRST_HANDLE + ((next_handle++ - DH_FIRST_HANDLE) % 4)/'
mut close-not-sent-while-marked client/dh_client.c 's/^	kern_return_t kr = send_bytes(s, q, size);$/	kern_return_t kr = s->stalled ? 0 : send_bytes(s, q, size);/'
mut close-never-kept client/dh_client.c 's/^	if (s->nkept == KEPT_MAX) return DH_E_LIMIT;$/	return DH_OK;/'
mut kept-close-not-sent client/dh_client.c 's/if (s->nkept \&\& !s->stalled \&\& !s->dead) kept_flush(s);/if (0) kept_flush(s);/'
[ -z "$ONLY" ] && echo "mutants run: $ran"
mut close-send-timeout-lost client/dh_client.c 's/if (r != DH_E_TIMEOUT || sent) return/if (r != DH_E_TIMEOUT || 1) return/'
mut close-size-from-reply client/dh_client.c 's/uint32_t qs = q->msgh_size;/uint32_t qs = size;/'
mut ping-send-no-wait client/dh_client.c 's/MACH_PORT_NULL, PING_MS, MACH_PORT_NULL); \/\/ a full queue/MACH_PORT_NULL, 0, MACH_PORT_NULL); \/\/ a full queue/'
mut request-overtakes-kept-close client/dh_client.c 's/now_ns() < until) { pthread_mutex_unlock/now_ns() < until \&\& 0) { pthread_mutex_unlock/'
mut policy-end-marked-gives-gone client/dh_client.c 's/s->dead ? lost(s) : s->stalled ? DH_E_TIMEOUT/s->dead ? DH_E_PROVIDER_GONE : s->stalled ? DH_E_TIMEOUT/'
mut open-no-last-look client/dh_client.c 's/if (!a \&\& keep != MACH_PORT_NULL \&\& !mach_msg/if (0 \&\& !a \&\& keep != MACH_PORT_NULL \&\& !mach_msg/'
exit $((bad != 0))
