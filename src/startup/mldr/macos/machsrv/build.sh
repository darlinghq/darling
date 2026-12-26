#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# build.sh SRC_DIR OUT_DIR: builds the machsrv objects and the machsrv binary into OUT_DIR. Host tool, arm64 macOS.
set -euo pipefail
SRC="$1"; OUT="$2"
mkdir -p "$OUT"
for c in xpc_dict xpc_lookup machsrv proxy; do
	clang -arch arm64 -O1 -Wall -Werror -c "$SRC/$c.c" -o "$OUT/$c.o"
done
clang -arch arm64 -O1 -Wall -Werror -c "$SRC/machsrv_main.c" -o "$OUT/machsrv_main.o"
clang -arch arm64 "$OUT/machsrv_main.o" "$OUT/machsrv.o" "$OUT/xpc_dict.o" "$OUT/xpc_lookup.o" "$OUT/proxy.o" -o "$OUT/machsrv"
