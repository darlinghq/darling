#!/usr/bin/env bash
# Checks an installed toolchain: the expected tools exist, a ppc object assembles and links into a
# dylib, and lipo and otool read it back as ppc. Runs only on output of this toolchain.
set -euo pipefail

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
# shellcheck source=versions.env
. "$here/versions.env"
PREFIX=${PPC_TC_PREFIX:-$HOME/ppc-toolchain}
t=$PREFIX/bin/$TARGET

for tool in as ld ar ranlib lipo nm otool install_name_tool strip size gcc; do
	[[ -x $t-$tool ]] || { echo "smoke: missing $t-$tool" >&2; exit 1; }
done

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

printf '\t.text\n\t.globl _f\n_f:\n\tli r3,0\n\tblr\n' >"$tmp/f.s"
"$t-as" -arch ppc -o "$tmp/f.o" "$tmp/f.s"
printf 'int g(int x) { return x + 1; }\n' >"$tmp/g.c"
"$t-gcc" -O2 -c -o "$tmp/g.o" "$tmp/g.c"
"$t-ld" -arch ppc -dylib -macosx_version_min 10.4 -undefined suppress -flat_namespace -o "$tmp/t.dylib" "$tmp/f.o" "$tmp/g.o"

archs=$("$t-lipo" -archs "$tmp/t.dylib")
[[ $archs == ppc ]] || { echo "smoke: lipo -archs printed '$archs', expected ppc" >&2; exit 1; }
"$t-otool" -hv "$tmp/t.dylib" | grep -q ' PPC ' || { echo "smoke: otool -hv does not report PPC" >&2; exit 1; }
"$t-nm" "$tmp/t.dylib" | grep -q ' T _f$' || { echo "smoke: _f missing from the linked dylib" >&2; exit 1; }
[[ -f $("$t-gcc" -print-libgcc-file-name) ]] || { echo "smoke: libgcc.a missing" >&2; exit 1; }
echo "smoke: ok (lipo -archs: $archs)"
