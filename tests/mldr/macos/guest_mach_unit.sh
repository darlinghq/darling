#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Host-only test of guest_mach.{h,c} at -O2 for the host's architecture and for x86_64 (Rosetta on an arm64 host), then planted
# defects on a scratch copy of the module; each must turn the test red. Every run is limited to 60 s.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
. "$HERE/../../../src/startup/mldr/macos/host/host_arch.sh"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/tests}/guest_mach"; SRC="$REPO/src/startup/mldr/macos"
mkdir -p "$OUT"
unit() { # SRC_DIR NAME ARCH: builds the test against that source dir and runs it; output in $OUT/NAME.out
	clang -arch "$3" -O2 -Wall -Wextra -Werror -I"$1" "$HERE/guest_mach_unit.c" "$1/guest_mach.c" -o "$OUT/$2" || return 99
	perl -e 'alarm 60; exec @ARGV' "$OUT/$2" > "$OUT/$2.out" 2>&1
}
ARCHS="$HOST_ARCH"; [ "$HOST_ARCH" = x86_64 ] || ARCHS="$HOST_ARCH x86_64"
NOTRUN=""
[ -z "${HOST_ONLY:-}" ] || { ARCHS="$HOST_ARCH"; NOTRUN="x86_64"; } # HOST_ONLY=1: no Rosetta run
[ -z "$NOTRUN" ] || echo "== guest_mach unit ($NOTRUN): NOT RUN (HOST_ONLY=1)"
for a in $ARCHS; do
	echo "== guest_mach unit ($a, -O2)"
	unit "$SRC" "unit_$a" "$a" || { echo "FAIL: $a"; cat "$OUT/unit_$a.out"; exit 4; }
	echo "  $(tail -1 "$OUT/unit_$a.out")"
done
echo "== guest_mach unit ($HOST_ARCH, -O1, AddressSanitizer and UBSan)"
clang -arch "$HOST_ARCH" -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror -I"$SRC" "$HERE/guest_mach_unit.c" "$SRC/guest_mach.c" -o "$OUT/unit_asan" &&
	perl -e 'alarm 60; exec @ARGV' "$OUT/unit_asan" > "$OUT/unit_asan.out" 2>&1 || { echo "FAIL: sanitizer run"; tail -20 "$OUT/unit_asan.out"; exit 4; }
