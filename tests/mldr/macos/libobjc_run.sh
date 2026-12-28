#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The private libobjc.A.dylib under our dyld and the launcher. libobjc_run.m is built once for it and once for the host's Apple libobjc;
# the two outputs must be equal (libobjc_run.m, libobjc_modes.m). It covers alloc/init/retain/release/dealloc, autorelease pool order, categories, +load before constructors and
# exactly once (OBJC_PRINT_LOAD_METHODS), +initialize once with a second thread blocked, @synchronized, __weak, associated objects,
# struct-return and floating-point sends, exceptions, the optimised autoreleased return value, a dylib with classes loaded by dlopen,
# and libobjc itself loaded only by dlopen. Mutations of libSystem and of objc4 must each be caught.
# Env: CXX_EXT (the dyld-port sources, default build-macos/dyld/ext; read only), PREBUILT_DYLD_DIR (required: a private copy of ~/.cache/darling-macos/dyld-test; the suite never builds a dyld),
#      LD_OUT (dir with libdispatch.dylib; built from EXT if absent), CXX_OUT (dir with libc++.1.dylib and libc++abi.dylib; built under the
#      big-build lock if absent), OBJC4 (the fetched darling-objc4 checkout, default $OUT/libobjc/objc4-src), BENCH=1 (also run the lock-cost loop).
. "$(dirname "$0")/mach_common.sh"
GUEST_ARCH=(-arch arm64) # arch-lint: guest
OBJC_DIR="$MLDR/libobjc"
DYLD_DIR="$MLDR/dyld-port"
PREBUILT_DYLD_DIR="${PREBUILT_DYLD_DIR:-${DYLD_OUT:-}}"
# this suite never builds a dyld: dyld-port/build.sh fetches into whatever EXT names. Give it a private copy of the cache's dyld-test.
[ -n "$PREBUILT_DYLD_DIR" ] && [ -x "$PREBUILT_DYLD_DIR/dyld" ] || { echo "FAIL: PREBUILT_DYLD_DIR (or DYLD_OUT) must name a private copy of ~/.cache/darling-macos/dyld-test with an executable dyld"; exit 2; }
CXX_EXT="${CXX_EXT:-$REPO/build-macos/dyld/ext}"
EXT="${EXT:-$REPO/build-macos/userland-probe/ext}"
LD_OUT="${LD_OUT:-$REPO/build-macos/libdispatch}"
CXX_OUT="${CXX_OUT:-$REPO/build-macos/cxx/out}"
TM="$OUT/libobjc"
OBJC4="${OBJC4:-$TM/objc4-src}"
R="$TM/root"
H="$TM/host"
cleanup() {
	if [ -n "${OUT:-}" ]; then
		rm -rf "$OUT/libsystem"/msrc_obj_* "$OUT/libsystem"/mm_obj_* "$TM"/mut_*
	fi
}
trap cleanup EXIT
mach_build

mkdir -p "$TM" "$H"
rm -rf "$TM/mut_src"
if [ ! -f "$LD_OUT/libdispatch.dylib" ]; then
	EXT="$EXT" CXX_EXT="$CXX_EXT" LS_OUT="$MD" OUT="$LD_OUT" "$MLDR/libdispatch/build.sh" > "$TM/libdispatch.build" 2>&1 || { tail -20 "$TM/libdispatch.build"; exit 2; }
fi
if [ ! -f "$CXX_OUT/libc++.1.dylib" ]; then
	# a fresh libc++ is a large build: one at a time on this machine, and only with room on the disk
	[ "$(df -g / | awk 'NR==2{print $4}')" -ge 20 ] || { echo "FAIL: less than 20 GiB free for the libc++ build"; exit 2; }
	mkdir -p /tmp/agent-locks
	lockf /tmp/agent-locks/darling-macos-big-build.lock env EXT="$CXX_EXT" SKIP_FETCH=1 OUT="$CXX_OUT" "$MLDR/libcxx/build.sh" > "$TM/libcxx.build" 2>&1 || { tail -20 "$TM/libcxx.build"; exit 2; }
fi

# libobjc_build NAME LS_DIR OBJC4 [PATCHES]: $TM/NAME/libobjc.A.dylib. A failed build is a probe error.
libobjc_build() {
	local name="$1" ls="$2" src="$3"
	mkdir -p "$TM/$name"
	( [ "$#" -ge 4 ] && export PATCHES="$4"
	  [ "$src" = "$OBJC4" ] || export OBJC4_UNPINNED=1
	  OBJC4="$src" CXX_EXT="$CXX_EXT" LS_OUT="$ls" LD_OUT="$LD_OUT" CXX_OUT="$CXX_OUT" OUT="$TM/$name" "$OBJC_DIR/build.sh" ) > "$TM/$name.build" 2>&1 \
		|| { echo "FAIL: libobjc build $name"; tail -15 "$TM/$name.build"; exit 2; }
}
echo "== build libobjc (patches: $(ls "$OBJC_DIR"/patches | wc -l | tr -d ' '))"
libobjc_build main "$MD" "$OBJC4"
LO="$TM/main/libobjc.A.dylib"
INC="$TM/main/libobjc-build/inc"
RT="$TM/main/libobjc-build/src/runtime"

