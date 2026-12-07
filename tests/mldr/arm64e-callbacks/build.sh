#!/bin/sh
# Builds the callbacks test (arm64 Darling SDK and ld64 on PATH, or pass CC/SDK).
# Run in the guest: ./arm64e-callbacks-run ./arm64e-callbacks-main (from this directory).
set -eu
cd "$(dirname "$0")"
cc=${CC:-clang}
sdk=${SDK:?set SDK to the arm64 Darling SDK}
c() { "$cc" -isysroot "$sdk" -mmacosx-version-min=11.0 "$@"; }
c -arch arm64e -o arm64e-callbacks-main arm64e-callbacks-main.c
c -arch arm64 -o arm64e-callbacks-run ../../dyld/arm64e-dlsym/arm64e-dlsym-run.c
