#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Red proofs for region.sh: each mutant weakens one check in a scratch copy of the tree, and a named case must then FAIL (or the mode must not
# finish). Usage: mutate_region.sh [NAME...]   (no name: all). Prints "red NAME" when the mutant was caught, "GREEN NAME" when it was not.
set -uo pipefail
D="$(cd "$(dirname "$0")/.." && pwd)"; REPO="$(cd "$D/../../.." && pwd)"
bad=0
# mut NAME FILE SED-EXPRESSION MODE CASE-REGEX (the case line that must fail; a mode that ends early counts as caught too)
mut() {
	local name=$1 file=$2 expr=$3 mode=$4 re=$5
	if [ $# -gt 5 ] || { [ -n "${ONLY:-}" ] && [[ " $ONLY " != *" $name "* ]]; }; then return; fi
	local S; S=$(mktemp -d "${TMPDIR:-/tmp}/mutreg.XXXXXX") || return
	mkdir -p "$S/src/desktop-integration" && cp -R "$D" "$S/src/desktop-integration/darlinghost" && ln -s "$REPO/src/startup" "$S/src/startup"
	local F="$S/src/desktop-integration/darlinghost/$file"
	sed -i '' -e "$expr" "$F"
	if cmp -s "$F" "$D/$file"; then echo "BROKEN $name: the expression changed nothing"; bad=$((bad + 1)); rm -rf "$S"; return; fi
	local out; out=$("$S/src/desktop-integration/darlinghost/tests/region.sh" ${ARCHFLAG:-} --only "$mode" 2>&1)
	if grep -qE "^FAIL .*($re)|^FAIL [a-z]+: ended early" <<<"$out"; then echo "red   $name"; else echo "GREEN $name"; bad=$((bad + 1)); fi
	rm -rf "$S"
}
ONLY="$*"
mut round-no-limit provider/dh_region.c 's/if (!bytes || bytes > DH_REGION_MAX) return 0;/if (!bytes) return 0;/' region 'round: (one byte over|2\^32|UINT64)'
mut destroy-keeps-entry provider/dh_region.c 's/if (r->entry) mach_port_deallocate(TASK, r->entry);//' region 'destroy: no entry left'
mut destroy-keeps-mapping provider/dh_region.c 's/if (r->addr) mach_vm_deallocate/if (0) mach_vm_deallocate/' region 'destroy: the mapping is gone'
mut readonly-is-writable provider/dh_region.c 's/off, VM_PROT_READ, ro/off, VM_PROT_READ | VM_PROT_WRITE, ro/' region 'readonly: cannot'
mut readonly-no-bounds provider/dh_region.c 's/ || n > r->size - off) return DH_E_INVAL;/) return DH_E_INVAL;/' region 'readonly: (past the end|off past)'
mut create-not-zero-sized provider/dh_region.c 's/uint32_t n = dh_region_round(bytes);/uint32_t n = bytes % DH_REGION_UNIT ? (uint32_t)bytes : dh_region_round(bytes);/' region 'create: the size is rounded'
mut cmap-ignores-size client/dh_client_region.c 's/&a, size, 0, VM_FLAGS_ANYWHERE/\&a, size - (16u << 10), 0, VM_FLAGS_ANYWHERE/' cregion 'a shorter entry'
mut cmap-max-prot-write client/dh_client_region.c 's/FALSE, p, p, VM_INHERIT_NONE/FALSE, p, VM_PROT_READ | VM_PROT_WRITE, VM_INHERIT_NONE/' cregion 'a read-only (mapping|entry)|a slice maps read-only'
mut cmap-always-writable client/dh_client_region.c 's/vm_prot_t p = VM_PROT_READ | (prot \& DH_MAP_WRITE ? VM_PROT_WRITE : 0);/vm_prot_t p = VM_PROT_READ | VM_PROT_WRITE;/' cregion 'a read-only|a slice'
mut cmap-no-arg-check client/dh_client_region.c 's/ || !size || size % (16u << 10) || !(prot \& DH_MAP_READ) || (prot \& ~(DH_MAP_READ | DH_MAP_WRITE))) return DH_E_INVAL;/) return DH_E_INVAL;/' cregion 'size 0|off the unit|prot 0|write without|unknown prot'
mut cunmap-noop client/dh_client_region.c 's/if (addr \&\& size) mach_vm_deallocate/if (0) mach_vm_deallocate/' cregion 'unmap: the mapping'
mut crelease-noop client/dh_client_region.c 's/if (MACH_PORT_VALID(entry)) mach_port_deallocate/if (0) mach_port_deallocate/' cregion 'release: the slice'
export REGION_BOUND=${REGION_BOUND:-90} # a mutant that blocks is caught by the limit: the mode then ends early
mut bell-junk-is-nothing include/dh_bell.h '/^\tmach_msg_destroy(&m.h);$/{n;s/return 1;/return 0;/;};s/if (kr == MACH_RCV_TOO_LARGE) return 1;/if (kr == MACH_RCV_TOO_LARGE) return 0;/' bell 'stop wake|junk'
mut bell-ring-blocks include/dh_bell.h 's/MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof h/MACH_SEND_MSG, sizeof h/' bell 'full queue'
mut bell-ring-keeps-ref include/dh_bell.h 's/{ mach_port_deallocate(mach_task_self(), h.msgh_remote_port); return DH_OK; }/return DH_OK;/' bell 'full queue: (no reference|references back)'
mut bell-signal-ends-wait include/dh_bell.h 's/if (timeout_us != DH_WAIT_FOREVER \&\& dh_bell_now_ns() >= end) return DH_E_TIMEOUT;/if (timeout_us != DH_WAIT_FOREVER) return DH_E_TIMEOUT;/' bell 'signals|wait: and waited'
mut bell-no-drain include/dh_bell.h 's/for (int i = 0; i < DH_BELL_DRAIN; i++) {/for (int i = 0; i < 0; i++) {/' bell 'full queue: one wait empties'
mut bell-dead-is-ok include/dh_bell.h 's/kr == MACH_SEND_INVALID_DEST ? DH_E_PROVIDER_GONE/kr == MACH_SEND_INVALID_DEST ? DH_OK/' bell 'ring: a dead port'
mut pbell-limit-5 provider/dh_pbell.h 's/mach_port_limits_t l = { 1 };/mach_port_limits_t l = { 5 };/' bell 'pbell: queue limit 1'
mut pbell-close-leaks provider/dh_pbell.h 's/if (b->rx) { mach_port_mod_refs(mach_task_self(), b->rx, MACH_PORT_RIGHT_SEND, -1); mach_port_mod_refs/if (b->rx) { mach_port_mod_refs/' bell 'references back'
mut target-no-kobject provider/dh_pbell.h 's/return kt == 0 || kt == (natural_t)-1;/return 1;/' bell 'target: a'
mut target-own-receive provider/dh_pbell.h 's/ | MACH_PORT_TYPE_RECEIVE)/)/' bell 'target: one of our own'
mut target-releases provider/dh_pbell.h 's/^\tif (!MACH_PORT_VALID(p) || mach_port_type/\tmach_port_deallocate(mach_task_self(), p);\n\tif (!MACH_PORT_VALID(p) || mach_port_type/' bell 'target: asking changed no reference'
echo "== $bad not red"
[ "$bad" -eq 0 ]
