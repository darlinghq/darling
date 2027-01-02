#!/bin/sh
# Copyright (C) 2027 Lubos Dolezel
set -eu

if [ "$#" -lt 3 ]; then
    echo "Usage: $0 build-directory output test.c [compiler flags]" >&2
    exit 2
fi
root=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
build=$1
output=$2
test=$3
shift 3
mkdir -p "$build"
export TMPDIR="$build"

# Use the host CoreFoundation implementation to exercise real CFRuntime ownership.
if [ -n "${SWIFT_CF_ROOT:-}" ]; then
    swift=$SWIFT_CF_ROOT
elif command -v swift >/dev/null 2>&1; then
    swift=$(dirname "$(readlink -f "$(command -v swift)")")/../lib/swift
else
    swift=$(find /opt -maxdepth 2 -name 'swift-*-RELEASE' -type d 2>/dev/null | sort | tail -n 1)/usr/lib/swift
fi
if [ ! -f "$swift/linux/libFoundation.so" ]; then
    echo "Set SWIFT_CF_ROOT to Swift's usr/lib/swift directory" >&2
    exit 1
fi

# Swift's Linux CFSTR is a block-scope expression. The framework's exported strings
# need file-scope storage with the same layout.
sed -E 's/^(CFStringRef) ([A-Za-z0-9_]+) +\= CFSTR\(("[^"]*")\);$/HOST_CONSTANT(\2, \3);/' \
    "$root/src/ColorSync.c" > "$build/ColorSyncConstants.c"

"${CC:-clang}" -std=c11 -O2 -Wall -Wextra -Wno-deprecated-declarations -D_GNU_SOURCE \
    -DDEPLOYMENT_RUNTIME_SWIFT=1 -fblocks -isystem "$swift" \
    -I"$root/include" -I"$root/src" -I"$root/tests/host" \
    -include "$root/tests/host/HostConstants.h" "$@" \
    "$test" "$build/ColorSyncConstants.c" "$root/src/ColorSyncProfile.c" \
    "$root/src/ColorSyncTransform.c" "$root/src/ColorSyncDevice.c" "$root/src/ICCBuilder.c" \
    "$root/src/ICCProfile.c" "$root/src/ICCTransform.c" -L"$swift/linux" -Wl,-rpath,"$swift/linux" \
    -lFoundation -lcrypto -lm -pthread -ldl -o "$output"
