#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# V2 end to end: a small guest over dh_ring.h, dh_bell.h and dh_client_region talks to the real channel core, vdec_ctl.m, vdec_rings.c, the
# engine and VideoToolbox, and every frame it copies out of a slot must equal `vref reader`: clip a three times (FORMAT records between them), and clips a, c, a (a size change), in
# NV12 (420v) and BGRA, with three slots and a 64 KiB ring, so that the ring fills and wraps and the slots run out (the test counts all
# three, and fails if one did not happen). A flood of release doorbells runs beside it, with no time limit.
# The guest runs in a second process (vdec_e2e_split.h): the provider's own dh_bell_target_ok refuses a receive right in its process.
# Usage: e2e.sh ARCH CLIPDIR VREF [ASAN]   VREF: the host reference tool built for ARCH. VDEC_SRC points the build at a scratch copy.
set -euo pipefail

HERE=$(cd "$(dirname "$0")" && pwd)
DH=$HERE/../../../../../src/desktop-integration/darlinghost
VDEC_SRC=${VDEC_SRC:-$DH/provider/vdec}
. "$HERE/../../../../../src/startup/mldr/macos/host/host_arch.sh"
ARCH=$1 CLIPS=$2 VREF=$3 SAN=${4:-}
fail() { echo "v2 e2e: $*" >&2; exit 1; }
run() { if [ "$ARCH" = "$HOST_ARCH" ]; then "$@"; else arch -"$ARCH" "$@"; fi; }
T=$(mktemp -d "${TMPDIR:-/tmp}/v2e2e.XXXXXX")
trap 'rm -rf "$T"' EXIT
f=(-arch "$ARCH" -fobjc-arc -O1 -g -Wall -Wextra -Werror -Wno-deprecated-declarations -Wno-unused-parameter -I"$DH/include" -I"$DH/provider"
    -I"$DH/client" -I"$HERE" -I"$VDEC_SRC" -DVDEC_E2E)
[ -z "$SAN" ] || f+=(-fsanitize=address)
clang "${f[@]}" -DDH_KIND_VDEC -c "$DH/provider/dh_channel.c" -o "$T/chan.o"
clang "${f[@]}" "$HERE/vdec_core_test.m" "$T/chan.o" "$DH/client/dh_client_region.c" "$VDEC_SRC"/vdec_{ctl,engine,deliver,fmt}.m \
    "$VDEC_SRC"/vdec_{avcc,rings}.c -framework AVFoundation -framework CoreMedia -framework CoreVideo -framework VideoToolbox \
    -framework Foundation -o "$T/e2e"
for fmt in 420v BGRA; do
	for group in "a a a" "a c a"; do
		args=()
		for c in $group; do
			[ -s "$T/$c.$fmt.ref" ] || run "$VREF" reader "$fmt" "$CLIPS/$c.mov" | cut -d' ' -f2- >"$T/$c.$fmt.ref"
			args+=("$CLIPS/$c.mov" "$T/$c.$fmt.ref")
		done
		# The guest is a second process, and a hostile one: kernel objects as doorbells are refused, and a request of another client is timed
		# (vdec_e2e_split.h), and it changes the cache mode of every entry it holds before START and while decoding (dh_ring.h copies through dh_shared.h).
		E2E_HOSTILE=bells,latency,modes run "$T/e2e" "$fmt" "${args[@]}" || fail "$ARCH $fmt $group: failed"
	done
done

# The same decode in the shipped dh-provider, started by dh-run as a user starts it: the guest has machsrv as its bootstrap port and an
# empty allowlist, and so has the provider, so a host service that VideoToolbox looks up shows up here as a failure. The guest reads
# clips that were dumped outside dh-run, since AVFoundation would need those services too.
"$DH/tools/build_host.sh" "$ARCH" "$T/ship" >"$T/ship.log" 2>&1 || { cat "$T/ship.log"; fail "$ARCH: the shipped provider does not build"; }
# The test's stand-in for the core's doorbell check must never be part of the shipped provider.
nm "$T/ship/dh-provider" >"$T/ship.nm" && grep -q vdec_open "$T/ship.nm" || fail "$ARCH: the shipped provider has no symbols to check"
! grep -q vdec_test_bell_ok "$T/ship.nm" || fail "$ARCH: the shipped provider contains vdec_test_bell_ok"
"$DH/tools/build_client.sh" host "$ARCH" "$T/hostlib" >"$T/lib.log" 2>&1 || { cat "$T/lib.log"; fail "$ARCH: the host client library does not build"; }
clang "${f[@]%-DVDEC_E2E}" -DDH_HOST_SIDE -I"$DH/include" "$HERE/vdec_shipped_test.m" "$T/hostlib/libdarlinghost_host.a" "$VDEC_SRC"/vdec_{engine,deliver,fmt}.m \
    "$VDEC_SRC"/vdec_{rings,avcc}.c -framework AVFoundation -framework CoreMedia -framework CoreVideo -framework VideoToolbox -framework Foundation -o "$T/shipped"
for c in a c; do run "$T/shipped" dump "$CLIPS/$c.mov" "$T/$c.dump"; done
shipped=ok
for spec in "420v a c a" "BGRA a a a"; do
	set -- $spec
	fmt=$1
	shift
	args=()
	for c in "$@"; do args+=("$T/$c.dump" "$T/$c.$fmt.ref"); done
	run perl -e 'alarm 600; exec @ARGV' "$T/ship/dh-run" --provider "$T/ship/dh-provider" -- "$T/shipped" "$fmt" "${args[@]}" || { shipped="failed ($fmt $*)"; break; }
done
# A failure here is fatal. E2E_SHIPPED=0 only prints it, for a host whose provider cannot decode yet.
if [ "$shipped" != ok ]; then
	[ "${E2E_SHIPPED:-1}" = 0 ] || fail "$ARCH: the decode in the shipped provider $shipped"
	echo "v2 e2e $ARCH: the decode in the shipped provider $shipped (not fatal: E2E_SHIPPED=0)"
else
	echo "v2 e2e $ARCH: the decode in the shipped provider OK"
fi
echo "v2 e2e $ARCH: two-process decode OK"
