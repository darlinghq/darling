#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Differential test: the same __cxa_demangle matrix (API contract + the mangled names of LLVM's test_demangle.pass.cpp and their
# truncations) runs as a host probe against the live macOS libc++abi and as a guest under dyld + launch against our private
# libc++abi.dylib; the outputs must be byte-identical. Mutation probes must each break it.
# Env: OUT (build-macos/dyld/out, needs test/launch and test/dyld), EXT (build-macos/dyld/ext), MUSL. Prints "cxa_demangle OK".
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
MLDR="$REPO/src/startup/mldr/macos"
OUT="${OUT:-$REPO/build-macos/dyld/out}"
EXT="${EXT:-$REPO/build-macos/dyld/ext}"
LS="$MLDR/libsystem"
CXXABI_DIR="$MLDR/libcxxabi"
export MUSL="${MUSL:-$REPO/build-macos/musl}"
unset LS_TEST_HOOKS
[ -x "$OUT/test/launch" ] && [ -x "$OUT/test/dyld" ] || { echo "FAIL: $OUT/test/launch and $OUT/test/dyld are missing; run dyld-port/run.sh"; exit 2; }
DEMANGLE_TEST="$EXT/libcxxabi/test/test_demangle.pass.cpp"
[ -f "$EXT/libcxxabi/src/cxa_demangle.cpp" ] && [ -f "$DEMANGLE_TEST" ] || { echo "FAIL: fetched LLVM libcxxabi (src and test) missing in $EXT"; exit 2; }
OUT="$(cd "$OUT" && pwd -P)"
EXT="$(cd "$EXT" && pwd -P)"
T="$OUT/test"
D="$OUT/cxa_demangle"
limit() { perl -e 'alarm 60; exec @ARGV' -- "$@"; }
rm -rf "$D"
mkdir -p "$D/ls" "$D/cxxabi" "$D/root/usr/lib" "$D/root/app" "$D/mut"
R="$(cd "$D/root" && pwd -P)"
RES="$(clang -print-resource-dir)/include"

"$LS/build.sh" "$LS" "$D/ls"
OUT="$D/cxxabi" EXT="$EXT" SKIP_FETCH=1 "$CXXABI_DIR/build.sh"
cp "$D/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib"
cp "$D/cxxabi/libc++abi.dylib" "$R/usr/lib/libc++abi.dylib"

echo "== corpus"
read -r n skew < <(python3 -I "$HERE/cxa_demangle_corpus.py" "$DEMANGLE_TEST" "$D/corpus.inc")
echo "  $n mangled names from test_demangle.pass.cpp (plus 2 truncations each; $skew host-newer-than-pinned-LLVM names left out)"

echo "== host probe"
clang -O2 -Wall -Werror -I"$HERE" -DCORPUS_INC=\""$D/corpus.inc"\" "$HERE/cxa_demangle_host.c" -lc++abi -o "$D/host"
limit "$D/host" > "$D/host.out" || { echo "FAIL: host probe rc=$?"; exit 4; }
[ "$(wc -l < "$D/host.out")" -gt 80000 ] || { echo "FAIL: host output too short"; exit 4; }

clang -arch arm64 -O2 -Wall -Werror -fno-stack-protector -fno-builtin -nostdinc -isystem "$LS/libc/include" -isystem "$RES" -nostdlib \
	-Wl,-e,_main -Wl,-no_fixup_chains -I"$HERE" -DCORPUS_INC=\""$D/corpus.inc"\" -L"$D/cxxabi" -lc++abi -L"$D/ls" -lSystem \
	"$HERE/cxa_demangle_guest.c" -o "$R/app/demangle"
codesign -s - -f "$R/app/demangle" 2> /dev/null