echo "== what libobjc is made of"
imports="$(nm -u "$LO" | awk 'NF{print $NF}' | LC_ALL=C sort -u)"
{ python3 -I "$MLDR/libsystem/tbd_symbols.py" "$MLDR/libsystem/libSystem.tbd"
  for d in "$LD_OUT/libdispatch.dylib" "$CXX_OUT/libc++.1.dylib" "$CXX_OUT/libc++abi.dylib" "$LO"; do nm -gU "$d" | awk '{print $3}'; done; } | LC_ALL=C sort -u > "$TM/avail.txt"
missing="$(LC_ALL=C comm -23 <(printf '%s\n' "$imports") "$TM/avail.txt")"
[ -z "$missing" ] || { echo "FAIL: libobjc imports nothing provides:"; echo "$missing"; exit 3; }
[ "$(otool -L "$LO" | tail -n +2 | awk '{print $1}' | LC_ALL=C sort | tr '\n' ' ')" = "/usr/lib/libSystem.B.dylib /usr/lib/libc++.1.dylib /usr/lib/libc++abi.dylib /usr/lib/libdispatch.dylib /usr/lib/libobjc.A.dylib " ] \
	|| { echo "FAIL: unexpected otool -L"; otool -L "$LO"; exit 3; }
# no C++ constructor: the one initialiser is our self-start, and nothing is renamed away from dyld
mi="$(otool -l "$LO" | awk '$1=="sectname"{s=$2} $1=="size" && s=="__mod_init_func"{print $2; s=""}')"
[ "$mi" = 0x0000000000000008 ] || { echo "FAIL: libobjc __mod_init_func is '$mi', expected one entry"; exit 3; }
! otool -l "$LO" | grep -q 'sectname __init_offsets\|sectname __objc_init_func' || { echo "FAIL: libobjc has init-offset or renamed initialiser sections"; exit 3; }
nm -gU "$LO" | awk '{print $3}' > "$TM/exports.txt"
for s in objc_debug_isa_class_mask objc_debug_isa_magic_mask objc_debug_isa_magic_value _objc_init; do
	grep -qx "_$s" "$TM/exports.txt" || { echo "FAIL: libobjc does not export $s"; exit 3; }
done
echo "  ok: $(printf '%s\n' "$imports" | wc -l | tr -d ' ') imports all provided, one initialiser, ISA debug variables exported"

# libSystem's unwind tables (-funwind-tables) must not add rebase or bind info or a fixup chain: our dyld needs none, and an exception thrown
# through libSystem's frames needs __unwind_info
[ -z "$(otool -l "$MD/libSystem.B.dylib" | awk '($1 == "rebase_size" || $1 == "bind_size") && $2 != 0')" ] \
	&& ! otool -l "$MD/libSystem.B.dylib" | grep -q 'LC_DYLD_CHAINED_FIXUPS' \
	&& otool -l "$MD/libSystem.B.dylib" | grep -q 'sectname __unwind_info' || { echo "FAIL: libSystem has rebase/bind/fixup info or no __unwind_info"; exit 3; }
echo "  ok: libSystem has __unwind_info, rebase_size 0, bind_size 0, no chained fixups"

echo "== prepare dyld + launch"
CF=(-arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror -fno-stack-protector -ffreestanding -fno-builtin -I"$MLDR" -I"$REPO/src/startup/mldr")
clang "${CF[@]}" -c "$MLDR/macho_map.c" -o "$TM/macho_map.o"
clang "${CF[@]}" -c "$MLDR/gmem.c" -o "$TM/gmem.o"
clang "${CF[@]}" -c "$DYLD_DIR/launch.c" -o "$TM/launch.o"
clang -arch "$HOST_ARCH" -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$TM/macho_map.o" "$TM/gmem.o" "$TM/launch.o" -o "$TM/launch"
codesign -s - -f "$TM/launch" 2> /dev/null
cp "$PREBUILT_DYLD_DIR/dyld" "$TM/dyld"
codesign -s - -f "$TM/dyld" 2> /dev/null

