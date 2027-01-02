#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Red proofs for region.sh: each mutant weakens one check in a scratch copy of the tree, and a named case must then FAIL (or the mode must not
# finish, if the mutant says so: a crash or a time limit is no proof by itself). Usage: mutate_region.sh [NAME...]   (no name: all). Prints
# "red NAME" when the mutant was caught, "GREEN NAME" when it was not, "EARLY NAME" when the mode only ended early. An unknown name is an error.
set -uo pipefail
D="$(cd "$(dirname "$0")/.." && pwd)"; REPO="$(cd "$D/../../.." && pwd)"
bad=0; ran=0; SEEN=" "
# mut NAME FILE SED-EXPRESSION MODE CASE-REGEX (the case line that must fail; "ended early" in it allows a mode that does not finish)
mut() {
	local name=$1 file=$2 expr=$3 mode=$4 re=$5
	[ $# -eq 5 ] || { echo "BROKEN $name: $# arguments"; bad=$((bad + 1)); return; }
	SEEN+="$name "; if [ -n "${ONLY:-}" ] && [[ " $ONLY " != *" $name "* ]]; then return; fi
	ran=$((ran + 1))
	local S; S=$(mktemp -d "${TMPDIR:-/tmp}/mutreg.XXXXXX") || { echo "BROKEN $name: no scratch folder"; bad=$((bad + 1)); return; }
	mkdir -p "$S/src/desktop-integration" && cp -R "$D" "$S/src/desktop-integration/darlinghost" && ln -s "$REPO/src/startup" "$S/src/startup"
	local F="$S/src/desktop-integration/darlinghost/$file"
	sed -i '' -e "$expr" "$F"
	if cmp -s "$F" "$D/$file"; then echo "BROKEN $name: the expression changed nothing"; bad=$((bad + 1)); rm -rf "$S"; return; fi
	local out; out=$("$S/src/desktop-integration/darlinghost/tests/region.sh" ${ARCHFLAG:-} --only "$mode" 2>&1)
	if grep -q "^FAIL build" <<<"$out"; then echo "BROKEN $name: the mutant does not build"; bad=$((bad + 1))
	elif grep -E "^FAIL " <<<"$out" | grep -qE "$re"; then echo "red   $name"
	elif grep -qE "^FAIL [a-z]+: ended early" <<<"$out"; then echo "EARLY $name: $(grep -E "^FAIL" <<<"$out" | head -3 | tr '\n' '|')"; bad=$((bad + 1)); else echo "GREEN $name"; bad=$((bad + 1)); fi
	rm -rf "$S"
}
ONLY="$*"
# the unchanged tree first: a broken or overloaded machine must not make every defect look caught
if [ -z "$ONLY" ]; then
	out=$("$D/tests/region.sh" ${ARCHFLAG:-} 2>&1); if grep -q '^FAIL' <<<"$out" || ! grep -q ' 0 failed' <<<"$out"; then echo "the unchanged tree is not green:"; grep '^FAIL\|cases' <<<"$out"; exit 1; fi
fi
mut round-no-limit provider/dh_region.c 's/if (!bytes || bytes > DH_REGION_MAX) return 0;/if (!bytes) return 0;/' region 'round: (one byte over|2\^32|UINT64)'
mut destroy-keeps-entry provider/dh_region.c 's/if (r->entry) mach_port_deallocate(TASK, r->entry);//' region 'destroy: no entry left'
mut destroy-keeps-mapping provider/dh_region.c 's/if (r->addr) mach_vm_deallocate/if (0) mach_vm_deallocate/' region 'destroy: the mapping is gone'
mut region-inherited provider/dh_region.c 's/VM_PROT_READ | VM_PROT_WRITE, VM_INHERIT_NONE)/VM_PROT_READ | VM_PROT_WRITE, VM_INHERIT_SHARE)/' region 'fork: '
mut readonly-is-writable provider/dh_region.c 's/off, VM_PROT_READ, ro/off, VM_PROT_READ | VM_PROT_WRITE, ro/' region 'readonly: cannot'
mut readonly-no-bounds provider/dh_region.c 's/ || n > r->size - off) return DH_E_INVAL;/) return DH_E_INVAL;/' region 'readonly: (past the end|off past)'
mut create-not-zero-sized provider/dh_region.c 's/uint32_t n = dh_region_round(bytes);/uint32_t n = bytes % DH_REGION_UNIT ? (uint32_t)bytes : dh_region_round(bytes);/' region 'create: the size is rounded'
# the mapping is one 16 KiB unit short: the first case writes the region to its end and the program ends with SIGSEGV
mut cmap-ignores-size client/dh_client_region.c 's/&a, size, 0, VM_FLAGS_ANYWHERE/\&a, size - (16u << 10), 0, VM_FLAGS_ANYWHERE/' cregion 'a shorter entry|ended early'
mut cmap-allows-oversized client/dh_client_region.c 's/if (!mach_make_memory_entry_64(mach_task_self(), &extra, size, p, &sub, entry))/if ((void)extra, 0)/' cregion 'a larger entry than promised'
mut cmap-allows-vm-share client/dh_client_region.c 's/if (mach_make_memory_entry_64(mach_task_self(), &got, 0, p, &sub, entry)) return DH_E_PROVIDER;/if (0) return DH_E_PROVIDER;/' cregion 'vm_share: oversized'
mut cmap-max-prot-write client/dh_client_region.c 's/FALSE, p, p, VM_INHERIT_NONE/FALSE, p, VM_PROT_READ | VM_PROT_WRITE, VM_INHERIT_NONE/' cregion 'a read-only (mapping|entry)|a slice maps read-only'
mut cmap-always-writable client/dh_client_region.c 's/vm_prot_t p = VM_PROT_READ | (prot \& DH_MAP_WRITE ? VM_PROT_WRITE : 0);/vm_prot_t p = VM_PROT_READ | VM_PROT_WRITE;/' cregion 'a read-only|a slice'
mut cmap-no-arg-check client/dh_client_region.c 's/ || !size || size % (16u << 10) || !(prot \& DH_MAP_READ) || (prot \& ~(DH_MAP_READ | DH_MAP_WRITE))) return DH_E_INVAL;/) return DH_E_INVAL;/' cregion 'size 0|off the unit|prot 0|write without|unknown prot'
mut cunmap-noop client/dh_client_region.c 's/if (addr \&\& size) mach_vm_deallocate/if (0) mach_vm_deallocate/' cregion 'unmap: the mapping'
mut crelease-noop client/dh_client_region.c 's/if (MACH_PORT_VALID(entry)) mach_port_deallocate/if (0) mach_port_deallocate/' cregion 'release: the slice'
export REGION_BOUND=${REGION_BOUND:-90} # a mutant that blocks is caught by the limit: the mode then ends early
mut bell-junk-is-nothing include/dh_bell.h '/^\tmach_msg_destroy(&m.h);$/{n;s/return 1;/return 0;/;};s/if (kr == MACH_RCV_TOO_LARGE) return 1;/if (kr == MACH_RCV_TOO_LARGE) return 0;/' bell 'stop wake|junk'
mut bell-ring-blocks include/dh_bell.h 's/MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof h/MACH_SEND_MSG, sizeof h/' bell 'full queue|^FAIL bell: ended early' # the ring blocks the main thread for ever: the time limit is the proof here
mut bell-ring-keeps-ref include/dh_bell.h 's/{ mach_port_deallocate(mach_task_self(), h.msgh_remote_port); return DH_OK; }/return DH_OK;/' bell 'full queue: (no reference|references back)'
mut bell-signal-ends-wait include/dh_bell.h 's/if (timeout_us != DH_WAIT_FOREVER \&\& dh_bell_now_ns() >= end) return DH_E_TIMEOUT;/if (timeout_us != DH_WAIT_FOREVER) return DH_E_TIMEOUT;/' bell 'signals|wait: and waited'
mut bell-no-drain include/dh_bell.h 's/for (int i = 0; i < DH_BELL_DRAIN; i++) {/for (int i = 0; i < 0; i++) {/' bell 'full queue: one wait empties'
mut bell-dead-is-ok include/dh_bell.h 's/kr == MACH_SEND_INVALID_DEST ? DH_E_PROVIDER_GONE/kr == MACH_SEND_INVALID_DEST ? DH_OK/' bell 'ring: a dead port'
mut pbell-limit-5 provider/dh_pbell.h 's/mach_port_limits_t l = { 1 };/mach_port_limits_t l = { 5 };/' bell 'pbell: queue limit 1'
mut pbell-close-leaks provider/dh_pbell.h 's/if (b->rx) { mach_port_mod_refs(mach_task_self(), b->rx, MACH_PORT_RIGHT_SEND, -1); mach_port_mod_refs/if (b->rx) { mach_port_mod_refs/' bell 'references back'
mut target-no-kobject provider/dh_pbell.h 's/return kt == 0 || kt == (natural_t)-1;/return 1;/' bell 'target: a'
mut target-own-receive provider/dh_pbell.h 's/ | MACH_PORT_TYPE_RECEIVE)/)/' bell 'target: one of our own'
mut target-releases provider/dh_pbell.h 's/^\tif (!MACH_PORT_VALID(p) || mach_port_type/\tmach_port_deallocate(mach_task_self(), p);\n\tif (!MACH_PORT_VALID(p) || mach_port_type/' bell 'target: asking changed no reference'
mut chan-wait-no-ping client/dh_client_chan.c 's/if ((r = dh_conn_check(c->conn, 1))) return r;//' kill 'the wait|within a few'
mut chan-wait-ignores-close client/dh_client_chan.c 's/if (dh_cchan_closing(c)) { dh_bell_ring(c->rx\[which\]); return DH_E_HANDLE; }//' cross 'close: the waiter'
mut chan-leave-keeps client/dh_client_chan.c '/^void dh_cchan_leave/,/^}/s/if (last) destroy(c);/(void)last;/' cross 'close: the last call out|close: the provider is back'
mut chan-remove-keeps client/dh_client_chan.c '/^void dh_cchan_remove/,/^}/s/if (last) destroy(c);/(void)last;/' cross '40 rounds|close: the client.s mapping|close: the provider gives'
mut chan-map-no-refcount client/dh_client_chan.c 's/else if (g->maps) g->maps++;/else if (g->maps) r = DH_E_LIMIT;/' cross 'map: a second map'
mut chan-unmap-probes client/dh_client_chan.c '/^int32_t dh_unmap/,/^}/s/dh_conn_check(conn, 0)/dh_conn_check(conn, 1)/' kill 'unmap still works'
# nothing is mapped and the address is given out all the same: the first use of it is a SIGSEGV
mut chan-add-no-probe client/dh_client_chan.c 's/if ((r = dh_cregion_map(c->reg\[i\].entry, c->reg\[i\].size, c->reg\[i\].prot, \&a))) break;/if (0) break;/' table 'add: an entry shorter|add: a read-only entry|ended early'
mut chan-sync-no-bounds client/dh_client_chan.c 's/ || offset > g->size || bytes > g->size - offset) r = DH_E_INVAL;/) r = DH_E_INVAL;/' cross 'sync: (past|an offset)'
mut chan-internal-visible client/dh_client_chan.c '/^int32_t dh_map/,/^}/s/if (!g || g->internal)/if (!g)/' table 'internal: dh_map'
mut chan-free-kind-twice client/dh_client_chan.c 's/if (c->free_kind) c->free_kind(c->kind);/if (c->free_kind) { c->free_kind(c->kind); c->free_kind(c->kind); }/' table 'free_kind|leave: the last|add: a failed'
mut chan-failed-add-no-free-kind client/dh_client_chan.c 's/^\tif (r) destroy(c);/\tif (r) { c->free_kind = 0; destroy(c); }/' table 'add: a failed add runs'
mut chan-bell-free-keeps-rx client/dh_client_chan.c 's/if (\*rx != MACH_PORT_NULL) mach_port_mod_refs(self(), \*rx, MACH_PORT_RIGHT_RECEIVE, -1);//' table 'bell_free'
mut chan-disconnect-keeps client/dh_client.c 's/^\tdh_cchan_drop_conn(conn);//' kill 'disconnect'
mut chan-destroy-keeps-bell client/dh_client_chan.c 's/mach_port_mod_refs(self(), c->rx\[i\], MACH_PORT_RIGHT_RECEIVE, -1); } \/\/ our own/} \/\/ our own/' cross 'references|40 rounds'
mut kind-echo-no-ring tests/region_kind.c 's/if (put) { moved = 1; dh_bell_ring(s->cb\[0\]); }/if (put) moved = 1;/' cross 'rings:'
mut chan-add-big-takes-over client/dh_client_chan.c '/^int32_t dh_cchan_add/,/^}/s/^\tif (n > DH_CCHAN_MAX_REGIONS || (n \&\& !reg)) return DH_E_INVAL;.*$//' table 'add: (33 regions|reg NULL)'
mut chan-destroy-leaks-one-send client/dh_client_chan.c '/^static void destroy/,/^}/s/drop_send(c->tx\[i\]);/drop_send(i ? c->tx[i] : MACH_PORT_NULL);/' cross 'references|40 rounds'
mut wait-gone-reads-handle client/dh_client.c '/^static int32_t lost/s/: DH_E_PROVIDER_GONE;/: DH_E_HANDLE;/' policy 'the provider dies'
mut wait-own-close-reads-gone client/dh_client_chan.c 's/{ dh_bell_ring(c->rx\[which\]); return DH_E_HANDLE; }/{ dh_bell_ring(c->rx[which]); return DH_E_PROVIDER_GONE; }/' policy 'dh_disconnect: both end'
mut wait-policy-reads-gone client/dh_client.c 's/return s->notice ? DH_E_DISCONNECTED : DH_E_PROVIDER_GONE;/return DH_E_PROVIDER_GONE;/' policy 'closes the connection by policy'
mut add-no-recheck client/dh_client_chan.c 's/if (!r && (r = dh_conn_check(conn, 0))) { dh_cchan_remove(conn, ch); return r; }//' table 'add: (the connection ended|and no record)'
mut table-drop-conn-first-only client/dh_client_chan.c '/^void dh_cchan_drop_conn/,/^}/s/^\tfor (;;) {$/\tfor (int once = 0; !once; once = 1) {/' table 'dh_disconnect closes every record'
mut table-enter-ignores-conn client/dh_client_chan.c '/^dh_cchan \*dh_cchan_enter/,/^}/s/c->conn == conn && c->ch == ch/c->ch == ch/' table 'each is found by its own connection|two records'
mut table-duplicate-ignores-conn client/dh_client_chan.c 's/if (o->conn == conn && o->ch == ch) r = DH_E_INVAL;/if (o->ch == ch) r = DH_E_INVAL;/' table 'same channel number on two connections'
mut ring-no-conn-check client/dh_client_chan.c 's/if (r == DH_E_PROVIDER_GONE) { int32_t g = dh_conn_check(c->conn, 1); return g ? g : DH_E_HANDLE; }/if (r == DH_E_PROVIDER_GONE) return r;/' policy 'ring'
mut ring-closing-unchecked client/dh_client_chan.c '/^int32_t dh_cchan_ring/,/^}/s/if (dh_cchan_closing(c)) return DH_E_HANDLE;//' policy 'ring: after this process closed'
mut wait-no-pass-on client/dh_client_chan.c 's/if (dh_cchan_closing(c)) { dh_bell_ring(c->rx\[which\]); return DH_E_HANDLE; }/if (dh_cchan_closing(c)) return DH_E_HANDLE;/' policy 'two waiters on one bell'
# this check is also the only one that ends a wait for ever on a dead provider: the mode runs into its time limit
mut wait-no-probe-at-zero client/dh_client_chan.c 's/if ((r = dh_conn_check(c->conn, 1))) return r;//' policy 'timeout 0|ended early'
mut disconnect-no-notice-poll client/dh_client.c '/^int32_t dh_disconnect/,/^}/s/^\tpoll_notice(s);.*$//' policy 'dh_disconnect as the first call'
mut bell-free-dead-tx client/dh_client_chan.c 's/^\tdrop_send(\*tx); \/\/ before the receive right.*$/\tif (*tx != MACH_PORT_NULL) mach_port_mod_refs(self(), *tx, MACH_PORT_RIGHT_SEND, -1);/' table 'dead name'
# the ring of a killed provider: a dead bell must end in HANDLE (then PROVIDER_GONE on the next request with a reply) or PROVIDER_GONE, and never in a result that lets the caller ring on
# the ringer never learns that the bell is dead and rings on in each of the 200 kills: the mode runs into its time limit
mut ring-dead-bell-says-ok client/dh_client_chan.c 's/return g ? g : DH_E_HANDLE;/(void)g; return DH_OK;/' killring "200 kills|ended early"
# a guest port (the client's bell) the provider never releases: it is a dead name once the client is gone, and arm64 counts dead names exactly
mut provider-guest-port-kept tests/region_kind.c 's/^\tmach_port_deallocate(self(), s->cb\[0\]); mach_port_deallocate(self(), s->cb\[1\]);/\tmach_port_deallocate(self(), s->cb[1]);/' cross "provider's references are back"
# the closing flag as a plain store, which only TSan can see; its report also proves that region.sh finds a report in the log the test writes to
ARCHFLAG="${ARCHFLAG:-} --tsan" mut closing-flag-plain client/dh_client_chan.c 's/__atomic_store_n(&c->closing, 1, __ATOMIC_RELEASE);/c->closing = 1;/' table "sanitizer reports"
# kinds and fork (macos/dh-client-fork). A mutant that hangs the child is caught by the limit of the mode
mut kind-ignored client/dh_client_chan.c 's/if (ckind \&\& c->ckind != ckind) c = NULL; else c->uses++;/c->uses++;/' fork 'kind: the window and vdec'
mut fork-check-off client/dh_client.c 's/if (__atomic_load_n(&fk_done, __ATOMIC_ACQUIRE) == me) return;/return;/' fork 'in the child every call'
mut fork-check-off-port client/dh_client.c 's/if (__atomic_load_n(&fk_done, __ATOMIC_ACQUIRE) == me) return;/return;/' fork 'own ports'
mut fork-slots-kept client/dh_client.c 's/tab\[i\] = (struct slot){ .gen = g };/(void)g;/' fork 'in the child every call'
mut fork-gen-reset client/dh_client.c 's/tab\[i\] = (struct slot){ .gen = g };/tab[i] = (struct slot){ .gen = 0 }; (void)g;/' fork 'connects anew, with another handle'
mut fork-lock-kept client/dh_client.c 's/^\t\t\tmu = fresh;/\t\t\t(void)fresh;/' fork 'connection lock'
mut fork-chan-lock-kept client/dh_client_chan.c '/^void dh_cchan_reset_child/,/^}/s/mu = fresh; head = NULL;/head = NULL; (void)fresh;/' fork 'channel table lock'
mut fork-chan-records-kept client/dh_client_chan.c '/^void dh_cchan_reset_child/,/^}/s/mu = fresh; head = NULL;/mu = fresh;/' fork 'in the child every call'
mut fork-reset-twice client/dh_client.c 's/__atomic_compare_exchange_n(&fk_owner, &o, me, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)/(fk_owner = me, 1)/' fork 'four threads of a child'
mut hook-ninth-dropped client/dh_client.c 's/return DH_E_LIMIT; \/\/ full: the kind sees it/return DH_OK;/' forkhook 'a ninth different one'
mut hook-twice-twice client/dh_client.c '/^int32_t dh_fork_hook/,/^}/{/if (o == fn) return DH_OK;/d;}' forkhook 'each hook ran exactly once'
mut hook-at-first-call client/dh_client.c 's/if (o) { \/\/ a process that used the client before/if (1) { \/\/ a process that used the client before/' forkhook 'runs no hook'
mut hooks-not-run client/dh_client.c 's/if (f) f(); if (getpid() != me)/(void)f; if (getpid() != me)/' forkhook 'each hook ran exactly once|held at the fork'
mut hook-client-call-stuck client/dh_client.c 's/if (__atomic_load_n(&fk_in, __ATOMIC_ACQUIRE) == me \&\& pthread_equal(fk_thr, pthread_self())) return;//' forkhook 'not stuck'
mut hook-slot-not-atomic client/dh_client.c 's/__atomic_compare_exchange_n(&fk_hooks\[i\], &o, fn, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)/(fk_hooks[i] = fn, 1)/' forkreg 'hooks race'
mut hook-forks-unguarded client/dh_client.c 's/if (getpid() != me) { dh_fork_check(); return; }//' forkfork 'child of the hook'

# a report in the log of the first of killring's 200 providers is found after the other 199 have used the same log
ARCHFLAG="${ARCHFLAG:-} --tsan" mut killring-first-report tests/region_test.c 's/^\tstruct wt t = WT(ch, 0, 0); pthread_create(&t.th, 0, ringer, &t);$/&if (!i) dprintf(2, "WARNING: ThreadSanitizer: planted\\n");/' killring "sanitizer reports"
for o in $ONLY; do [[ "$SEEN" == *" $o "* ]] || { echo "BROKEN $o: no mutant of this name"; bad=$((bad + 1)); }; done
[ "$ran" -gt 0 ] || { echo "BROKEN: no mutant ran"; bad=$((bad + 1)); }
echo "== $ran mutants, $bad not red"
[ "$bad" -eq 0 ]
