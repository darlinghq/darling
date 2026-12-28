#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Guests whose dependencies dyld loads from a private root (our libSystem, our dylibs), and the ways it must refuse the host's.
# Needs run.sh's $OUT/test/launch and $OUT/test/dyld (run.sh calls this last). Env: OUT (build-macos/dyld/out). Prints "deps PASS".
set -euo pipefail
exec 3>&2 # the kill check reports here: mutation runs redirect stderr
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/dyld/out}"
T="$OUT/test"
D="$OUT/deps" # copies of signed files are removed first, everything else is overwritten
LS="$REPO/src/startup/mldr/macos/libsystem"
export MUSL="${MUSL:-$REPO/build-macos/musl}" # the C library sources build.sh compiles in (fetched once, pinned)
[ -x "$T/launch" ] && [ -x "$T/dyld" ] || { echo "FAIL: $T/launch and $T/dyld are missing; run run.sh"; exit 2; }
HOSTLIB=/usr/lib/libgmalloc.dylib # a real dylib file on the host: the one a fall-through to the host would load
[ -e "$HOSTLIB" ] || { echo "FAIL: $HOSTLIB is missing, so the host-leak negatives would prove nothing"; exit 2; }
limit() { perl -e 'alarm 20; exec @ARGV' -- "$@"; }
mkdir -p "$D/ls" "$D/tbd" "$D/n" "$D/root/usr/lib" "$D/root/app/lib" "$D/root/app/libs" "$D/root/opt/d" "$D/emptyroot"
SB=/nonexistent; DC="$(cd "$D" && pwd -P)"; R="$(cd "$D/root" && pwd -P)"; RC="$D/rootc"; EMPTY="$(cd "$D/emptyroot" && pwd -P)"

# --- build: the private libSystem, four dylibs, a chain guest, hello, and guests with one extra dependency each
"$LS/build.sh" "$LS" "$D/ls"
rm -f "$R/usr/lib/libSystem.B.dylib"; cp "$D/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
cp "$LS/libSystem.tbd" "$D/tbd/libSystem.tbd"
LCF=(-arch arm64 -O1 -fno-stack-protector -ffreestanding -fno-builtin -nostdlib)
GLD=(-Wl,-e,_main -Wl,-no_fixup_chains -Wl,-bind_at_load -L"$D/tbd" -lSystem)
dylib() { # out install_name fn val dep_or_empty [dep dylib path]
	local out="$1" name="$2" fn="$3" val="$4" dep="${5:-}" deplib="${6:-}" defs=(-DFN="$3" -DVAL="$4")
	[ -z "$dep" ] || defs+=(-DDEP="$dep")
	clang "${LCF[@]}" -dynamiclib -Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache -Wl,-bind_at_load -install_name "$name" "${defs[@]}" -L"$D/tbd" -lSystem \
		"$HERE/deps_lib.c" $deplib -o "$out"
	codesign -s - -f "$out" 2> /dev/null
}
dylib "$R/app/lib/libB.dylib" @loader_path/libB.dylib b_val 40
dylib "$R/app/lib/libA.dylib" @rpath/libA.dylib a_val 2 b_val "$R/app/lib/libB.dylib"
dylib "$R/app/libs/libC.dylib" @executable_path/libs/libC.dylib c_val 100
dylib "$R/opt/d/libD.dylib" /opt/d/libD.dylib d_val 1000
clang "${LCF[@]}" "${GLD[@]}" -Wl,-rpath,@executable_path/lib "$HERE/deps_chain.c" "$R/app/lib/libA.dylib" "$R/app/libs/libC.dylib" "$R/opt/d/libD.dylib" -o "$R/app/chain"
clang "${LCF[@]}" "${GLD[@]}" "$REPO/tests/mldr/macos/libsystem_hello.c" -o "$R/app/hello"
codesign -s - -f "$R/app/chain" "$R/app/hello" 2> /dev/null
dylib "$D/ctl.dylib" /ctl.dylib ctl_val 1
# guest shapes: default linking (chained fixups), lazy binding (needs dyld_stub_binder), a static initializer
HELLO="$REPO/tests/mldr/macos/libsystem_hello.c"
clang "${LCF[@]}" -Wl,-e,_main -L"$D/tbd" -lSystem "$HELLO" -o "$R/app/hello_chained"
clang "${LCF[@]}" -Wl,-e,_main -Wl,-no_fixup_chains -L"$D/tbd" -lSystem "$HELLO" -o "$R/app/hello_lazy"
clang "${LCF[@]}" "${GLD[@]}" "$HERE/deps_ctor.c" -o "$R/app/ctor"
codesign -s - -f "$R/app/hello_chained" "$R/app/hello_lazy" "$R/app/ctor" 2> /dev/null

