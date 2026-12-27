#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# build.sh SRC_DIR OUT_DIR: builds the machsrv objects and the machsrv binary into OUT_DIR. Host tool, arm64 macOS.
set -euo pipefail
# a scratch copy of this dir (mutation probes) has no host/ beside it; its caller sourced host_arch.sh, which exports HOST_ARCH
[ -n "${HOST_ARCH:-}" ] || . "$(dirname "${BASH_SOURCE[0]}")/../host/host_arch.sh"
case "$HOST_ARCH" in arm64|x86_64) ;; *) echo "FAIL: HOST_ARCH must be arm64 or x86_64, got '$HOST_ARCH'" >&2; exit 2 ;; esac
SRC="$1"; OUT="$2"
# the same scratch copy has no libsystem/ beside it either; the script in the repository always does
GUARD="$(dirname "${BASH_SOURCE[0]}")/../libsystem/libc/shared_cache.sh"
if [ -f "$GUARD" ]; then . "$GUARD"; refuse_shared "$OUT"; fi
mkdir -p "$OUT"
for c in xpc_dict xpc_lookup machsrv proxy; do
	clang -arch "$HOST_ARCH" -O2 -Wall -Werror -c "$SRC/$c.c" -o "$OUT/$c.o"
done
clang -arch "$HOST_ARCH" -O2 -Wall -Werror -c "$SRC/machsrv_main.c" -o "$OUT/machsrv_main.o"
clang -arch "$HOST_ARCH" "$OUT/machsrv_main.o" "$OUT/machsrv.o" "$OUT/xpc_dict.o" "$OUT/xpc_lookup.o" "$OUT/proxy.o" -o "$OUT/machsrv"
