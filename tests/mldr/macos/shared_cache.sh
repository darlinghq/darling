#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# A shared cache (shared_cache.sh) is never written to: fetch scripts only verify it, builds refuse it, suites do not build a
# missing dyld, and refresh_cache.sh is the one way in. Offline, on small repositories made here; all writes are in a mktemp
# directory. Prints "shared_cache OK". Needs an arm64 Mac (the scripts it runs require one).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
MLDR="$REPO/src/startup/mldr/macos"
T="$(mktemp -d "${TMPDIR:-/tmp}/shared_cache.XXXXXX")"
T="$(cd "$T" && pwd -P)"
cleanup() {
	case "$T" in /*/shared_cache.??????) chmod -R u+w "$T"; rm -rf -- "$T" ;; esac # only what mktemp made above
}
trap cleanup EXIT
fail() { echo "FAIL: $*" >&2; exit 1; }
# no network, no user or system git configuration, nothing inherited that would open a cache
export GIT_ALLOW_PROTOCOL=file GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1 GIT_TEMPLATE_DIR=
unset SHARED_CACHE_REFRESH FETCH_SH_LIB EXT MUSL

# snap DIR: names, modes, times and checksums of everything in it, .git included
snap() {
	(cd "$1" && find . -print0 | LC_ALL=C sort -z | xargs -0 stat -f '%N %Sp %Fm %z' &&
		find . -type f -print0 | LC_ALL=C sort -z | xargs -0 cksum)
}
# refused WHAT TEXT CMD...: CMD fails and says TEXT
refused() {
	local what="$1" text="$2"; shift 2
	if "$@" > "$W/out" 2>&1; then fail "$what was accepted"; fi
	grep -qF -e "$text" "$W/out" || { cat "$W/out" >&2; fail "$what: no \"$text\" in the message"; }
}
# verified WHAT TREE CMD...: CMD succeeds and TREE is byte for byte and time for time as before
verified() {
	local what="$1" tree="$2"; shift 2
	snap "$tree" > "$W/before"
	"$@" > "$W/out" 2>&1 || { cat "$W/out" >&2; fail "$what was refused"; }
	snap "$tree" > "$W/after"
	cmp -s "$W/before" "$W/after" || { diff "$W/before" "$W/after" >&2 || true; fail "$what changed the tree"; }
}
# untouched WHAT TREE TEXT CMD...: refused, and TREE unchanged
untouched() {
	local what="$1" tree="$2" text="$3"; shift 3
	snap "$tree" > "$W/before"
	refused "$what" "$text" "$@"
	snap "$tree" > "$W/after"
	cmp -s "$W/before" "$W/after" || fail "$what changed the tree"
}
commit() { git -C "$1" add -A && git -C "$1" -c user.name=t -c user.email=t@example.invalid commit -q -m t; }

# the source repository: the layout fetch.sh's libdispatch patterns cut from
mkdir -p "$T/src"
git -C "$T/src" init -q
for d in dispatch os private src; do mkdir "$T/src/$d"; echo "$d" > "$T/src/$d/f.h"; done
commit "$T/src"
PIN="$(git -C "$T/src" rev-parse HEAD)"
PATTERNS="/dispatch /os /private"
clone() { # DIR [sparse patterns...]
	local d="$1"; shift
	git clone -q --no-checkout "$T/src" "$d"
	[ "$#" = 0 ] || git -C "$d" sparse-checkout set --no-cone "$@"
	git -C "$d" checkout -q --detach "$PIN"
}
clone "$T/full"
clone "$T/sparse" $PATTERNS
clone "$T/narrow" /dispatch
checkout() { # DIR [sparse patterns...]: a copy of the clone with those patterns
	local from=full
	case "${2:-}${3:+ more}" in '') ;; '/dispatch') from=narrow ;; *) from=sparse ;; esac
	mkdir -p "$(dirname "$1")"
	cp -R "$T/$from" "$1"
}
mkcache() { C="$W/cache"; mkdir -p "$C"; : > "$C/.shared-cache"; } # this part's own shared tree
# a copy of the scripts with their real fetch.sh, and the pins replaced by the commits made here
R="$T/real"
mkdir -p "$R/src/startup/mldr/macos" "$R/tests/mldr/macos/probes/userland"
cp -R "$MLDR/." "$R/src/startup/mldr/macos/"
cp "$HERE/probes/userland/fetch.sh" "$R/tests/mldr/macos/probes/userland/"
RM="$R/src/startup/mldr/macos"
FETCH="$RM/dyld-port/fetch.sh"
MUSL_FETCH="$RM/libsystem/libc/fetch.sh"
USER_FETCH="$R/tests/mldr/macos/probes/userland/fetch.sh"
sed -i '' "s/^SHA=[0-9a-f]* /SHA=$PIN /" "$MUSL_FETCH"
sed -i '' "s/^\(fetch_at [a-z0-9]* darling-[a-z0-9]*\) [0-9a-f]\{40\}/\1 $PIN/" "$USER_FETCH"
# fetch_in EXT: dyld-port/fetch.sh's fetch_at for libdispatch, as fetch.sh calls it
fetch_in() { (FETCH_SH_LIB=1; . "$FETCH" "$1"; fetch_at libdispatch darling-libdispatch "$PIN" $PATTERNS); }

. "$RM/libsystem/libc/shared_cache.sh"
# stub_tree: SM and S become a copy of the scripts in which a build.sh or fetch.sh can be replaced by one that records that it ran
stub_tree() {
	S="$W/tree"; SM="$S/src/startup/mldr/macos"
	mkdir -p "$S/src/startup/mldr/emu/fex" "$S/tests/mldr/macos"
	cp -R "$MLDR" "$SM"
	cp -R "$REPO/src/startup/mldr/emu/fex/macos" "$S/src/startup/mldr/emu/fex/macos"
	cp "$HERE"/*.sh "$S/tests/mldr/macos/"
	mkdir -p "$S/src/startup/mldr/emu/ppc/macos" "$S/tests/mldr/macos/probes/toolchain"
	cp "$REPO/src/startup/mldr/emu/ppc/macos/run.sh" "$S/src/startup/mldr/emu/ppc/macos/"
	cp "$HERE/probes/toolchain/run.sh" "$S/tests/mldr/macos/probes/toolchain/"
}
stub() { printf '#!/bin/bash\necho "$0 $*" >> "%s/called"\nexit 9\n' "$W" > "$1"; }

part_paths() {
echo "== which trees are shared"
mkcache; mkdir -p "$C/ext/deep" "$O/x"
ln -s "$C/ext" "$O/link"
ln -s ../../cache/ext/deep "$O/x/rel"
ln -s "$C/not-there" "$O/dangling"
for p in "$C" "$C/ext" "$C/ext/deep" "$C/new/er" "$O/link" "$O/link/new" "$O/x/rel" "$O/x/rel/.." "$O/dangling/new"; do
	[ "$(shared_root "$p")" = "$C" ] || fail "$p is not seen as inside the cache"
done
(cd "$C/ext" && [ "$(shared_root new)" = "$C" ]) || fail "a relative path inside the cache is not seen"
for p in "$O" "$O/x/new" "$O/link/../../own"; do
	if shared_root "$p" > /dev/null; then fail "$p is seen as shared"; fi
done
ln -s loop "$O/loop"
shared_root "$O/loop/x" > /dev/null || fail "a symlink loop is not treated as shared"
echo "  ok: marker in the directory, in a parent, through symlinks, for paths that do not exist"
}

part_dyld() {
echo "== dyld-port/fetch.sh on a shared tree"
mkcache; E="$C/ext"
ln -s "$C/not-there" "$O/dangling"
checkout "$E/libdispatch" $PATTERNS
: > "$E/.shared-cache"
touch -t 200001010000 "$E/libdispatch/os/f.h" # a stale time in the index, which git would like to write back
verified "a complete tree, marker in EXT" "$E" fetch_in "$E"
rm "$E/.shared-cache"
verified "a complete tree, marker in a parent" "$C" fetch_in "$E"
ln -s "$E" "$O/ext"
verified "a complete tree through a symlink" "$C" fetch_in "$O/ext"
mkdir "$O/mixed"; ln -s "$E/libdispatch" "$O/mixed/libdispatch"
verified "a shared source linked into an unshared EXT" "$C" fetch_in "$O/mixed"

checkout "$C/full/libdispatch"
verified "a full checkout" "$C" fetch_in "$C/full"

checkout "$C/narrow/libdispatch" /dispatch
untouched "narrower sparse patterns" "$C" "nothing was changed" fetch_in "$C/narrow"
grep -qF "shared cache" "$W/out" || fail "the refusal does not say shared cache"
mkdir "$C/none"
untouched "a missing source" "$C" "is missing" fetch_in "$C/none"
checkout "$C/other/libdispatch" $PATTERNS
echo more > "$C/other/libdispatch/os/g.h"; commit "$C/other/libdispatch"
untouched "another commit" "$C" "not at $PIN" fetch_in "$C/other"
checkout "$C/hole/libdispatch" $PATTERNS
rm "$C/hole/libdispatch/private/f.h"
untouched "a deleted file" "$C" "does not hold private/f.h" fetch_in "$C/hole"
shared_verify "$C/ext/libdispatch" "$PIN" $PATTERNS || fail "a complete tree was refused"
if shared_verify "$C/ext/libdispatch" "$PIN" /no-such-file 2> /dev/null; then fail "patterns that name no file were accepted"; fi
checkout "$C/index/libdispatch" $PATTERNS
git -C "$C/index/libdispatch" rm -q --cached os/f.h
untouched "a changed index" "$C" "differs from" fetch_in "$C/index"
# the script as a whole, with its real pins: nothing is created, neither in an empty EXT nor for one that does not exist
untouched "fetch.sh on an empty shared EXT" "$C" "nothing was changed" /bin/bash "$FETCH" "$C/none"
untouched "fetch.sh on a shared EXT that does not exist" "$C" "nothing was changed" /bin/bash "$FETCH" "$C/absent/ext"
untouched "fetch.sh through a symlink to a path that does not exist" "$C" "nothing was changed" /bin/bash "$FETCH" "$O/dangling"
echo "  ok: complete trees pass without a changed byte or time; incomplete ones are refused and left alone"

# the same narrow checkout, unmarked, is widened as before; refresh_cache.sh's variable opens exactly the directory it names
checkout "$O/narrow/libdispatch" /dispatch
fetch_in "$O/narrow" > /dev/null
[ -f "$O/narrow/libdispatch/os/f.h" ] || fail "an unshared sparse checkout was not widened"
SHARED_CACHE_REFRESH="$C/other" untouched "a refresh of some other directory" "$C" "nothing was changed" fetch_in "$C/narrow"
: > "$C/narrow/.shared-cache"
SHARED_CACHE_REFRESH="$C" untouched "a marker below the refreshed directory" "$C" "nothing was changed" fetch_in "$C/narrow"
rm "$C/narrow/.shared-cache"
SHARED_CACHE_REFRESH="$C" fetch_in "$C/narrow" > /dev/null
[ -f "$C/narrow/libdispatch/os/f.h" ] || fail "the refreshed directory was not written to"
echo "  ok: unshared trees behave as before, the refresh variable opens only its own directory"
}

part_others() {
echo "== musl and userland fetch scripts"
mkcache
checkout "$C/musl"
touch -t 200001010000 "$C/musl/os/f.h"
verified "shared musl" "$C" /bin/bash "$MUSL_FETCH" "$C/musl"
: > "$C/musl/.shared-cache"
verified "shared musl with the marker inside it" "$C" /bin/bash "$MUSL_FETCH" "$C/musl"
echo changed > "$C/musl/os/f.h"
untouched "changed shared musl" "$C" "has local changes" /bin/bash "$MUSL_FETCH" "$C/musl"
untouched "missing shared musl" "$C" "is missing" /bin/bash "$MUSL_FETCH" "$C/no-musl/musl"

for n in objc4 corefoundation libdispatch; do checkout "$C/user/$n"; done
verified "shared userland sources" "$C" /bin/bash "$USER_FETCH" "$C/user"
rm "$C/user/corefoundation/src/f.h"
untouched "incomplete userland sources" "$C" "does not hold src/f.h" /bin/bash "$USER_FETCH" "$C/user"
checkout "$C/user2/objc4"; checkout "$C/user2/corefoundation"; checkout "$C/user2/libdispatch" $PATTERNS
untouched "a sparse userland source" "$C" "libdispatch does not hold src/f.h" /bin/bash "$USER_FETCH" "$C/user2"

untouched "userland sources for a shared EXT that does not exist" "$C" "is missing" /bin/bash "$USER_FETCH" "$C/no-user/ext"
! grep -qF macos/refresh_cache.sh "$W/out" || fail "the userland refusal points to refresh_cache.sh, which does not update those sources"
mkdir "$W/bin"
printf '#!/bin/bash\n[ "${GIT_NO_LAZY_FETCH:-}" = 1 ] || echo "$*" >> "%s/lazy"\nexec "%s" "$@"\n' "$W" "$(command -v git)" > "$W/bin/git"
chmod +x "$W/bin/git"
checkout "$C/lazy/musl"
PATH="$W/bin:$PATH" /bin/bash "$MUSL_FETCH" "$C/lazy/musl" > "$W/out" 2>&1 || fail "shared musl under the git wrapper"
[ ! -e "$W/lazy" ] || fail "verification ran git that may fetch: $(head -1 "$W/lazy")"
echo "  ok: both verify a shared tree and refuse an incomplete one"
}

part_suites() {
echo "== suites without a prebuilt dyld"
mkcache; stub_tree
find "$S" \( -name build.sh -o -name fetch.sh \) > "$W/scripts"
while IFS= read -r f; do stub "$f"; done < "$W/scripts"
SUITES="libdispatch_run libsystem_dispatch_syms3 libsystem_helpers libsystem_m2 libsystem_mach_ext libsystem_qos libsystem_thr_mach
	libsystem_zone mach_m3 mach_m4 mach_m6 run"
users="$(cd "$HERE" && grep -l -E '^[^#]*need_dyld "' ./*.sh | grep -v -e need_dyld -e shared_cache | sed 's#^\./##; s#\.sh$##' | LC_ALL=C sort | tr '\n' ' ')"
[ "$users" = "$(printf '%s\n' $SUITES | LC_ALL=C sort | tr '\n' ' ')" ] || fail "suites that use a prebuilt dyld: $users"
for s in $SUITES; do
	rc=0
	OUT="$W/out-of-$s" EXT="$C/ext" PREBUILT_DYLD_DIR="$O/nodyld" \
		/bin/bash "$S/tests/mldr/macos/$s.sh" > "$W/out" 2>&1 || rc=$?
	[ ! -e "$W/called" ] || fail "$s ran $(cat "$W/called")"
	[ "$rc" = 2 ] && grep -qF "no prebuilt guest dyld at $O/nodyld/dyld" "$W/out" || { cat "$W/out" >&2; fail "$s did not refuse (status $rc)"; }
done
[ ! -e "$O/nodyld" ] || fail "a suite created the dyld directory"
[ ! -e "$W/out-of-run" ] || fail "run.sh made its output directory before refusing"
mkdir "$O/dyld"; : > "$O/dyld/dyld"; chmod 644 "$O/dyld/dyld"
(. "$HERE/need_dyld.sh"; need_dyld "$O/dyld") || fail "need_dyld refused a dyld that is there"
echo "  ok: the 11 suites and run.sh exit 2 and run neither build.sh nor fetch.sh"
# with a dyld there, an output directory in the cache is refused before the first write
for s in libsystem_qos libdispatch_run libsystem_mach_ext mach_m6 run; do
	untouched "$s with OUT in a shared tree" "$C" "in the shared cache" env OUT="$C/out-$s" PREBUILT_DYLD_DIR="$O/dyld" \
		/bin/bash "$S/tests/mldr/macos/$s.sh"
done
[ ! -e "$W/called" ] || fail "a suite with a shared OUT ran $(cat "$W/called")"
echo "  ok: suites refuse a shared OUT"
}

part_builds() {
echo "== builds refuse an output directory in a shared tree"
mkcache; stub_tree; ln -s "$C" "$O/link"
while IFS= read -r f; do stub "$f"; done < <(find "$S" -name fetch.sh)
mkdir -p "$O/ls/tbd" "$O/hdr/libcxx/include" "$O/hdr/libcxxabi/include"
for b in dyld-port libcxx libcxxabi libdispatch; do
	untouched "$b/build.sh into a shared tree" "$C" "in the shared cache" env OUT="$C/out-$b" EXT="$O" CXX_EXT="$O/hdr" \
		LS_OUT="$O/ls" /bin/bash "$SM/$b/build.sh"
done
untouched "libsystem/build.sh into a shared tree" "$C" "in the shared cache" /bin/bash "$SM/libsystem/build.sh" "$SM/libsystem" "$O/link/out"
untouched "dyld-port/run.sh with SKIP_BUILD=1 into a shared tree" "$C" "in the shared cache" env OUT="$C/out-run" SKIP_BUILD=1 \
	/bin/bash "$SM/dyld-port/run.sh"
mkdir -p "$C/dtest" "$O/drun"; ln -s "$C/dtest" "$O/drun/test"
untouched "dyld-port/run.sh with its test directory linked into a shared tree" "$C" "in the shared cache" env OUT="$O/drun" \
	SKIP_BUILD=1 /bin/bash "$SM/dyld-port/run.sh"
untouched "fex/macos/run.sh fetching into a shared tree" "$C" "in the shared cache" env OUT="$C/out-fex" \
	/bin/bash "$S/src/startup/mldr/emu/fex/macos/run.sh"
[ ! -e "$W/called" ] || fail "a refused build ran $(cat "$W/called")"
mkdir -p "$C/dbuild" "$O/dout"; ln -s "$C/dbuild" "$O/dout/dyld-build"
untouched "dyld-port/build.sh with dyld-build linked into a shared tree" "$C" "in the shared cache" env OUT="$O/dout" EXT="$O" \
	/bin/bash "$SM/dyld-port/build.sh"
untouched "machsrv/build.sh into a shared tree" "$C" "in the shared cache" /bin/bash "$SM/machsrv/build.sh" "$SM/machsrv" "$C/out-ms"
untouched "emu/ppc run.sh into a shared tree" "$C" "in the shared cache" env OUT="$C/out-ppc" DOLPHIN_PPC_SRC="$O/none" \
	/bin/bash "$S/src/startup/mldr/emu/ppc/macos/run.sh"
untouched "the toolchain probe into a shared tree" "$C" "in the shared cache" env OUT="$C/out-tc" \
	/bin/bash "$S/tests/mldr/macos/probes/toolchain/run.sh"
mkdir -p "$O/fex/fex-src"; echo stamp > "$O/fex/fex-src/.fetched" # fetched already: the refusal must not depend on fetching
untouched "fex run.sh with HOST_OUT in a shared tree" "$C" "in the shared cache" env OUT="$O/fex" HOST_OUT="$C/out-host" \
	/bin/bash "$S/src/startup/mldr/emu/fex/macos/run.sh"
untouched "fex run.sh with FEX_PATCHED_SRC in a shared tree" "$C" "in the shared cache" env OUT="$O/fex" \
	FEX_PATCHED_SRC="$C/patched" /bin/bash "$S/src/startup/mldr/emu/fex/macos/run.sh"
[ ! -e "$W/called" ] || fail "a refused script ran $(cat "$W/called")"
mkdir "$O/fex2"; ln -s "$C/fex-src-new" "$O/fex2/fex-src"
untouched "fex run.sh fetching through a link into a shared tree" "$C" "in the shared cache" env OUT="$O/fex2" \
	/bin/bash "$S/src/startup/mldr/emu/fex/macos/run.sh"
untouched "build_libc.sh into a shared tree" "$C" "in the shared cache" /bin/bash "$SM/libsystem/libc/build_libc.sh" "$O" "$C/out-libc"
mkdir "$O/fex4"; mkdir "$C/fexbuild"; ln -s "$C/fexbuild" "$O/fex4/build"
untouched "fex run.sh with its build directory linked into a shared tree" "$C" "in the shared cache" env OUT="$O/fex4" \
	/bin/bash "$S/src/startup/mldr/emu/fex/macos/run.sh"
echo "  ok: the builds and the run.sh that would write there"
# a fetched FEX tree reached through a link: run.sh patches a copy of its files, never a copy of the link
F="$C/fexsrc"; FR="$S/src/startup/mldr/emu/fex/macos"
mkdir -p "$F/src" "$O/fex3" "$O/patches" "$W/bin"; git -C "$F" init -q; echo old > "$F/src/a.c"; commit "$F"
fpin="$(git -C "$F" rev-parse HEAD)"
sed -i '' "s/^PIN=[0-9a-f]* /PIN=$fpin /" "$FR/run.sh"
echo "$fpin $(shasum -a 256 "$FR/fetch.sh" | cut -d' ' -f1)" > "$F/.fetched"
ln -s "$F" "$O/fex3/fex-src"
printf -- '--- a/src/a.c\n+++ b/src/a.c\n@@ -1 +1 @@\n-old\n+new\n' > "$O/patches/0001-t.patch"
printf '#!/bin/bash\nexit 7\n' > "$W/bin/cmake"; printf '#!/bin/bash\nexit 0\n' > "$W/bin/ninja"; chmod +x "$W/bin/cmake" "$W/bin/ninja"
snap "$C" > "$W/before"
rc=0; PATH="$W/bin:$PATH" OUT="$O/fex3" FEX_PATCH_DIR="$O/patches" /bin/bash "$FR/run.sh" > "$W/out" 2>&1 || rc=$?
snap "$C" > "$W/after"
cmp -s "$W/before" "$W/after" || fail "fex run.sh changed the shared source tree"
P="$O/fex3/fex-src-patched"
[ ! -L "$P" ] && [ -w "$P/src/a.c" ] && [ "$(cat "$P/src/a.c")" = new ] || { cat "$W/out" >&2; fail "fex run.sh did not patch its own copy (status $rc)"; }
echo "  ok: fex run.sh patches its own copy of a linked source tree"
# libdispatch/build.sh writes where mkdir put OUT, also with ".." after a symlink (the build itself then fails: no sources)
mkdir -p "$O/deep/d" "$O/ld/libdispatch/src" "$O/ld-out"; ln -s "$O/deep/d" "$O/lk" # ld-out: where cd without -P would go
: > "$O/ls/libSystem.B.dylib"; : > "$O/ls/tbd/libSystem.tbd"
HAVE_MACH=0 OUT="$O/lk/../ld-out" EXT="$O/ld" CXX_EXT="$O/hdr" LS_OUT="$O/ls" /bin/bash "$SM/libdispatch/build.sh" > "$W/out" 2>&1 || true
[ -d "$O/deep/ld-out/libdispatch-build" ] && [ -z "$(ls -A "$O/ld-out")" ] || { cat "$W/out" >&2; fail "libdispatch/build.sh wrote beside the directory it made"; }
}

part_copies() {
echo "== copies of a read-only tree can be changed and removed"
mkcache; stub_tree
printf 'exit 0\n' > "$SM/dyld-port/fetch.sh"
rm "$SM"/dyld-port/patches/*.patch
printf -- '--- a/src/a.c\n+++ b/src/a.c\n@@ -1 +1 @@\n-old\n+new\n' > "$SM/dyld-port/patches/0001-t.patch"
echo 'raise SystemExit(7)' > "$SM/dyld-port/sysroot.py" # the build stops here, after the copy and the patches
mkdir -p "$C/ro/dyld/src"; echo old > "$C/ro/dyld/src/a.c"
mkdir "$O/ro-link"; ln -s "$C/ro/dyld" "$O/ro-link/dyld"
chmod -R a-w "$C/ro"
for ext in "$C/ro" "$C/ro" "$O/ro-link"; do # twice from one EXT: the second run removes the first copy
	snap "$C/ro" > "$W/before"
	rc=0; EXT="$ext" OUT="$O/dyld-out" /bin/bash "$SM/dyld-port/build.sh" > "$W/out" 2>&1 || rc=$?
	[ "$rc" = 7 ] || { cat "$W/out" >&2; fail "build.sh stopped with status $rc before the planned stop"; }
	snap "$C/ro" > "$W/after"
	cmp -s "$W/before" "$W/after" || fail "build.sh changed its read-only EXT"
	D="$O/dyld-out/dyld-build/src"
	[ ! -L "$D" ] && [ -w "$D" ] && [ -w "$D/src" ] && [ -w "$D/src/a.c" ] && [ "$(cat "$D/src/a.c")" = new ] ||
		fail "the copy from $ext is not a patched, writable tree"
done
rm -rf -- "$O/dyld-out"
# build_libc.sh copies the musl files it patches: a second run must be able to replace those copies
M="$O/musl"; mkdir -p "$M/tools" "$M/arch/aarch64/bits" "$M/include" "$M/src"
: > "$M/tools/mkalltypes.sed"; : > "$M/arch/aarch64/bits/alltypes.h.in"; : > "$M/include/alltypes.h.in"
echo old > "$M/src/a.c"; chmod -R a-w "$M"
rm "$SM"/libsystem/libc/patches/*.patch
cp "$SM/dyld-port/patches/0001-t.patch" "$SM/libsystem/libc/patches/"
: > "$SM/libsystem/libc/musl-files.txt"
for run in 1 2; do
	/bin/bash "$SM/libsystem/libc/build_libc.sh" "$M" "$O/libc-out" > "$W/out" 2>&1 || true # no real sources to finish with
	P="$O/libc-out/libc/gen/patched/src/a.c"
	[ -w "$P" ] && [ "$(cat "$P")" = new ] && ! grep -q 'Permission denied' "$W/out" ||
		{ cat "$W/out" >&2; fail "run $run of build_libc.sh over a read-only musl"; }
done
echo "  ok: dyld-port/build.sh and build_libc.sh"
mkdir -p "$C/pre" "$O/suite-tm"; echo dyld > "$C/pre/dyld"; chmod 555 "$C/pre/dyld"
for run in 1 2; do
	(. "$HERE/need_dyld.sh"; need_dyld "$C/pre"; copy_dyld "$O/suite-tm/dyld") > "$W/out" 2>&1 && [ -w "$O/suite-tm/dyld" ] ||
		{ cat "$W/out" >&2; fail "copy $run of a 0555 dyld"; }
	chmod 555 "$O/suite-tm/dyld" # as a plain cp of an earlier run left it: the next copy must replace it
done
# copy_tree into what an earlier copy left read-only, and never into a shared tree
mkdir -p "$O/ct-src/d" "$C/ct-dst/d"; echo new > "$O/ct-src/d/f"; echo old > "$C/ct-dst/d/f"; chmod -R a-w "$O/ct-src" "$C/ct-dst"
for run in 1 2; do
	/bin/bash -c '. "$1"; copy_tree "$2" "$3"' _ "$SM/libsystem/libc/shared_cache.sh" "$O/ct-src" "$O/ct-own" > "$W/out" 2>&1 &&
		[ -w "$O/ct-own/d/f" ] || { cat "$W/out" >&2; fail "copy_tree run $run"; }
	chmod -R a-w "$O/ct-own"
done
ln -s "$C/ct-dst" "$O/ct-link"
for dst in "$C/ct-dst" "$O/ct-link"; do
	untouched "copy_tree into $dst" "$C" "in the shared cache" /bin/bash -c '. "$1"; copy_tree "$2" "$3"' _ "$SM/libsystem/libc/shared_cache.sh" "$O/ct-src" "$dst"
done
# Every copy a script takes from EXT, CXX_EXT, MUSL, a variable cut from them or a prebuilt dyld must be copy_tree, copy_file
# or copy_dyld. Exempt: shared_cache.sh, which defines the first two with cp, and this test. Not seen: ln -s into EXT (only
# read, by builds with SKIP_FETCH=1), and a copy from a variable that is not named here.
raw='(^|[^-_./A-Za-z0-9])(cp|rsync|ditto)[[:space:]].*(\$[{]?(EXT|CXX_EXT|MUSL|DYLD_OUT|PREBUILT_DYLD_DIR|ABI|UNW|PLAT|LIBCXX|LIBCXXABI|LD|X|P)[}]?([^A-Za-z0-9_]|$)|\$M/\$rel"|/dyld("|[[:space:]]|$))'
for line in 'cp -R "$EXT/a/." "$d"' '	x; cp "${MUSL}/$f" "$d"' 'cp "$M/$rel" "$P/$rel"' 'cp "$OUT/dyld" "$T/dyld"'; do
	printf '%s\n' "$line" | grep -qE -e "$raw" || fail "the copy check misses: $line"
done
found="$(cd "$REPO" && grep -rnE --include='*.sh' -e "$raw" src/startup/mldr tests/mldr |
	grep -v -e '/libsystem/libc/shared_cache\.sh:' -e '^tests/mldr/macos/shared_cache\.sh:' -e ':[0-9]*:[[:space:]]*#' || true)"
[ -z "$found" ] || fail "copies that do not go through copy_tree, copy_file or copy_dyld: $found"
echo "  ok: a 0555 dyld is copied twice, and no script copies from a source tree or dyld by itself"
}

part_refresh() {
echo "== refresh_cache.sh"
stub_tree; mkdir "$O/dyld"; : > "$O/dyld/dyld"
RS="$SM/refresh_cache.sh"
for f in "$SM/dyld-port/fetch.sh" "$SM/libsystem/libc/fetch.sh"; do
	cat > "$f" <<STUB
#!/bin/bash
. "$SM/libsystem/libc/shared_cache.sh"
! shared_root "\$1" > /dev/null || exit 8 # refresh must have opened the cache
mkdir -p "\$1" && : > "\$1/fetched"
[ -z "\${STUB_SIGNAL:-}" ] || kill -\$STUB_SIGNAL \$PPID
[ -z "\${STUB_DIES:-}" ] || kill -\$STUB_SIGNAL \$\$
exit \${STUB_STATUS:-0}
STUB
	chmod +x "$f"
done
K="$O/kc"; mkdir -p "$K/dyld-ext/x"; echo 1 > "$K/dyld-ext/x/f"; ln -s "$O/dyld/dyld" "$K/out-link"
refused "refresh without a directory" "usage:" /bin/bash "$RS"
untouched "refresh without the marker" "$K" "has no .shared-cache marker" /bin/bash "$RS" "$K"
: > "$O/kc/dyld-ext/x/.shared-cache"
mkdir -p "$O/outer/inner/dyld-ext"; : > "$O/outer/.shared-cache"
refused "refresh with the marker only in a parent" "has no .shared-cache marker" /bin/bash "$RS" "$O/outer/inner"
rm "$K/dyld-ext/x/.shared-cache"
# The guards, with a chmod that only records: a guard that is missing must not change anything outside this test
mkdir -p "$W/nochmod" "$O/fake/home/u" "$O/fake/dyld-ext" "$O/unrelated"
printf '#!/bin/bash\necho "$*" >> "%s/chmodded"\n' "$W" > "$W/nochmod/chmod"; /bin/chmod +x "$W/nochmod/chmod"
guarded() { # WHAT TEXT HOME DIR
	refused "protecting $1" "$2" env HOME="$3" PATH="$W/nochmod:$PATH" /bin/bash "$RS" --protect "$4"
	[ ! -e "$W/chmodded" ] || fail "protecting $1 ran chmod $(cat "$W/chmodded")"
}
guarded "the home directory" "it is the home directory" "$O/fake" "$O/fake"
guarded "a parent of the home directory" "it is the home directory" "$O/fake/home/u" "$O/fake"
guarded "an unrelated directory" "holds neither" "$O/fake/home/u" "$O/unrelated"
if [ "$O/FAKE" -ef "$O/fake" ]; then guarded "home spelled in other letters" "it is the home directory" "$O/fake/home/u" "$O/FAKE"; fi
if [ "$(id -u)" != 0 ]; then
	guarded "/" "it is the home directory" "$O/fake/home/u" /
	[ ! -d /System/Volumes/Data ] || guarded "the data volume" "it is the home directory" "$HOME" /System/Volumes/Data
fi
refused "protecting with HOME unset" "HOME names no directory" env -u HOME PATH="$W/nochmod:$PATH" /bin/bash "$RS" --protect "$O/fake"
[ ! -e "$W/chmodded" ] || fail "protecting with HOME unset ran chmod"
writable() { find "$K" ! -type l -perm -u+w | head -1; }
chmod 755 "$O/dyld/dyld"
/bin/bash "$RS" --protect "$K" > /dev/null
[ -f "$K/.shared-cache" ] && [ -z "$(writable)" ] || fail "--protect left something writable"
[ -w "$O/dyld/dyld" ] || fail "--protect followed a symlink out of the cache"
/bin/bash "$RS" "$K" > "$W/out" 2>&1 || { cat "$W/out" >&2; fail "refresh failed"; }
[ -f "$K/dyld-ext/fetched" ] && [ -f "$K/musl/fetched" ] || fail "refresh did not run both fetch scripts"
[ -z "$(writable)" ] || fail "refresh left something writable"
if STUB_STATUS=1 /bin/bash "$RS" "$K" > "$W/out" 2>&1; then fail "refresh hid a fetch failure"; fi
[ -z "$(writable)" ] || fail "a failed refresh left something writable"
for sig in HUP INT TERM; do
	chmod -R u+w "$K"; rm -f "$K/musl/fetched"; chmod -R a-w "$K"
	# perl restores the default INT action, which a shell started in the background inherits as ignored
	if STUB_DIES=1 STUB_SIGNAL=$sig perl -e '$SIG{INT} = "DEFAULT"; exec @ARGV' /bin/bash "$RS" "$K" > "$W/out" 2>&1; then fail "refresh went on after SIG$sig"; fi
	[ ! -e "$K/musl/fetched" ] || fail "SIG$sig did not stop the refresh"
	[ -z "$(writable)" ] || fail "a refresh stopped by SIG$sig left something writable"
done
# a SIGINT that the fetch script survives stops the refresh too. On a loaded machine /bin/bash 3.2 sometimes drops such a
# signal, so one stop in five tries is enough: without the trap there is none.
for try in 1 2 3 4 5; do
	if ! STUB_SIGNAL=INT perl -e '$SIG{INT} = "DEFAULT"; exec @ARGV' /bin/bash "$RS" "$K" > "$W/out" 2>&1; then try=stopped; break; fi
done
[ "$try" = stopped ] || fail "refresh went on after a SIGINT that the fetch script survived"
[ -z "$(writable)" ] || fail "a refresh stopped by such a SIGINT left something writable"
# while another run holds the lock, neither mode changes anything
(
	exec 8>> "$K.refresh-lock"
	lockf -s -t 0 8
	untouched "a second refresh" "$K" "could not take the lock" /bin/bash "$RS" "$K"
	untouched "--protect during a refresh" "$K" "could not take the lock" /bin/bash "$RS" --protect "$K"
)
# signals that arrive while the protection is being put back, to the script and to chmod
mkdir "$W/sigchmod"
cat > "$W/sigchmod/chmod" <<'SIG'
#!/bin/bash
case "$*" in *a-w*) for s in HUP INT TERM; do kill -$s $PPID; kill -$s $$; done ;; esac
exec /bin/chmod "$@"
SIG
/bin/chmod +x "$W/sigchmod/chmod"
signalled() { # WHAT ENV... -- ARGS: run refresh_cache.sh under the signalling chmod; DIR must end up protected
	local what="$1"; shift
	chmod -R u+w "$K"
	env PATH="$W/sigchmod:$PATH" "$@" > "$W/out" 2>&1 || true
	[ -z "$(writable)" ] || fail "signals during $what left the cache writable"
}
dfl='$SIG{$_} = "DEFAULT" for qw(HUP INT TERM); exec @ARGV'
signalled "a refresh" perl -e "$dfl" /bin/bash "$RS" "$K"
signalled "a refresh that was interrupted" STUB_SIGNAL=INT perl -e "$dfl" /bin/bash "$RS" "$K"
signalled "--protect" perl -e "$dfl" /bin/bash "$RS" --protect "$K"
echo "  ok: needs the marker and a cache directory, one at a time, protects again after success, failure and signals"
}

# the parts share only the clones above, so they run side by side, each in its own directory
parts="paths dyld others suites builds copies refresh"
pids=""
for n in $parts; do
	(trap - EXIT; W="$T/$n"; O="$W/own"; mkdir -p "$O"; "part_$n") > "$T/$n.log" 2>&1 &
	pids="$pids $!"
done
failed=0; set -- $pids
for n in $parts; do
	wait "$1" || failed=1; shift
	cat "$T/$n.log"
done
[ "$failed" = 0 ] || exit 1
echo "shared_cache OK"