DOTS=""; for _ in $(seq $(($(printf %s "$R" | tr -cd / | wc -c) + 2))); do DOTS="$DOTS../"; done # climbs past the filesystem root
# name|install name of the one extra dependency of the hello guest named neg_<name>
NEGS="libz|/usr/lib/libz.1.dylib
objc|/usr/lib/libobjc.A.dylib
host|$HOSTLIB
hostkern|/usr/lib/system/libsystem_kernel.dylib
symlink|/usr/lib/libescape.dylib
dotdot|/usr/lib/${DOTS}usr/lib/libgmalloc.dylib
dotdot_in|/usr/lib/../lib/libgmalloc.dylib
execpath|@executable_path/${DOTS}usr/lib/libgmalloc.dylib
execpath_in|@executable_path/../usr/lib/libgmalloc.dylib
leaf|libgmalloc.dylib
dotleaf|./libgmalloc.dylib"
while IFS='|' read -r n inst; do
	cat > "$D/n/$n.tbd" <<TBD
--- !tapi-tbd
tbd-version:     4
targets:         [ arm64-macos ]
install-name:    '$inst'
current-version: 1
exports:
  - targets:         [ arm64-macos ]
    symbols:         [ _ctl_val ]
...
TBD
	clang "${LCF[@]}" "${GLD[@]}" -Wl,-needed_library,"$D/n/$n.tbd" "$REPO/tests/mldr/macos/libsystem_hello.c" -o "$R/app/neg_$n"
	codesign -s - -f "$R/app/neg_$n" 2> /dev/null
	otool -L "$R/app/neg_$n" | grep -qF -e "$inst (" || { echo "FAIL: neg_$n does not record $inst"; otool -L "$R/app/neg_$n"; exit 1; }
done <<< "$NEGS"
# a root with the same guests plus our stand-in dylib in every place the negatives point at: the same guests must then load
rm -rf "$RC"; cp -R "$R/." "$RC/"
RC="$(cd "$RC" && pwd -P)"
mkdir -p "$RC/usr/lib/system"
for f in usr/lib/libz.1.dylib usr/lib/libobjc.A.dylib usr/lib/libgmalloc.dylib usr/lib/libescape.dylib usr/lib/system/libsystem_kernel.dylib; do
	cp "$D/ctl.dylib" "$RC/$f"
done
echo "ok: built the private root ($(find "$R" -type f | wc -l | tr -d ' ') files) and its control root"

# --- run helpers: XENV holds NAME=value pairs for the launcher's environment; CWD is the launcher's directory
XENV=(DEPS_TEST=1); CWD=/
go() { # root prog args...: rc, $D/out, $D/err
	local root="$1" prog="$2"; shift 2; rc=0
	(cd "$CWD" && limit env "${XENV[@]}" "$T/launch" --root "$root" "$T/dyld" "$prog" "$@") > "$D/out" 2> "$D/err" || rc=$?
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict" >&3; exit 6; }
}
die() { echo "FAIL: $*"; echo "--- rc=$rc"; echo "--- stdout"; cat "$D/out"; echo "--- stderr"; cat "$D/err"; exit 1; }
want_hello() { [ "$rc" = "$1" ] && [ "$(cat "$D/out")" = "hello from the guest" ] || die "$2: want rc $1 and the greeting"; }
# a refused load: dyld's own message, a failing status and no program output. "image not found" with nothing opened (no "Did find" list)
# means dyld never touched the place; $3 = outside accepts the open-then-refuse message instead
want_refused() { # name, dependency named in the message, [outside]
	local reason="Reason: image not found"
	[ "${3:-}" = outside ] && reason="resolves outside DYLD_ROOT_PATH"
	[ "$rc" != 0 ] && [ ! -s "$D/out" ] && grep -qF "dyld: Library not loaded: $2" "$D/err" && grep -qF "$reason" "$D/err" || die "$1: want dyld's refusal naming $2 ($reason)"
	loaded | grep -qv -e "^$DC/" -e "^$SB/" && die "$1: dyld loaded an image from outside the test roots"
	return 0
}
loaded() { sed -n 's/^dyld: loaded: <[0-9A-F-]*> //p' "$D/err"; }