# demangle_diff ROOT: guest output must equal the host's; the diff is left in $D/diff.out
demangle_diff() {
	rc=0
	(cd "$D" && limit env -i "$T/launch" --root "$1" "$T/dyld" "$1/app/demangle" < /dev/null > "$D/guest.out" 2> "$D/guest.err") || rc=$?
	[ "$rc" = 0 ] && diff "$D/host.out" "$D/guest.out" > "$D/diff.out"
}

echo "== guest vs host (differential)"
demangle_diff "$R" || { echo "FAIL: guest rc=$rc differs from host"; head -20 "$D/diff.out"; head -c 300 "$D/guest.err"; exit 4; }
echo "  ok: $(wc -l < "$D/host.out" | tr -d ' ') lines identical (0 mismatches)"

echo "== mutation probes (each must break the differential)"
# probe NAME FILE SED: private libc++abi.dylib built from a scratch copy of the fetched sources with one edit
probe() {
	local name="$1" file="$2" expr="$3" M="$D/mut/$1"
	mkdir -p "$M/ext/libcxxabi" "$M/cxxabi" "$M/root/usr/lib" "$M/root/app"
	ln -sfn "$EXT/libcxx" "$M/ext/libcxx"
	ln -sfn "$EXT/libunwind" "$M/ext/libunwind"
	cp -R "$EXT/libcxxabi/include" "$EXT/libcxxabi/src" "$M/ext/libcxxabi/"
	cp "$M/ext/libcxxabi/$file" "$M/ext/libcxxabi/$file.orig"
	if [ "$expr" = STUB ]; then
		printf '%s\n' '#include <stddef.h>' 'extern "C" __attribute__((visibility("default"))) char *__cxa_demangle(const char *, char *, size_t *, int *s) { if (s) *s = -1; return 0; }' > "$M/ext/libcxxabi/$file"
	else
		sed -i '' -e "$expr" "$M/ext/libcxxabi/$file"
	fi
	cmp -s "$M/ext/libcxxabi/$file" "$M/ext/libcxxabi/$file.orig" && { echo "FAIL: probe $name changed nothing"; exit 6; }
	rm "$M/ext/libcxxabi/$file.orig"
	OUT="$M/cxxabi" EXT="$M/ext" SKIP_FETCH=1 "$CXXABI_DIR/build.sh" > "$M/build.log" 2>&1 || { echo "FAIL: probe $name did not build (probe error)"; tail -5 "$M/build.log"; exit 6; }
	cp "$D/ls/libSystem.B.dylib" "$M/root/usr/lib/"
	cp "$M/cxxabi/libc++abi.dylib" "$M/root/usr/lib/"
	cp "$R/app/demangle" "$M/root/app/"
	! demangle_diff "$(cd "$M/root" && pwd -P)" || { echo "FAIL: mutation $name not caught"; exit 6; }
	echo "  ok: $name caught (guest rc=$rc$([ "$rc" = 0 ] && echo ", $(wc -l < "$D/diff.out" | tr -d ' ') diff lines"))"
}
probe stub_restored src/cxa_demangle.cpp STUB
probe invalid_status src/cxa_demangle.cpp 's/demangle_invalid_mangled_name = -2/demangle_invalid_mangled_name = -4/'
probe null_name_ok src/cxa_demangle.cpp 's/if (MangledName == nullptr || (Buf != nullptr \&\& N == nullptr)) {/if (0) {/'
probe length_not_updated src/cxa_demangle.cpp 's/\*N = O.getCurrentPosition();/(void)0;/'
probe status_ignored src/cxa_demangle.cpp 's/\*Status = InternalStatus;/*Status = 0;/'
probe buffer_always_fresh src/cxa_demangle.cpp 's/OutputBuffer O(Buf, N);/OutputBuffer O(nullptr, N);/'
probe template_args_sep src/demangle/ItaniumDemangle.h 's/OB += ", ";/OB += ",";/'
probe pointer_suffix src/demangle/ItaniumDemangle.h 's/OB += "\*";/OB += "\&";/'

echo "cxa_demangle OK"