echo "  $(tail -1 "$OUT/unit_asan.out")"
nfail=0
probe() { # NAME FILE SED_EXPR: the test must fail against the mutated module (ONLY="a b" runs just those)
	[ -z "${ONLY:-}" ] || case " $ONLY " in *" $1 "*) ;; *) return 0 ;; esac
	local d; d="$(mktemp -d "$OUT/mut_$1.XXXXXX")"; cp "$SRC/guest_mach.c" "$SRC/guest_mach.h" "$d"
	sed -i '' -e "$3" "$d/$2"
	cmp -s "$SRC/$2" "$d/$2" && { echo "FAIL: probe $1 changed nothing"; nfail=$((nfail+1)); return 0; }
	local rc=0; unit "$d" "mt_$1" "$HOST_ARCH" || rc=$?
	[ "$rc" != 99 ] || { echo "FAIL: probe $1 did not build"; nfail=$((nfail+1)); return 0; }
	[ "$rc" != 0 ] || { echo "FAIL: probe $1 was not caught"; nfail=$((nfail+1)); return 0; }
	# caught only by a named check: a FAIL line of the test, not a crash or a timeout alone
	grep -q '^FAIL .*guest_mach_unit\.c:[0-9]*: ' "$OUT/mt_$1.out" || { echo "FAIL: probe $1 made no check fail by name (rc=$rc)"; nfail=$((nfail+1)); return 0; }
	echo "  ok: probe $1 caught ($(grep -m1 FAIL "$OUT/mt_$1.out" | sed "s|^FAIL [^ ]*/||" | cut -c1-70))"
}
echo "== planted defects (each must be caught)"
# not planted: the receive-side first-descriptor check (hsize - hi < 12): with it gone the walk reads a few bytes too far but every message it passes is refused by the total
probe rcvend guest_mach.c 's/^\t\t\tif (hsize - hi < desc_size(type, true)) return MACH_RCV_INVALID_DATA;$/\t\t\t(void)0;/'
probe ports_each guest_mach.c 's/ports \&\& be_of(gm) \&\& st->ports_over/ports \&\& be_of(gm) \&\& d->size >= OOL_PORTS_MAX/'
probe zero_names guest_mach.c 's/} else if (!names) {/} else if (0) {/'
probe zero_len guest_mach.c 's/^\t\t\t\t\td.size = (uint32_t)o->len;.*$/\t\t\t\t\t(void)0;/'
probe taken_memory guest_mach.c 's/(code == MACH_SEND_INVALID_MEMORY \&\& i < st->first_bad)/(i < st->first_bad)/'
probe guarded_right guest_mach.c 's/type != MACH_MSG_OOL_DESCRIPTOR \&\& type != MACH_MSG_OOL_VOLATILE_DESCRIPTOR) {/type != MACH_MSG_OOL_DESCRIPTOR \&\& type != MACH_MSG_OOL_VOLATILE_DESCRIPTOR \&\& type != MACH_MSG_GUARDED_PORT_DESCRIPTOR) {/'
probe no_can_unmap guest_mach.c 's/if (o->dealloc \&\& gm->ops.can_unmap) {/if (o->dealloc) {/'
probe destroy_clamp guest_mach.c 's/^\tif (hsize > hlen) hsize = hlen;$/\t(void)0;/'
probe names_32bit guest_mach.c 's/uint64_t total = 0;/uint32_t total = 0;/'
probe names_memory guest_mach.c 's/if (type == MACH_MSG_OOL_PORTS_DESCRIPTOR) {$/if (is_ool(type)) {/'
probe trailer_size guest_mach.c 's/gsz = hsz - 4;/gsz = hsz;/'
probe guarded_order guest_mach.c 's/d->name = rd32(p + (wide ? 12 : 4), be);/d->name = rd32(p + (wide ? 12 : 8), be);/'
probe flags_order guest_mach.c 's/d->gflags = rd16(p + 8, be);/d->gflags = rd16(p + 8, false);/'
probe audit_swap guest_mach.c 's/for (uint32_t i = 0; i < n; i += 4) wr32(g + i, rd32(h + i, false), be);/memcpy(g, h, n);/'
probe ctx_zero guest_mach.c 's/else wr32(p, (uint32_t)d->ctx, be);/else wr32(p, 0, be);/'
probe ctx_zero2 guest_mach.c 's/d->ctx = wide ? rd64(p, be) : rd32(p, be);/d->ctx = wide ? rd64(p, be) : rd32(p, be) \& 0xffff;/'
probe ool12 guest_mach.c 's/return type == MACH_MSG_PORT_DESCRIPTOR || !wide ? 12 : 16;/return type == MACH_MSG_PORT_DESCRIPTOR || !wide || is_ool(type) ? 12 : 16;/'
probe dealloc guest_mach.c 's/^\td->dealloc = 0;$/\t(void)0;/'
probe hostfree guest_mach.c 's/^\t\tif (reg\[i\].hlen) mach_vm_deallocate(.*$/\t\t(void)reg[i];/'
probe noguard guest_mach.c 's/p = gm->ops.guard;/p = (void *)0x10;/'
probe oldnames guest_mach.c 's/wr32(p + 4 \* w, names\[w\], be);/wr32(p + 4 * w, rd32(p + 4 * w, be), be);/'
probe hostcopy guest_mach.c 's/if (names \&\& (const void \*)names != o->sent) mach_vm_deallocate/if (0) mach_vm_deallocate/'
probe earlier guest_mach.c 's/i < st->first_bad/i <= st->first_bad/'
probe restoreaddr guest_mach.c 's/^\t\t\t\td.addr = o->gaddr;$/\t\t\t\t(void)o->gaddr;/'
probe wrap guest_mach.c 's/if (gsize - gi > hcap - hi) return MACH_SEND_TOO_LARGE;/if (hi + (gsize - gi) > hcap) return MACH_SEND_TOO_LARGE;/'
probe virtcopy guest_mach.c 's/if (!ports \&\& o->dealloc) d->copy = MACH_MSG_VIRTUAL_COPY;/(void)0;/'
probe restorecopy guest_mach.c 's/^\t\t\t\td.copy = o->copy;$/\t\t\t\t(void)0;/'
probe rightsfirst guest_mach.c 's/i < st->first_rights ||/i <= st->first_rights ||/'
probe rightsonly guest_mach.c 's/(st->nrights == 1 \&\& i == st->first_rights)/(i == st->first_rights)/'
probe rightsnone guest_mach.c 's/(code == MACH_SEND_INVALID_RIGHT \&\& /(0 \&\& /'
probe oolindex guest_mach.c 's/st->ool\[k\].idx == i ? /st->ool[k].idx == i + 1 ? /'
probe idxkept guest_mach.c 's/const int i = (int)o->idx;/const int i = (int)k;/'
probe recvrights guest_mach.c 's/disp == MACH_MSG_TYPE_MOVE_RECEIVE/disp == 99/'
probe noinline guest_mach.c 's/if (valid) mach_msg_destroy/if (0) mach_msg_destroy/'
probe noarrays guest_mach.c 's/if (d.type == MACH_MSG_OOL_PORTS_DESCRIPTOR) destroy_names(names, d.size, d.disp);/(void)names;/'
probe nohostfree guest_mach.c 's/^\t\t\t\tmach_vm_deallocate(mach_task_self(), d.addr, d.type/\t\t\t\tif (0) mach_vm_deallocate(mach_task_self(), d.addr, d.type/'
probe toolargedestroys guest_mach.c 's/if (kr == MACH_RCV_INVALID_DATA ||/if (kr == MACH_RCV_TOO_LARGE || kr == MACH_RCV_INVALID_DATA ||/'
probe nodestroyonerror guest_mach.c 's/if (kr == MACH_RCV_INVALID_DATA ||/if (0 ||/'
probe unroundedask guest_mach.c 's/allowed = gm->ops.can_unmap(gm->ops.arg, lo, n);/allowed = gm->ops.can_unmap(gm->ops.arg, o->gaddr, o->len);/'
probe noask guest_mach.c 's/if (o->dealloc \&\& gm->ops.can_unmap) {/if (0) {/'
probe ignoreanswer guest_mach.c 's/allowed = gm->ops.can_unmap(gm->ops.arg, lo, n);/(void)gm->ops.can_unmap(gm->ops.arg, lo, n);/'
probe combined guest_mach.c 's/const kern_return_t code = kr \& ~MACH_MSG_MASK;/const kern_return_t code = kr;/'
probe nonewarray guest_mach.c 's/d.dealloc = 1;/d.dealloc = 0;/'
probe above4g guest_mach.c 's/gaddr + len <= (uint64_t)1 << 32;/gaddr + len <= (uint64_t)1 << 40;/'
probe top4g guest_mach.c 's/gaddr + len <= (uint64_t)1 << 32;/gaddr + len < (uint64_t)1 << 32;/'
probe givenames guest_mach.c 's/else destroy_names(names, d.size, d.disp); \/\*/else (void)0; \/*/'
probe sameaddr guest_mach.c 's/if (names \&\& (const void \*)names != o->sent) mach_vm_deallocate/if (1) mach_vm_deallocate/'
probe sendend guest_mach.c 's/if (gsize - gi < desc_size(type, wide)) return/if (gsize - gi < 12) return/'
probe hostcap guest_mach.c 's/if (hcap - hi < desc_size(type, true)) return MACH_SEND_TOO_LARGE;/if (0) return MACH_SEND_TOO_LARGE;/'
probe tailcap guest_mach.c 's/if (gsize - gi > hcap - hi)/if (gsize - gi >= hcap - hi)/'
probe rcvtype guest_mach.c 's/if (type > MACH_MSG_DESCRIPTOR_MAX) return MACH_RCV_INVALID_TYPE;/if (0) return MACH_RCV_INVALID_TYPE;/'
probe trlbuf guest_mach.c 's/if (hsz_trl > hlen - hsize) return MACH_RCV_INVALID_DATA;/if (0) return MACH_RCV_INVALID_DATA;/'
probe sendpinw guest_mach.c 's/o->gaddr, o->len, false);/o->gaddr, o->len, true);/'
probe recvpinw guest_mach.c 's/r->gaddr, len, true);/r->gaddr, len, false);/'
probe restorepinw guest_mach.c 's/pin(gm->ops.arg, o->gaddr, o->len, true);/pin(gm->ops.arg, o->gaddr, o->len, false);/'
probe unpinrelease guest_mach.c 's/if (o->pinned) gm->ops.unpin(gm->ops.arg, o->gaddr, o->len);/if (o->pinned) gm->ops.unpin(gm->ops.arg, o->gaddr, o->len + 1);/'
probe unpinrecv guest_mach.c 's/gm->ops.unpin(gm->ops.arg, r->gaddr, len);/gm->ops.unpin(gm->ops.arg, r->gaddr, len + 1);/'
probe unpinrestore guest_mach.c 's/if (p) gm->ops.unpin(gm->ops.arg, ga, len);/if (p) gm->ops.unpin(gm->ops.arg, ga, len + 1);/'
probe leakcopy guest_mach.c 's/^\t\tfree(o->copy_buf);$/\t\t(void)o->copy_buf;/'
probe leakstate guest_mach.c 's/^\tfree(st->ool);$/\t(void)st->ool;/'
probe volatile guest_mach.c 's/ || type == MACH_MSG_OOL_VOLATILE_DESCRIPTOR;/;/'
probe rcvabove guest_mach.c 's/if (!fits_guest(gm, r->gaddr, r->glen)) return false;/if (0) return false;/'
probe only32 guest_mach.c 's/return wide_of(gm) || gaddr/return gm->abi == 99 || gaddr/'
probe interrupted guest_mach.c 's/ || code == MACH_SEND_INTERRUPTED//'
probe restoresize guest_mach.c 's/^\twr32(gmsg + 4, st->gsize, be);$/\t(void)0;/'
probe restorebody guest_mach.c 's/^\tmemcpy(gmsg + gi, hmsg + hi, st->hsize - hi);$/\t(void)0;/'
probe takenall guest_mach.c 's/bool taken = kr == MACH_MSG_SUCCESS ||/bool taken = 1 ||/'
probe invmemdropped guest_mach.c 's/(code == MACH_SEND_INVALID_MEMORY \&\& i < st->first_bad) ||/0 ||/'
probe destroylen guest_mach.c 's/? (uint64_t)d.size \* 4 : d.size);/? d.size : d.size);/'
probe recvlen guest_mach.c 's/const uint64_t len = ports ? (uint64_t)d->size \* 4 : d->size;/const uint64_t len = ports ? d->size : d->size;/'
probe sendlen guest_mach.c 's/\.len = ports ? (uint64_t)d->size \* 4 : d->size }/.len = ports ? d->size : d->size }/'
[ "$nfail" = 0 ] || { echo "FAIL: $nfail planted defects were not caught"; exit 6; }
if [ -n "$NOTRUN" ]; then echo "NOT RUN: $NOTRUN (HOST_ONLY=1); guest_mach_unit OK for $HOST_ARCH only"; else echo "guest_mach_unit OK"; fi
