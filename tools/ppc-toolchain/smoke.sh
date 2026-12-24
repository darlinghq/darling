#!/usr/bin/env bash
# Checks an installed toolchain. Runs only on output of this toolchain.
#
#   smoke.sh           the final toolchain (build.sh ... gcc-final normalise)
#   smoke.sh stage1    the stage 1 output only (build.sh ... gcc-stage1)
#
# Both: the expected tools exist, a ppc object assembles and links into a dylib, and lipo, otool and nm read it back.
# The final toolchain also compiles hello files in C, C++, Objective-C and Objective-C++, links an executable and
# dylibs, checks the install names, the symbols the GCC runtime imports, the layout, UTF-16 constant CFStrings and the
# manifest.
set -euo pipefail

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
# shellcheck source=versions.env
. "$here/versions.env"
PREFIX=${PPC_TC_PREFIX:-$HOME/ppc-toolchain}
t=$PREFIX/bin/$TARGET
mode=${1:-final}
[[ $mode == final || $mode == stage1 ]] || { echo "usage: smoke.sh [stage1]" >&2; exit 2; }

fail() { echo "smoke: $*" >&2; exit 1; }

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

check_stage1() {
	local tool archs
	for tool in as ld ar ranlib lipo nm otool install_name_tool strip size gcc; do
		[[ -x $t-$tool ]] || fail "missing $t-$tool"
	done
	printf '\t.text\n\t.globl _f\n_f:\n\tli r3,0\n\tblr\n' >"$tmp/f.s"
	"$t-as" -arch ppc -o "$tmp/f.o" "$tmp/f.s"
	printf 'int g(int x) { return x + 1; }\n' >"$tmp/g.c"
	"$t-gcc" -O2 -c -o "$tmp/g.o" "$tmp/g.c"
	"$t-ld" -arch ppc -dylib -macosx_version_min 10.4 -undefined suppress -flat_namespace -o "$tmp/t.dylib" "$tmp/f.o" "$tmp/g.o"
	archs=$("$t-lipo" -archs "$tmp/t.dylib")
	[[ $archs == ppc ]] || fail "lipo -archs printed '$archs', expected ppc"
	"$t-otool" -hv "$tmp/t.dylib" | grep -q ' PPC ' || fail "otool -hv does not report PPC"
	"$t-nm" "$tmp/t.dylib" | grep -q ' T _f$' || fail "_f missing from the linked dylib"
	[[ -f $("$t-gcc" -print-libgcc-file-name) ]] || fail "libgcc.a missing"
	echo "smoke: stage 1 ok (lipo -archs: $archs)"
}

expect_install_name() { # dylib expected
	local got
	got=$("$t-otool" -D "$1" | tail -n 1)
	[[ $got == "$2" ]] || fail "$1 has the install name '$got', expected '$2'"
}

expect_dependency() { # image expected
	"$t-otool" -L "$1" | awk 'NR > 1 { print $1 }' | grep -qxF "$2" || fail "$1 does not depend on '$2': $("$t-otool" -L "$1" | tr '\n' ' ')"
}

expect_ppc() { # file
	[[ $("$t-lipo" -archs "$1") == ppc ]] || fail "$1 is not a thin ppc file"
}

