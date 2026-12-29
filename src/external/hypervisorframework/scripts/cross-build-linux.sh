#!/bin/bash
# Copyright (C) 2026 Lê Đình Quốc Hưng @bobbyshop-vui
#
# cross-build-linux.sh — build libHypervisor.so and the test binary for
# arm64 Linux (glibc) from macOS, so the KVM end-to-end test can be run on a
# real Linux arm64 host without a Linux toolchain installed there.
#
# This is a convenience for verification. On an actual Linux host the normal
# path is simply `make -f tests/Makefile test`.
#
# Requires a sysroot containing aarch64-linux-gnu glibc (see docs/BUILDING.md).
#
# Usage: scripts/cross-build-linux.sh [sysroot-dir]
#
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SYSROOT="${1:-$ROOT/build/sysroot}"
OUT="$ROOT/build/linux-arm64"

if [[ ! -d "$SYSROOT" ]]; then
    echo "error: sysroot not found at $SYSROOT" >&2
    echo "       see docs/BUILDING.md for how to create it" >&2
    exit 1
fi

mkdir -p "$OUT"

TARGET=aarch64-linux-gnu
CFLAGS=(
    -target "$TARGET"
    --sysroot="$SYSROOT"
    -std=gnu11
    -O2
    -g
    -Wall -Wextra
    -fPIC
    -fvisibility=hidden
    -I"$ROOT"
    -I"$ROOT/Hypervisor"
    -I"$ROOT/vendor/linux-uapi"
    -I"$SYSROOT/include/aarch64-linux-gnu"
)

SRC_DIR="$ROOT/Hypervisor"
OBJDIR="$OUT/obj"
mkdir -p "$OBJDIR"

echo "== building libHypervisor.so for $TARGET"
OBJS=()
for src in "$SRC_DIR/hv_core.c" "$SRC_DIR/hv_gic.c" \
           "$SRC_DIR/hv_backend_linux.c"; do
    obj="$OBJDIR/$(basename "${src%.c}").o"
    echo "   CC ${src#$ROOT/}"
    clang "${CFLAGS[@]}" -c "$src" -o "$obj"
    OBJS+=("$obj")
done

echo "   LD libHypervisor.so"
clang -target "$TARGET" --sysroot="$SYSROOT" \
      -shared -Wl,-soname,libHypervisor.so \
      "${OBJS[@]}" -o "$OUT/libHypervisor.so" -lpthread

echo "== building test binary"
clang "${CFLAGS[@]}" \
      -I"$ROOT/tests" \
      "$ROOT/tests/test_hypervisor.c" \
      -L"$OUT" -lHypervisor -Wl,-rpath,'$ORIGIN' \
      -o "$OUT/test_hypervisor" -lpthread

echo
echo "built:"
echo "  $OUT/libHypervisor.so"
echo "  $OUT/test_hypervisor"
file "$OUT/libHypervisor.so" "$OUT/test_hypervisor"