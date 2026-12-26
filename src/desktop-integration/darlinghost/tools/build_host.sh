#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds dh-provider and dh-run for one host arch, compiling the machsrv library sources itself (machsrv's own build.sh hardcodes arm64
# and is untouched). Usage: build_host.sh ARCH OUTDIR [EXTRA_CFLAGS...]   e.g. build_host.sh x86_64 /tmp/o -fsanitize=address
set -euo pipefail
[ $# -ge 2 ] || { echo "usage: build_host.sh ARCH OUTDIR [EXTRA_CFLAGS...]" >&2; exit 2; }
ARCH=$1 OUT=$2; shift 2
HERE="$(cd "$(dirname "$0")/.." && pwd)"
MS="$HERE/../../startup/mldr/macos/machsrv"
mkdir -p "$OUT"
CF=(-arch "$ARCH" -O2 -Wall -Wextra -Werror -I"$HERE/include" -I"$HERE/provider" -I"$MS" "$@")
clang "${CF[@]}" "$HERE/provider/dh_provider.c" "$HERE/provider/dh_bootstrap_raw.c" -o "$OUT/dh-provider"
clang "${CF[@]}" "$HERE/provider/dh_run.c" "$HERE/provider/dh_bootstrap_raw.c" \
	"$MS/machsrv.c" "$MS/xpc_lookup.c" "$MS/xpc_dict.c" "$MS/proxy.c" -o "$OUT/dh-run"
for b in dh-provider dh-run; do codesign -s - -f "$OUT/$b"; done
echo "built $OUT/dh-provider $OUT/dh-run ($ARCH)"
