#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel
# Builds the real ToolUtils.cpp and FixMath.cpp for 32-bit x86 (a Darwin long is 32 bits wide) and runs the test of the bit and fixed-point
# operations. Usage: run.sh [c++ compiler, default g++]. Needs a compiler that can build with -m32.
set -Eeuo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
SUITE="$ROOT/tests/regressions/carboncore-fixmath-toolutils"
CXX="${1:-g++}"
CS="$ROOT/src/frameworks/CoreServices"
TMP="$(mktemp -d -t darling-fixmath.XXXXXXXX)"
trap 'rm -rf -- "$TMP"' EXIT
"$CXX" -m32 -std=c++17 -O1 -g -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=undefined \
  -D__APPLE_CC__=1 -D__MACH__=1 -D__APPLE__=1 -I"$ROOT/basic-headers" -I"$CS/include" -I"$CS/include/CarbonCore" \
  -c "$CS/src/CarbonCore/ToolUtils.cpp" -o "$TMP/ToolUtils.o"
"$CXX" -m32 -std=c++17 -O1 -g -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=undefined \
  -D__APPLE_CC__=1 -D__MACH__=1 -D__APPLE__=1 -I"$ROOT/basic-headers" -I"$CS/include" -I"$CS/include/CarbonCore" \
  -c "$CS/src/CarbonCore/FixMath.cpp" -o "$TMP/FixMath.o"
"$CXX" -m32 -std=c++17 -O1 -g -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=undefined \
  -D__APPLE_CC__=1 -D__MACH__=1 -D__APPLE__=1 -I"$ROOT/basic-headers" -I"$CS/include" -I"$CS/include/CarbonCore" \
  -x c++ "$SUITE/test.c" -x none "$TMP/ToolUtils.o" "$TMP/FixMath.o" -o "$TMP/fixmath-toolutils" -lm
timeout 30s "$TMP/fixmath-toolutils"