SRC="$HERE/libobjc_run.m"
MODES="$HERE/libobjc_modes.m"
echo "== host build and run (the host's libobjc)"
HF=(-arch "$HOST_ARCH" -mmacosx-version-min=11.0 -O1 -fobjc-weak -Wall -Werror -Wno-deprecated-declarations -I"$HERE")
hdylib() { clang "${HF[@]}" -dynamiclib -fno-objc-arc -undefined dynamic_lookup -Wl,-rpath,@loader_path "$@" -o "$H/$OUTNAME"; }
OUTNAME=libobjrun_early.dylib hdylib -DAS_EARLY -install_name @rpath/libobjrun_early.dylib "$MODES" \
	&& OUTNAME=libobjrun_chainB.dylib hdylib -DAS_CHAIN -DCHAIN_ID=B -install_name @rpath/libobjrun_chainB.dylib "$MODES" -lobjc \
	&& OUTNAME=libobjrun_chainA.dylib hdylib -DAS_CHAIN -DCHAIN_ID=A -DCHAIN_DEP=B -install_name @rpath/libobjrun_chainA.dylib "$MODES" -lobjc -L"$H" -lobjrun_chainB \
	&& clang "${HF[@]}" -fno-objc-arc -c "$SRC" -o "$H/main.o" && clang "${HF[@]}" -fno-objc-arc -c "$MODES" -o "$H/exc.o" && clang "${HF[@]}" -fobjc-arc -DARC_PART -c "$MODES" -o "$H/arc.o" \
	&& clang "${HF[@]}" -dynamiclib -DAS_DYLIB -fno-objc-arc "$MODES" -undefined dynamic_lookup -o "$H/libobjc_run_dyl.dylib" \
	&& clang "${HF[@]}" -DDLONLY "$MODES" -o "$H/dlonly" \
	&& clang -arch "$HOST_ARCH" "$H/main.o" "$H/exc.o" "$H/arc.o" -L"$H" -lobjrun_early -lobjrun_chainA -lobjc -Wl,-rpath,@executable_path -Wl,-export_dynamic -o "$H/run" || { echo "FAIL: host build"; exit 2; }
NSRC="$HERE/libobjc_noload.m"; MSRC="$HERE/libobjc_more.m"
clang "${HF[@]}" -fno-objc-arc "$MSRC" -lobjc -o "$H/more" && clang "${HF[@]}" -fno-objc-arc "$NSRC" -lobjc -o "$H/noload" \
	&& clang -arch "$HOST_ARCH" -O1 -Wall -Werror "$HERE/libobjc_dlerr.c" -o "$H/dlerr" || { echo "FAIL: host build of the second program"; exit 2; }