echo "== dependencies come from the private root"
XENV=(DEPS_TEST=1); go "$R" "$R/app/hello" 0 7; want_hello 7 "hello through the private libSystem"
go "$R" "$R/app/hello"; want_hello 0 "hello status 0"
echo "ok: hello depends on /usr/lib/libSystem.B.dylib, dyld maps it from the root, binds it, and the guest exits 0 and 7"
XENV=(GUEST_DYLD_PRINT_LIBRARIES=1); go "$R" "$R/app/hello"; want_hello 0 "print libraries"
[ "$(loaded | sort)" = "$(printf '%s\n' "$R/app/hello" "$R/usr/lib/libSystem.B.dylib" | sort)" ] || die "dyld loaded something other than the guest and the root's libSystem"
echo "ok: the loaded images are the guest and $R/usr/lib/libSystem.B.dylib, nothing else"
XENV=(GUEST_DYLD_PRINT_LIBRARIES=1); go "$R" "$R/app/chain"
[ "$rc" = 0 ] && [ "$(cat "$D/out")" = "chain ok" ] || die "chain guest"
[ "$(loaded | sed "s#^$R/##" | sort | tr '\n' ' ')" = "app/chain app/lib/libA.dylib app/lib/libB.dylib app/libs/libC.dylib opt/d/libD.dylib usr/lib/libSystem.B.dylib " ] || die "chain guest loaded the wrong set"
echo "ok: a chain guest -> libA (@rpath) -> libB (@loader_path), libC (@executable_path), libD (absolute name /opt/d, mapped into the root), all from the root"

echo "== guest shapes"
XENV=(DEPS_TEST=1); go "$R" "$R/app/hello_chained" 0 5; want_hello 5 "chained fixups"
echo "ok: a guest linked with chained fixups (the linker's default) binds and runs"
go "$R" "$R/app/hello_lazy" 0 5; want_hello 5 "lazy binding"
echo "ok: a guest with lazy stubs binds through dyld_stub_binder and runs (lazy.sh covers it in depth)"
go "$R" "$R/app/ctor"
[ "$rc" = 0 ] && [ "$(cat "$D/out")" = "$(printf 'ctor\nmain')" ] || die "static initializer"
echo "ok: a static initializer runs before main (libSystem registers its helpers; lazy.sh covers order and exit handlers)"

ln -sfn "$R" "$D/rootlink"
XENV=(GUEST_DYLD_PRINT_LIBRARIES=1); go "$D/rootlink" "$R/app/hello"; want_hello 0 "root through a symlink"
[ "$(loaded | sort)" = "$(printf '%s\n' "$R/app/hello" "$R/usr/lib/libSystem.B.dylib" | sort)" ] || die "a root named through a symlink loaded from another place"
echo "ok: a root named through a symlink is canonicalised by the launcher (dyld compares paths as strings)"

echo "== a dependency missing from the root fails loudly"
XENV=(GUEST_DYLD_PRINT_LIBRARIES=1)
go "$EMPTY" "$R/app/hello"; want_refused "empty root" /usr/lib/libSystem.B.dylib
echo "ok: a root without usr/lib/libSystem.B.dylib: dyld's own 'Library not loaded', status $rc"
for n in libz objc; do
	inst=$(grep "^$n|" <<< "$NEGS" | cut -d'|' -f2)
	go "$R" "$R/app/neg_$n"; want_refused "neg_$n" "$inst"
	go "$RC" "$RC/app/neg_$n"; want_hello 0 "control $n"
done
echo "ok: libz.1 and libobjc.A, absent from the root, are refused (the control root holding them runs the same guests)"

echo "== no way out of the root to a dylib that exists on the host"
case_neg() { # name, dependency as named in the message, control guest in the control root, "outside" if the path starts under the root and leaves it
	local n="$1" msg="$2" ctl="${3:-$1}"
	go "$R" "$R/app/neg_$n"; want_refused "neg_$n" "$msg" "${4:-}"
	go "$RC" "$RC/app/neg_$ctl"; want_hello 0 "control for $n"
	echo "ok: $n refused, and its control loads from the control root"
}
case_neg host "$HOSTLIB"
case_neg hostkern /usr/lib/system/libsystem_kernel.dylib
# a link inside a root to the host's dylib (a third root, so no copy ever writes through it)
RL="$D/rootl"; mkdir -p "$RL/usr/lib" "$RL/app"; RL="$(cd "$RL" && pwd -P)"
rm -f "$RL/usr/lib/libSystem.B.dylib"; cp "$R/usr/lib/libSystem.B.dylib" "$RL/usr/lib/"; rm -f "$RL/app/neg_symlink"; cp "$R/app/neg_symlink" "$RL/app/"
ln -sfn "$HOSTLIB" "$RL/usr/lib/libescape.dylib"
go "$RL" "$RL/app/neg_symlink"; want_refused "neg_symlink" /usr/lib/libescape.dylib outside
go "$RC" "$RC/app/neg_symlink"; want_hello 0 "control for symlink"
echo "ok: a symlink inside the root to the host's dylib is refused after open; the control root's regular file loads"
case_neg dotdot "/usr/lib/${DOTS}usr/lib/libgmalloc.dylib" dotdot_in outside
case_neg execpath "@executable_path/${DOTS}usr/lib/libgmalloc.dylib" execpath_in outside
# a root with a short name (the mapper limits install names to 127 bytes) and a sibling directory whose name starts with it
SB="${TMPDIR:-/tmp}/dpsr"; mkdir -p "$SB/usr/lib" "$SB/app" "${SB}x"; SB="$(cd "$SB" && pwd -P)"
cat > "$D/n/sibling.tbd" <<TBD
--- !tapi-tbd
tbd-version:     4
targets:         [ arm64-macos ]
install-name:    '${SB}x/lib.dylib'
current-version: 1
exports:
  - targets:         [ arm64-macos ]
    symbols:         [ _ctl_val ]
...
TBD
clang "${LCF[@]}" "${GLD[@]}" -Wl,-needed_library,"$D/n/sibling.tbd" "$REPO/tests/mldr/macos/libsystem_hello.c" -o "$SB/app/neg_sibling"
codesign -s - -f "$SB/app/neg_sibling" 2> /dev/null; rm -f "$SB/usr/lib/libSystem.B.dylib"; cp "$R/usr/lib/libSystem.B.dylib" "$SB/usr/lib/"; rm -f "${SB}x/lib.dylib"; cp "$D/ctl.dylib" "${SB}x/lib.dylib"
go "$SB" "$SB/app/neg_sibling"; want_refused "neg_sibling" "${SB}x/lib.dylib"
echo "ok: a file in a sibling directory whose name starts with the root's is refused (the match is on a path component)"
CWD=/usr/lib # the host file sits in the launcher's directory and in the fallback directories dyld searches by default
go "$R" "$R/app/neg_leaf"; want_refused "neg_leaf" libgmalloc.dylib
go "$R" "$R/app/neg_dotleaf"; want_refused "neg_dotleaf" ./libgmalloc.dylib
XENV=(GUEST_DYLD_PRINT_LIBRARIES=1 GUEST_DYLD_LIBRARY_PATH=/usr/lib GUEST_DYLD_FALLBACK_LIBRARY_PATH=/usr/lib)
go "$R" "$R/app/neg_leaf"; want_refused "neg_leaf with search paths" libgmalloc.dylib
XENV=(GUEST_DYLD_PRINT_LIBRARIES=1 GUEST_DYLD_FALLBACK_LIBRARY_PATH="$RC/usr/lib")
go "$RC" "$RC/app/neg_leaf"; want_hello 0 "leaf name through a fallback path inside the root"
echo "ok: leaf and ./ names are refused although the host file sits in the launcher's directory, also with DYLD_LIBRARY_PATH and DYLD_FALLBACK_LIBRARY_PATH on /usr/lib; a fallback path inside the root finds a leaf name"
CWD=/
XENV=(GUEST_DYLD_PRINT_LIBRARIES=1)

echo "== environment hygiene"
# the host's dyld applies DYLD_INSERT_LIBRARIES to the launcher itself, so it is left out here; dyld warns about an unknown DYLD_ name, which is the canary
XENV=(DYLD_DEPS_CANARY=1 DYLD_LIBRARY_PATH=/usr/lib DYLD_FALLBACK_LIBRARY_PATH=/usr/lib DYLD_ROOT_PATH=/ DYLD_IMAGE_SUFFIX=_x)
go "$R" "$R/app/hello"; want_hello 0 "host DYLD_*"
[ ! -s "$D/err" ] || die "the host's DYLD_* variables reached dyld"
XENV=(GUEST_DYLD_DEPS_CANARY=1); go "$R" "$R/app/hello"; want_hello 0 "canary"
grep -qF "dyld: warning, unknown environment variable: DYLD_DEPS_CANARY" "$D/err" || die "positive control: dyld did not see the guest's DYLD_ variable"
echo "ok: the launcher's own DYLD_* variables never reach the guest; a GUEST_DYLD_* one does (positive control)"
for v in GUEST_DYLD_ROOT_PATH GUEST_DYLD_PATHS_ROOT; do
	XENV=("$v=/"); go "$R" "$R/app/hello"
	[ "$rc" != 0 ] && grep -qF "the root is set only by --root" "$D/err" || die "$v accepted"
done
echo "ok: the guest environment cannot name another root"
XENV=(GUEST_DYLD_INSERT_LIBRARIES="$HOSTLIB" GUEST_DYLD_PRINT_LIBRARIES=1); go "$R" "$R/app/hello"; want_hello 0 "insert"
grep -q "^dyld: warning: could not load inserted library '$HOSTLIB'" "$D/err" && ! loaded | grep -q gmalloc || die "inserted host library not refused"
echo "ok: an inserted host library is refused (dyld warns, the guest still runs)"
XENV=(GUEST_DYLD_SHARED_REGION=private GUEST_DYLD_SHARED_CACHE_DIR=/var/db/dyld GUEST_DYLD_USE_CLOSURES=1 GUEST_DYLD_PRINT_LIBRARIES=1)
go "$R" "$R/app/hello"; want_hello 0 "cache and closure variables"
[ "$(loaded | wc -l | tr -d ' ')" = 2 ] || die "shared cache or closure variables changed the image set"
echo "ok: shared-cache and closure variables change nothing: two images, no cache"
CO="$D/co:lon"; mkdir -p "$CO/usr/lib" "$CO/app"; CO="$(cd "$CO" && pwd -P)" # a colon that only the canonical name has
rm -f "$CO/usr/lib/libSystem.B.dylib"; cp "$R/usr/lib/libSystem.B.dylib" "$CO/usr/lib/"; rm -f "$CO/app/neg_host"; cp "$R/app/neg_host" "$CO/app/"; ln -sfn "$CO" "$D/colink"
XENV=(GUEST_DYLD_PRINT_LIBRARIES=1); go "$D/colink" "$CO/app/neg_host"
[ "$rc" = 1 ] && [ ! -s "$D/out" ] && grep -qF "launcher: root contains a colon" "$D/err" && ! loaded | grep -q . || die "colon root: want the launcher's refusal"
echo "ok: a root that reaches a colon-named directory through a symlink is refused (dyld would have split it and dropped the root)"
for bad in / "$R:$R" "$D/nonexistent"; do
	rc=0; "$T/launch" --root "$bad" "$T/dyld" "$R/app/hello" > "$D/out" 2> "$D/err" || rc=$?
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict" >&3; exit 6; }
	[ "$rc" = 1 ] && [ ! -s "$D/out" ] && [ -s "$D/err" ] || die "launcher accepted root '$bad'"
done
echo "ok: the launcher refuses root / , a root list and a missing root"

echo "== no host dylib text in the process (lldb region listing)"
python3 -I "$HERE/deps_regions.py" --selftest
perl -e 'alarm 60; exec @ARGV' -- "$T/launch" --root "$R" "$T/dyld" "$R/app/chain" 40 > "$D/sleep.out" 2> "$D/sleep.err" &
CHILD=$!
trap 'kill "$CHILD" 2> /dev/null || true' EXIT
for _ in $(seq 1 100); do grep -q "chain ok" "$D/sleep.out" && break; sleep 0.1; done
grep -q "chain ok" "$D/sleep.out" || { echo "FAIL: the chain guest never printed"; cat "$D/sleep.err"; exit 2; }
lldb --batch -p "$CHILD" -o "command script import $HERE/deps_lldb.py" -o detach > "$D/lldb.out" 2> "$D/lldb.err" || true
kill "$CHILD" 2> /dev/null || true; wait "$CHILD" 2> /dev/null || true
grep -q "^RX " "$D/lldb.out" || { echo "FAIL: no region listing (lldb attach failed?)"; cat "$D/lldb.err"; exit 2; }
python3 -I "$HERE/deps_regions.py" "$D/lldb.out" "$T/launch" "$T/dyld" "$R/app/chain" "$R/usr/lib/libSystem.B.dylib" "$R/app/lib/libA.dylib" \
	"$R/app/lib/libB.dylib" "$R/app/libs/libC.dylib" "$R/opt/d/libD.dylib"
echo "deps PASS"