check_final() {
	local lib=$PREFIX/$TARGET/lib gcc_lib=$PREFIX/lib/gcc/$TARGET/$GCC_VERSION f dirs actual unlisted stale words
	local allow=$here/undefined-symbols.allow
	for f in "libexec/gcc/$TARGET/$GCC_VERSION/cc1obj" "libexec/gcc/$TARGET/$GCC_VERSION/cc1objplus" "bin/$TARGET-g++" "bin/$TARGET-strip"; do
		[[ -x $PREFIX/$f ]] || fail "missing $PREFIX/$f"
	done
	for f in libgcc.a libgcc_eh.a libgcov.a include/unwind.h; do
		[[ -f $gcc_lib/$f ]] || fail "missing $gcc_lib/$f"
	done
	for f in libgcc_s.1.1.dylib libstdc++.6.dylib; do
		[[ -f $lib/$f ]] || fail "missing $lib/$f"
		expect_ppc "$lib/$f"
	done

	# the libstdc++ headers, in the one directory that a consumer of the toolchain looks in
	shopt -s nullglob
	dirs=("$PREFIX/$TARGET"/include/c++/*/)
	shopt -u nullglob
	((${#dirs[@]} == 1)) || fail "expected exactly one $PREFIX/$TARGET/include/c++/<version>, found ${#dirs[@]}: ${dirs[*]}"
	[[ ${dirs[0]%/} == "$PREFIX/$TARGET/include/c++/$GCC_VERSION" && -f ${dirs[0]}vector ]] || fail "${dirs[0]} is not the $GCC_VERSION library headers"

	# the install names the GCC runtime is normalised to, and no path of the build left in a dependency
	expect_install_name "$lib/libgcc_s.1.1.dylib" @executable_path/libgcc_s.1.1.dylib
	expect_install_name "$lib/libstdc++.6.dylib" @executable_path/libstdc++.6.dylib
	for f in "$lib"/*.dylib; do
		[[ -L $f ]] && continue
		"$t-otool" -L "$f" | awk 'NR > 1 { print $1 }' | grep -vE '^(@executable_path/|/usr/lib/)' && fail "$f depends on a path outside @executable_path and /usr/lib"
	done

	# the symbols that the runtime imports without a defining library (libSystem is a stub, and so is the old libgcc_s)
	# must be the ones that are listed (nm -u lists every undefined symbol, also those the other dylib or the stub defines)
	actual=$(for f in libgcc_s.1.1.dylib libstdc++.6.dylib; do
		"$t-nm" -u "$lib/$f" | awk -v lib="$f" 'NF != 1 { print "smoke: unexpected nm -u line: " $0 > "/dev/stderr"; bad = 1 } { print lib, $NF } END { exit bad }'
	done | LC_ALL=C sort -u)
	unlisted=$(LC_ALL=C comm -13 <(grep -v '^#' "$allow" | grep . | LC_ALL=C sort -u) <(echo "$actual"))
	if [[ -n $unlisted ]]; then
		echo "smoke: undefined symbols that $allow does not list (the whole import list follows, to copy from):" >&2
		echo "$unlisted" >&2
		fail "$(wc -l <<<"$unlisted") unlisted undefined symbols"
	fi
	stale=$(LC_ALL=C comm -23 <(grep -v '^#' "$allow" | grep . | LC_ALL=C sort -u) <(echo "$actual"))
	[[ -z $stale ]] || echo "smoke: note: allowlist entries that are no longer imported: $(tr '\n' ' ' <<<"$stale")"

	cat >"$tmp/hello.c" <<'SRC'
#include <stdio.h>
int main(void) { puts("hello"); return 0; }
SRC
	cat >"$tmp/hello.cc" <<'SRC'
#include <vector>
int count(void) { std::vector<int> v(3, 1); v.push_back(2); return static_cast<int>(v.size()); }
SRC
	cat >"$tmp/hello.m" <<'SRC'
@interface Hello { void *isa; }
+ (int)answer;
@end
@implementation Hello
+ (int)answer { return 42; }
@end
SRC
	cat >"$tmp/hello.mm" <<'SRC'
#include <vector>
@interface Hello { void *isa; }
+ (int)answer;
@end
@implementation Hello
+ (int)answer { std::vector<int> v(2); return static_cast<int>(v.size()); }
@end
SRC
	"$t-gcc" -Wall -c -o "$tmp/hello-c.o" "$tmp/hello.c"
	"$t-g++" -Wall -c -o "$tmp/hello-cc.o" "$tmp/hello.cc"
	"$t-gcc" -Wall -x objective-c -fnext-runtime -c -o "$tmp/hello-m.o" "$tmp/hello.m"
	"$t-g++" -Wall -x objective-c++ -fnext-runtime -c -o "$tmp/hello-mm.o" "$tmp/hello.mm"
	for f in hello-c hello-cc hello-m hello-mm; do expect_ppc "$tmp/$f.o"; done

	# the stub libSystem has no symbols, so the links allow undefined ones, as the ppc slice's own links do
	"$t-gcc" -Wl,-undefined,dynamic_lookup -o "$tmp/hello" "$tmp/hello.c"
	expect_ppc "$tmp/hello"
	expect_dependency "$tmp/hello" /usr/lib/libSystem.B.dylib
	"$t-gcc" -dynamiclib -install_name /usr/lib/libhello.dylib -Wl,-undefined,dynamic_lookup -o "$tmp/libhello.dylib" "$tmp/hello.c"
	expect_ppc "$tmp/libhello.dylib"
	expect_install_name "$tmp/libhello.dylib" /usr/lib/libhello.dylib
	expect_dependency "$tmp/libhello.dylib" /usr/lib/libSystem.B.dylib
	"$t-g++" -dynamiclib -Wl,-undefined,dynamic_lookup -o "$tmp/libcount.dylib" "$tmp/hello.cc"
	expect_ppc "$tmp/libcount.dylib"
	expect_dependency "$tmp/libcount.dylib" @executable_path/libstdc++.6.dylib

	# a constant CFString with characters that are not ASCII is UTF-16 in __TEXT,__ustring (big-endian, NUL-terminated),
	# with the Unicode flag and its length in UTF-16 units; an ASCII one stays 8-bit (patches/gcc-darwin-cfstring-utf16.patch)
	printf '%s\n' 'const void *a = __builtin___CFStringMakeConstantString("ascii");' \
		'const void *u = __builtin___CFStringMakeConstantString("caf\xc3\xa9 \xe6\x97\xa5\xf0\x9f\x98\x80");' >"$tmp/cfstr.c"
	"$t-gcc" -Wall -c -o "$tmp/cfstr.o" "$tmp/cfstr.c"
	"$t-gcc" -dynamiclib -Wl,-undefined,dynamic_lookup -o "$tmp/libcfstr.dylib" "$tmp/cfstr.o"
	words=$("$t-otool" -s __TEXT __ustring "$tmp/libcfstr.dylib" | sed -n 's/^[0-9a-f]*[[:space:]]//p' | tr -d ' \n')
	[[ $words == 00630061006600e9002065e5d83dde000000* ]] || fail "no UTF-16 constant CFString in __ustring: '$words'"
	words=$("$t-otool" -s __DATA __cfstring "$tmp/libcfstr.dylib" | sed -n 's/^[0-9a-f]*[[:space:]]//p' | tr -d '\n')
	grep -Eq '000007d0 [0-9a-f]{8} 00000008' <<<"$words" || fail "no UTF-16 CFString of 8 units in __cfstring: '$words'"
	grep -Eq '000007c8 [0-9a-f]{8} 00000005' <<<"$words" || fail "no 8-bit CFString of 5 characters in __cfstring: '$words'"

	# the manifest still describes the installed files
	grep -E '^[0-9a-f]{64}  ' "$PREFIX/manifest.txt" | (cd "$PREFIX" && sha256sum --quiet -c -) || fail "the files no longer match $PREFIX/manifest.txt"
	echo "smoke: final toolchain ok ($(wc -l <<<"$actual") imported symbols, all listed)"
}

check_stage1
[[ $mode == stage1 ]] || check_final
