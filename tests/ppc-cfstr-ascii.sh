#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# The CFSTR of the ppc slices must be ASCII when they are built by a GCC without tools/ppc-toolchain/patches/gcc-darwin-cfstring-utf16.patch,
# whose CFSTR is a constant 8-bit string: a literal with other characters shows its UTF-8 bytes as Latin-1 characters ("âXX" for the
# command-key symbol of a menu item). For such a toolchain, the sources of the frameworks must spell these characters as UTF-16 code
# units (or in a string made at run time). A patched GCC stores them as UTF-16, as Apple's compilers do.
# Usage: ppc-cfstr-ascii.sh [<darling source directory>]; prints the offending lines and fails when there are any.
set -u
root=${1:-$(cd "$(dirname "$0")/.." && pwd)}
found=$(cd "$root" && grep -rnP 'CFSTR\("[^"]*[\x80-\xff]' --include='*.c' --include='*.m' --include='*.cpp' --include='*.mm' \
	src/frameworks src/libsystem_coreservices src/startup 2>/dev/null)
if [ -n "$found" ]; then
	echo "FAIL: CFSTR literals with characters that are not ASCII:"
	echo "$found"
	exit 1
fi
echo "PASS ppc-cfstr-ascii"