codesign -s - -f "$H/run" "$H/dlonly" "$H/more" "$H/noload" "$H/dlerr" "$H"/*.dylib 2> /dev/null
bound "$H/run" "$H/libobjc_run_dyl.dylib" > "$TM/host.out" 2> "$TM/host.err" || { echo "FAIL: host run rc=$?"; cat "$TM/host.out"; exit 4; }
OBJC_PRINT_LOAD_METHODS=YES bound "$H/run" "$H/libobjc_run_dyl.dylib" 2>&1 > /dev/null | sed 's/^objc\[[0-9]*\]: //' | grep 'LOAD: .*T_Load' > "$TM/host.load"
bound "$H/dlonly" /usr/lib/libobjc.A.dylib > "$TM/host.dl.out"
bound "$H/more" > "$TM/host.more.out"
bound "$H/dlerr" > "$TM/host.dlerr.out"
[ "$(tail -1 "$TM/host.more.out")" = DONE ] && [ "$(cat "$TM/host.dlerr.out")" = "dlerror: null" ] || { echo "FAIL: host run of the second program"; exit 4; }
grep -qx DONE "$TM/host.out" && grep -qx DONE "$TM/host.dl.out" || { echo "FAIL: host run did not finish"; exit 4; }
[ "$(grep -c '' "$TM/host.out")" -gt 60 ] || { echo "FAIL: host output too short"; exit 4; }
echo "  ok: $(grep -c '' "$TM/host.out") lines"

echo "== wrapped headers: layouts equal the host SDK's"
clang -arch "$HOST_ARCH" -mmacosx-version-min=11.0 -O0 "$HERE/libobjc_layout.c" -o "$H/layout" && "$H/layout" > "$TM/layout.host" || { echo "FAIL: host layout build"; exit 2; }
clang "${GUEST_ARCH[@]}" -mmacosx-version-min=11.0 -O0 -DGUEST -fblocks -nostdinc -I"$INC" -I"$RT" -isystem "$OBJC_DIR/include" -isystem "$MLDR/libsystem/libc/include" -isystem "$(clang -print-resource-dir)/include" \
	-fsyntax-only "$HERE/libobjc_layout.c" || { echo "FAIL: guest layout compile"; exit 2; }
# unw_context_t and unw_cursor_t are not compared: the host SDK's libunwind is newer and larger (1336 and 1632 bytes), and what counts is the
# unwinder we link, our libc++abi, which is built from the same darling-libunwind header.
# the guest compile only proves the asserts; the printed values come from the same source with the host's types, which the guest set must
# equal: compile it again against ours and run it as a host program is impossible (arm64 guest headers), so compare by constant evaluation
for sym in sizeof\(unw_proc_info_t\) sizeof\(unw_word_t\) sizeof\(struct\ nlist_64\) sizeof\(struct\ segment_command_64\) sizeof\(struct\ section_64\) sizeof\(cpu_type_t\); do
	want="$(grep -F "$(printf '%s' "$sym" | tr -d '\\')=" "$TM/layout.host" | cut -d= -f2)"
	[ -n "$want" ] || { echo "FAIL: no host value for $sym"; exit 2; }
	printf '#include <libunwind.h>\n#include <mach-o/loader.h>\n#include <mach-o/nlist.h>\n#include <mach/machine.h>\n_Static_assert(%s == %s, "layout");\n' "$(printf '%s' "$sym" | tr -d '\\')" "$want" > "$TM/lay.c"
	clang "${GUEST_ARCH[@]}" -nostdinc -I"$INC" -I"$RT" -isystem "$OBJC_DIR/include" -isystem "$MLDR/libsystem/libc/include" -isystem "$(clang -print-resource-dir)/include" -fsyntax-only "$TM/lay.c" \
		|| { echo "FAIL: $sym differs from the host SDK ($want)"; exit 4; }
done
echo "  ok: unw_proc_info_t, Mach-O and cpu types have the host's sizes; the Block flags are libdispatch's"

echo "== guest build (our libobjc, no Apple header)"
GCF=(-mmacosx-version-min=11.0 -O1 -fobjc-weak -fblocks -Wall -Werror -nostdinc -fno-objc-msgsend-selector-stubs -I"$HERE" -I"$INC" -I"$RT"
	-isystem "$MLDR/libsystem/libc/include" -isystem "$(clang -print-resource-dir)/include")
mkdir -p "$TM/guest"
clang "${GUEST_ARCH[@]}" "${GCF[@]}" -fno-objc-arc -MD -MF "$TM/guest/main.d" -c "$SRC" -o "$TM/guest/main.o" \
	&& clang "${GUEST_ARCH[@]}" "${GCF[@]}" -fno-objc-arc -c "$MODES" -o "$TM/guest/exc.o" \
	&& clang "${GUEST_ARCH[@]}" "${GCF[@]}" -fobjc-arc -DARC_PART -c "$MODES" -o "$TM/guest/arc.o" || { echo "FAIL: guest compile"; exit 2; }
python3 -I - "$TM/guest/main.d" "$SDK" <<'PY'
import os, sys
sdk = os.path.realpath(sys.argv[2])
bad = [t for t in open(sys.argv[1]).read().replace("\\\n", " ").split() if ".sdk/" in os.path.realpath(t) or os.path.realpath(t).startswith(sdk + "/")]
sys.exit("FAIL: guest included an SDK header: %s" % bad[:5]) if bad else 0
PY
GLINK=(-nostdlib -Wl,-no_fixup_chains -L"$MD/tbd" -lSystem)
# mkguest DIR: the programs and the dylib of the guest, linked against the libobjc named by $GLO
mkguest() {
	local d="$1" n
	mkdir -p "$d"
	gdylib() { clang "${GUEST_ARCH[@]}" "${GCF[@]}" -dynamiclib -fno-objc-arc -undefined dynamic_lookup "${GLINK[@]}" "$@"; }
	gdylib -DAS_EARLY -install_name /app/libobjrun_early.dylib "$MODES" -o "$d/libobjrun_early.dylib" \
	&& gdylib -DAS_CHAIN -DCHAIN_ID=B "$GLO" -install_name /app/libobjrun_chainB.dylib "$MODES" -o "$d/libobjrun_chainB.dylib" \
	&& gdylib -DAS_CHAIN -DCHAIN_ID=A -DCHAIN_DEP=B "$GLO" -L"$d" -lobjrun_chainB -install_name /app/libobjrun_chainA.dylib "$MODES" -o "$d/libobjrun_chainA.dylib" \
	&& gdylib -DAS_DYLIB "$GLO" -install_name /app/libobjc_run_dyl.dylib "$MODES" -o "$d/libobjc_run_dyl.dylib" \
	&& clang "${GUEST_ARCH[@]}" "${GCF[@]}" -DDLONLY "${GLINK[@]}" -Wl,-e,_main "$MODES" -o "$d/dlonly" \
	&& clang "${GUEST_ARCH[@]}" "${GCF[@]}" -fno-objc-arc "${GLINK[@]}" -Wl,-e,_main "$GLO" "$LD_OUT/libdispatch.dylib" "$CXX_OUT/libc++abi.dylib" "$MSRC" -o "$d/more" \
	&& clang "${GUEST_ARCH[@]}" "${GCF[@]}" -fno-objc-arc "${GLINK[@]}" -Wl,-e,_main "$GLO" "$NSRC" -o "$d/noload" \
	&& clang "${GUEST_ARCH[@]}" "${GCF[@]}" -Wno-unused-command-line-argument -x c "${GLINK[@]}" -Wl,-e,_main "$HERE/libobjc_dlerr.c" -o "$d/dlerr" \
	&& clang "${GUEST_ARCH[@]}" -Wl,-e,_main -Wl,-export_dynamic "${GLINK[@]}" -L"$d" -lobjrun_early -lobjrun_chainA "$GLO" "$LD_OUT/libdispatch.dylib" \
		"$CXX_OUT/libc++abi.dylib" "$TM/guest/main.o" "$TM/guest/exc.o" "$TM/guest/arc.o" -o "$d/run" || return 1
	for n in "$d"/*; do codesign -s - -f "$n" 2> /dev/null; done
}
GLO="$LO"
mkguest "$TM/guest/app" || { echo "FAIL: guest link"; exit 2; }

# mkroot LIBSYSTEM LIBOBJC: a fresh root (never a dylib copied over a signed one that may be loaded)
mkroot() {
	rm -rf "$R"; mkdir -p "$R/usr/lib" "$R/app"
	cp "$1" "$R/usr/lib/libSystem.B.dylib"
	cp "$LD_OUT/libdispatch.dylib" "$CXX_OUT/libc++.1.dylib" "$CXX_OUT/libc++abi.dylib" "$R/usr/lib/"
	[ -z "${2:-}" ] || cp "$2" "$R/usr/lib/libobjc.A.dylib"
	[ -z "${2:-}" ] || [ ! -f "$(dirname "$2")/libobjc-trampolines.dylib" ] || cp "$(dirname "$2")/libobjc-trampolines.dylib" "$R/usr/lib/"
	cp "$TM/guest/app"/* "$R/app/"
	R="$(cd "$R" && pwd -P)"
}
# gun PROG ARGS...: stdout $TM/g.out, stderr $TM/g.err, status in $rc. OBJC_ENV is added to the environment.
gun() {
	local prog="$1"; shift
	rc=0
	bound env -i ${OBJC_ENV:-} "$TM/launch" --root "$R" ${VCH:+--vchroot} "$TM/dyld" "$R/app/$prog" "$@" > "$TM/g.out" 2> "$TM/g.err" || rc=$?
}
# guest_ok: the whole differential for the root as it stands. The reason for a failure is in $TM/why.out.
guest_ok() {
	OBJC_ENV="" gun run /app/libobjc_run_dyl.dylib
	[ "$rc" = 0 ] || { echo "run rc=$rc: $(head -c 300 "$TM/g.err")" > "$TM/why.out"; return 1; }
	diff "$TM/host.out" "$TM/g.out" > "$TM/why.out" || return 1
	# +load, as objc4 logs it. Our libSystem's asl stub also writes the line, so a line comes twice in a row, the second after a blank line: collapsed.
	OBJC_ENV="OBJC_PRINT_LOAD_METHODS=YES" gun run /app/libobjc_run_dyl.dylib
	[ "$rc" = 0 ] || { echo "run with the +load log: rc=$rc" > "$TM/why.out"; return 1; }
	sed 's/^objc\[[0-9]*\]: //' "$TM/g.err" | grep -v '^$' | uniq > "$TM/g.log"
	grep 'LOAD: .*T_Load' "$TM/g.log" | diff "$TM/host.load" - > "$TM/why.out" || return 1
	[ "$(grep -c "LOAD: +\[NSObject load\]" "$TM/g.log")" = 1 ] || { echo "libobjc's own +load did not run exactly once" > "$TM/why.out"; return 1; }
	# objc_thread_self names the thread in the +initialize log: never null, and the two threads that meet at T_Init differ
	OBJC_ENV="OBJC_PRINT_INITIALIZE_METHODS=YES" gun run /app/libobjc_run_dyl.dylib
	[ "$rc" = 0 ] || { echo "run with the +initialize log: rc=$rc" > "$TM/why.out"; return 1; }
	grep -o 'INITIALIZE: thread 0x[0-9a-f]*' "$TM/g.err" | awk '{print $3}' | sort -u > "$TM/threads.txt"
	{ [ "$(wc -l < "$TM/threads.txt")" -ge 2 ] && ! grep -qx 0x0 "$TM/threads.txt"; } \
		|| { echo "thread identities in the +initialize log: $(tr '\n' ' ' < "$TM/threads.txt")" > "$TM/why.out"; return 1; }
	# method caches that grow leave garbage, and freeing it must find no other thread in a lookup: the scan skips the calling thread by its
	# identity (objc_thread_self), so the answer to "may I free?" depends on it. Not a differential check: the host's cache is not objc4 818's.
	OBJC_ENV="OBJC_PRINT_CACHE_SETUP=YES" gun run cache
	{ [ "$rc" = 0 ] && grep -q "cache: sum=" "$TM/g.out" && grep -q "CACHES: COLLECTING" "$TM/g.err"; } \
		|| { echo "method cache garbage was never freed (rc=$rc): $(grep -c 'not collecting' "$TM/g.err") refusals, $(head -c 160 "$TM/g.err")" > "$TM/why.out"; return 1; }
	# libobjc loaded only by dlopen
	OBJC_ENV="" gun dlonly /usr/lib/libobjc.A.dylib
	[ "$rc" = 0 ] || { echo "dlonly rc=$rc: $(head -c 300 "$TM/g.err")" > "$TM/why.out"; return 1; }
	diff "$TM/host.dl.out" "$TM/g.out" > "$TM/why.out" || return 1
}

# more_ok: the second program equals the host's, which includes the block trampolines; a program that never loads libobjc finds no dlerror
# text left by libSystem's lookup; and "+[NSObject load]" (libobjc's own image) is sent exactly once with libSystem's _objc_init call
more_ok() {
	OBJC_ENV="" gun more
	[ "$rc" = 0 ] || { echo "more rc=$rc: $(head -c 300 "$TM/g.err")" > "$TM/why.out"; return 1; }
	diff "$TM/host.more.out" "$TM/g.out" > "$TM/why.out" || return 1
	OBJC_ENV="" gun dlerr
	[ "$rc" = 0 ] && diff "$TM/host.dlerr.out" "$TM/g.out" > "$TM/why.out" || { echo "dlerror text left over (rc=$rc): $(cat "$TM/g.out")" > "$TM/why.out"; return 1; }
	OBJC_ENV="OBJC_PRINT_LOAD_METHODS=YES" gun noload
	[ "$rc" = 0 ] || { echo "noload rc=$rc: $(head -c 200 "$TM/g.err")" > "$TM/why.out"; return 1; }
	[ "$(grep -c "LOAD: +\[NSObject load\]" "$TM/g.err")" -ge 1 ] || { echo "no +[NSObject load] without a +load of the program's own" > "$TM/why.out"; return 1; }
	[ "$(sed 's/^objc\[[0-9]*\]: //' "$TM/g.err" | grep -v '^$' | uniq | grep -c "LOAD: +\[NSObject load\]")" = 1 ] || { echo "+[NSObject load] not exactly once" > "$TM/why.out"; return 1; }
}

echo "== guest vs host (differential)"
mkroot "$MD/libSystem.B.dylib" "$LO"
more_ok || { echo "FAIL: second program differs"; head -40 "$TM/why.out"; exit 4; }
VCH=1 more_ok || { echo "FAIL: second program differs under --vchroot"; head -40 "$TM/why.out"; exit 4; }
echo "  ok: trampolines, dispose, blocks, exchange, setClass, thread-exit drain, COPY, forward handler: $(grep -c '' "$TM/host.more.out") lines equal; no dlerror left; NSObject load once"
guest_ok || { echo "FAIL: guest differs"; head -40 "$TM/why.out"; exit 4; }
echo "  ok: $(grep -c '' "$TM/host.out") output lines equal, +load logged as on the host, libobjc's own +load once, dlopen-only libobjc works"

echo "== the ISA the runtime uses"
for v in objc_debug_isa_class_mask objc_debug_isa_magic_mask objc_debug_isa_magic_value; do
	[ "$(grep -c "^_$v\$" "$TM/exports.txt")" = 1 ] || { echo "FAIL: $v not exported once"; exit 4; }
done
python3 -I - "$LO" <<'PY'
import subprocess, sys
# the values are initialised data: read them out of the file by symbol address
out = subprocess.check_output(["nm", "-gU", sys.argv[1]], text=True)
addr = {l.split()[2]: int(l.split()[0], 16) for l in out.splitlines() if len(l.split()) == 3}
seg = subprocess.check_output(["otool", "-l", sys.argv[1]], text=True)
def vmaddr_off():
    maps = []; cur = {}
    for l in seg.splitlines():
        t = l.split()
        if len(t) == 2 and t[0] in ("vmaddr", "fileoff", "filesize", "segname"):
            cur[t[0]] = t[1]
            if t[0] == "filesize":
                maps.append((int(cur["vmaddr"], 16), int(cur["fileoff"]), int(t[1]), cur["segname"]))
    return maps
data = open(sys.argv[1], "rb").read()
def rd(sym):
    a = addr[sym]
    for va, fo, fs, _ in vmaddr_off():
        if va <= a < va + fs:
            return int.from_bytes(data[fo + a - va: fo + a - va + 8], "little")
    sys.exit("FAIL: " + sym + " not in a segment")
want = {"_objc_debug_isa_class_mask": 0x00007ffffffffff8, "_objc_debug_isa_magic_mask": 0x001f800000000001, "_objc_debug_isa_magic_value": 0x001d800000000001}
bad = {k: hex(rd(k)) for k, v in want.items() if rd(k) != v}
sys.exit("FAIL: ISA debug variables differ from the x86_64-style layout: %s" % bad) if bad else print("  ok: isa mask %s, magic %s/%s" % (hex(rd("_objc_debug_isa_class_mask")), hex(rd("_objc_debug_isa_magic_mask")), hex(rd("_objc_debug_isa_magic_value"))))
PY

echo "== mutation probes (each must be caught; a signal exit such as 137 is not a catch)"
caught() { # NAME [FUNCTION, default guest_ok]: it must fail, and not by a kill
	if "${2:-guest_ok}"; then echo "FAIL: mutation $1 not caught"; exit 6; fi
	case "$rc" in 137|9) echo "FAIL: mutation $1 died of a kill (rc=$rc), which proves nothing"; exit 6 ;; esac
	echo "  ok: $1 caught ($(head -c 90 "$TM/why.out" | tr '\n' ' '))"
}
mutate_file() { # FILE OLD NEW: exactly one match
	python3 -I - "$1" "$2" "$3" <<'PY'
import pathlib, sys
p = pathlib.Path(sys.argv[1]); t = p.read_text(encoding="utf-8")
if t.count(sys.argv[2]) != 1:
    sys.exit("FAIL: mutation anchor matched %d times in %s" % (t.count(sys.argv[2]), p))
p.write_text(t.replace(sys.argv[2], sys.argv[3], 1), encoding="utf-8")
PY
}
newsrc() { rm -rf "$TM/mut_src"; mkdir -p "$TM/mut_src"; cp -R "$OBJC4/runtime" "$TM/mut_src/runtime"; cp "$OBJC4/unexported_symbols" "$OBJC4/interposable.txt" "$TM/mut_src/"; }

# 1. libSystem no longer calls _objc_init. libobjc's own constructor then starts the runtime, but only after dyld has begun initialising libobjc's
# image, so the notifier never sends that image its init: libobjc's own +load ("+[NSObject load]") is not sent. The main program does not show
# it, because T_Load_A's +load schedules its superclass NSObject; the noload program (below) does. So the differential still passes, and the
# call is tested by that program. Both starts removed is the mutation that must be caught here.
mach_mutate obj_noinit libsystem_dyld.c 's/if (objc_init) objc_init();//'
NOINIT="$MUT"
mkroot "$NOINIT" "$LO"
guest_ok || { echo "FAIL: without libSystem's call the self-start does not cover it"; head -20 "$TM/why.out"; exit 6; }
echo "  ok: without libSystem's call the main program still passes (the self-start runs the runtime, NSObject's +load is scheduled by its subclass)"
mkdir -p "$TM/mut_ss"; printf 'void libobjc_selfstart_removed(void) {}\n' > "$TM/mut_ss/selfstart.c"
SELFSTART="$TM/mut_ss/selfstart.c" libobjc_build nostart "$MD" "$OBJC4"
mkroot "$NOINIT" "$TM/nostart/libobjc.A.dylib"; caught "neither libSystem's _objc_init call nor the self-start"
# 2. reserved thread keys not valid
mach_mutate obj_keys libsystem_thread.c 's/ || (key >= RESERVED_LO \&\& key <= RESERVED_HI))/)/'
mkroot "$MUT" "$LO"; caught "reserved thread keys not marked valid"
# 3. the objc_thread_self patch reverted
libobjc_build nopatch1 "$MD" "$OBJC4" "$(ls "$OBJC_DIR"/patches/*.patch | grep -v 0001)"
mkroot "$MD/libSystem.B.dylib" "$TM/nopatch1/libobjc.A.dylib"
caught "objc_thread_self patch reverted"
# 4. autoreleasePoolPop does nothing
newsrc
mutate_file "$TM/mut_src/runtime/NSObject.mm" "objc_autoreleasePoolPop(void *ctxt)
{
    AutoreleasePoolPage::pop(ctxt);" "objc_autoreleasePoolPop(void *ctxt)
{
    (void)ctxt;"
libobjc_build nopop "$MD" "$TM/mut_src" 2> /dev/null || true
mkroot "$MD/libSystem.B.dylib" "$TM/nopop/libobjc.A.dylib"; caught "autoreleasePoolPop a no-op"
# 5. the dyld notifier's init callback dropped
newsrc
mutate_file "$TM/mut_src/runtime/objc-os.mm" "_dyld_objc_notify_register(&map_images, load_images, unmap_image);" \
	"_dyld_objc_notify_register(&map_images, [](const char *, const struct mach_header *) {}, unmap_image);"
libobjc_build noinitcb "$MD" "$TM/mut_src" 2> /dev/null || true
mkroot "$MD/libSystem.B.dylib" "$TM/noinitcb/libobjc.A.dylib"; caught "dyld init callback dropped"

# 6. what the second program covers. The libobjc mutations are changes to the fetched source; each needs its own build of libobjc.
mkroot "$MD/libSystem.B.dylib" "$LO"
more_ok || { echo "FAIL: baseline second program"; exit 6; }
# the libSystem call for libobjc's own image: with it removed and nothing else changed, a program without a +load sees no NSObject load
mkroot "$NOINIT" "$LO"
OBJC_ENV="OBJC_PRINT_LOAD_METHODS=YES" gun noload
[ "$rc" = 0 ] && grep -q '^obj=1' "$TM/g.out" || { echo "FAIL: noload did not run to the end without libSystem's call (rc=$rc)"; exit 6; }
[ "$(grep -c "LOAD: +\[NSObject load\]" "$TM/g.err")" = 0 ] || { echo "FAIL: NSObject load runs without libSystem's _objc_init call"; exit 6; }
echo "  ok: without libSystem's _objc_init call a program with no +load never sends +[NSObject load]"
srcmut() { # NAME FILE OLD NEW
	newsrc
	mutate_file "$TM/mut_src/runtime/$2" "$3" "$4"
	libobjc_build "$1" "$MD" "$TM/mut_src" 2> /dev/null || true
	mkroot "$MD/libSystem.B.dylib" "$TM/$1/libobjc.A.dylib"; caught "$1" more_ok
}
mkdir -p "$TM/mut_ss2"; sed 's/_Block_use_RR2(&callbacks);//' "$OBJC_DIR/selfstart.c" > "$TM/mut_ss2/selfstart.c"
cmp -s "$OBJC_DIR/selfstart.c" "$TM/mut_ss2/selfstart.c" && { echo "FAIL: selfstart mutation changed nothing"; exit 6; }
SELFSTART="$TM/mut_ss2/selfstart.c" libobjc_build noblockcb "$MD" "$OBJC4"
mkroot "$MD/libSystem.B.dylib" "$TM/noblockcb/libobjc.A.dylib"; caught "Block callbacks not registered" more_ok
srcmut exchange_noop objc-runtime-new.mm "void method_exchangeImplementations(Method m1, Method m2)
{
    if (!m1  ||  !m2) return;" "void method_exchangeImplementations(Method m1, Method m2)
{
    return;"
srcmut thread_pool_kept NSObject.mm "if (!page->empty()) objc_autoreleasePoolPop(page->begin());  // pop all of the pools" "(void)page;"
srcmut copy_as_retain objc-references.mm "_value = ((id(*)(id, SEL))objc_msgSend)(_value, @selector(copy));" "_value = objc_retain(_value);"
srcmut setclass_noop objc-class.mm "Class object_setClass(id obj, Class cls)
{
    if (!obj) return nil;" "Class object_setClass(id obj, Class cls)
{
    if (!obj || cls) return nil;"
srcmut forward_ignored objc-runtime.mm "    _objc_forward_handler = fwd;" "    (void)fwd;"
srcmut setter_retains objc-accessors.mm "newValue = [newValue copyWithZone:nil];" "newValue = objc_retain(newValue);"
# libSystem: the checks that malloc_size and vm_remap and the dlerror clean-up added
mach_mutate obj_msize libsystem_malloc.c '/^size_t malloc_size(/,/^}/ s/owned_locked(p) ? blk_size(p) : 0/blk_size(p)/'
mkroot "$MUT" "$LO"; caught "malloc_size reads the header of any pointer" more_ok
mach_mutate obj_remap libsystem_mach.c '/^kern_return_t vm_remap(/,/^}/ s/return mach_vm_remap(.*/return KR_FAILURE;/'
mkroot "$MUT" "$LO"; caught "vm_remap fails" more_ok
mach_mutate obj_dlerr libsystem_dyld.c 's/if (!objc_init) (void)dlerror();//'
mkroot "$MUT" "$LO"; caught "stale dlerror after the _objc_init lookup" more_ok
mach_mutate obj_unw_libc libc/build_libc.sh 's/ -O2 -funwind-tables -ffreestanding/ -O2 -ffreestanding/'
mkroot "$MUT" "$LO"; caught "no unwind tables in musl's objects (qsort, bsearch)" more_ok
mach_mutate obj_unw_sys build.sh 's/ -O2 -funwind-tables -ffreestanding/ -O2 -ffreestanding/'
mkroot "$MUT" "$LO"; caught "no unwind tables in libSystem's own objects (pthread_once)" more_ok
mkroot "$MD/libSystem.B.dylib" "$LO"

if [ "${BENCH:-0}" = 1 ]; then
	echo "== lock cost, ns per call (host libobjc, then ours; three runs each, the middle one is the median of the loop)"
	BSRC="$HERE/libobjc_bench.m"
	clang -arch "$HOST_ARCH" -mmacosx-version-min=11.0 -O2 -fno-objc-arc "$BSRC" -lobjc -o "$H/bench" && codesign -s - -f "$H/bench" 2> /dev/null || { echo "FAIL: host bench build"; exit 2; }
	clang "${GUEST_ARCH[@]}" "${GCF[@]}" -O2 -fno-objc-arc -Wl,-e,_main "${GLINK[@]}" "$LO" "$BSRC" -o "$TM/guest/app/bench" 2> /dev/null && codesign -s - -f "$TM/guest/app/bench" 2> /dev/null || { echo "FAIL: guest bench build"; exit 2; }
	mkroot "$MD/libSystem.B.dylib" "$LO"
	for i in 1 2 3; do echo "-- host run $i"; bound "$H/bench"; done
	for i in 1 2 3; do echo "-- guest run $i"; OBJC_ENV="" gun bench; cat "$TM/g.out"; done
fi
[ "$fail" = 0 ] && echo "libobjc_run OK"
