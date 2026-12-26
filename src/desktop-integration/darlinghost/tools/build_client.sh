#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds libdarlinghost from client/dh_client.c in its two forms.
#   build_client.sh guest OUTDIR            native arm64 guest library OUTDIR/libdarlinghost.dylib (install name /usr/lib/libdarlinghost.dylib),
#                                           built like libdispatch against the private libSystem tbd and headers, codesigned; every
#                                           `nm -u` symbol must be in libSystem.tbd, and the thread/reply-port helpers must not be imported
#   build_client.sh host ARCH OUTDIR [CFLAGS...]   ARCH: arm64, x86_64 or "host" ($HOST_ARCH, host_arch.sh seam); host-side static archive OUTDIR/libdarlinghost_host.a (-DDH_HOST_SIDE, host libSystem);
#                                           add -DDH_TEST_COUNTERS for the test lookup counter
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"
LS="$HERE/../../startup/mldr/macos/libsystem"
. "$HERE/../../startup/mldr/macos/host/host_arch.sh"
mode=${1:-}
case "$mode" in
guest)
	[ $# -eq 2 ] || { echo "usage: build_client.sh guest OUTDIR" >&2; exit 2; }
	OUT=$2; mkdir -p "$OUT"
	RES="$(clang -print-resource-dir)/include"
	GA=(-arch arm64 -mmacosx-version-min=11.0) # arch-lint: guest (the native arm64 guest library, not a host tool)
	clang "${GA[@]}" -O2 -fPIC -fno-stack-protector -ffreestanding -fno-builtin -Wall -Wextra -Wno-unused-parameter -Werror \
		-nostdinc -isystem "$LS/libc/include" -isystem "$RES" -I"$HERE/include" -I"$HERE/provider" \
		-c "$HERE/client/dh_client.c" -o "$OUT/dh_client.o"
	clang "${GA[@]}" -dynamiclib -nostdlib -install_name /usr/lib/libdarlinghost.dylib \
		-Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache -L"$LS" -lSystem "$OUT/dh_client.o" -o "$OUT/libdarlinghost.dylib"
	codesign -s - -f "$OUT/libdarlinghost.dylib"
	python3 -I "$LS/tbd_symbols.py" "$LS/libSystem.tbd" | sort -u > "$OUT/tbd.txt"
	nm -u "$OUT/libdarlinghost.dylib" | awk 'NF {print $NF}' | sort -u > "$OUT/imports.txt"
	extra=$(comm -23 "$OUT/imports.txt" "$OUT/tbd.txt") || { echo "FAIL: comm failed" >&2; exit 1; }
	if [ -n "$extra" ]; then echo "FAIL: imports not in libSystem.tbd:" >&2; echo "$extra" >&2; exit 1; fi
	if grep -E 'thread_get_special_reply_port|mig_get_reply_port' "$OUT/imports.txt"; then echo "FAIL: special reply port import" >&2; exit 1; fi
	echo "built $OUT/libdarlinghost.dylib ($(wc -l < "$OUT/imports.txt" | tr -d ' ') imports, all in libSystem.tbd)"
	;;
host)
	[ $# -ge 3 ] || { echo "usage: build_client.sh host ARCH OUTDIR [CFLAGS...]" >&2; exit 2; }
	ARCH=$2 OUT=$3; shift 3; mkdir -p "$OUT"
	[ "$ARCH" = host ] && ARCH=$HOST_ARCH
	case "$ARCH" in arm64 | x86_64) ;; *) echo "build_client.sh: bad arch $ARCH" >&2; exit 2 ;; esac
	CF=(-arch "$ARCH" -O2 -Wall -Wextra -Wno-unused-parameter -Werror -DDH_HOST_SIDE -I"$HERE/include" -I"$HERE/provider" "$@")
	clang "${CF[@]}" -c "$HERE/client/dh_client.c" -o "$OUT/dh_client_host.o"
	clang "${CF[@]}" -c "$HERE/provider/dh_bootstrap_raw.c" -o "$OUT/dh_bootstrap_raw.o"
	undef=$(nm -u "$OUT/dh_client_host.o")
	if grep -q '_bootstrap_look_up' <<<"$undef"; then echo "FAIL: host build references bootstrap_look_up" >&2; exit 1; fi
	rm -f "$OUT/libdarlinghost_host.a"
	libtool -static -o "$OUT/libdarlinghost_host.a" "$OUT/dh_client_host.o" "$OUT/dh_bootstrap_raw.o"
	echo "built $OUT/libdarlinghost_host.a ($ARCH)"
	;;
*) echo "usage: build_client.sh guest OUTDIR | host ARCH OUTDIR [CFLAGS...]" >&2; exit 2 ;;
esac
