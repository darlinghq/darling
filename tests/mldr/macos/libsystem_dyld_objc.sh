#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The dyld calls objc4 makes, from the private libSystem under our dyld and the launcher. A guest registers the objc notifier; a linked dylib
# with an __objc_imageinfo section is loaded before main and dlopened ones come after, one with a C++ constructor. The order of mapped, init,
# constructor and unmapped is checked against what dyld2 does, and the public queries (header and path of an address, slide, the executable's
# header, dlopen handles, the program's SDK) must equal a host probe's. Mutations of the wrappers and of dyld2 itself must be caught.
# Env: PREBUILT_DYLD_DIR (a built dyld, default build-macos/dyld/out), CXX_EXT (the dyld sources, default build-macos/dyld/ext; copied, never written).
. "$(dirname "$0")/mach_common.sh"
GUEST_ARCH=(-arch arm64) # arch-lint: guest
DYLD_DIR="$MLDR/dyld-port"
PREBUILT_DYLD_DIR="${PREBUILT_DYLD_DIR:-${DYLD_OUT:-$REPO/build-macos/dyld/out}}"
CXX_EXT="${CXX_EXT:-$REPO/build-macos/dyld/ext}"
TM="$OUT/libsystem/dyldobjc_rt"
R="$TM/root"
H="$TM/host"
cleanup() {
	if [ -n "${OUT:-}" ]; then
		rm -rf "$OUT/libsystem"/msrc_dob_* "$OUT/libsystem"/mm_dob_*
	fi
}
trap cleanup EXIT
mach_build

rm -rf "$TM"; mkdir -p "$R/usr/lib" "$R/app" "$H" "$TM/gl"
if [ ! -x "$PREBUILT_DYLD_DIR/dyld" ]; then
	OUT="$PREBUILT_DYLD_DIR" EXT="$CXX_EXT" JOBS=2 "$DYLD_DIR/build.sh" > "$TM/dyld.build" 2>&1 || { tail -20 "$TM/dyld.build"; exit 2; }
fi
CF=(-arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror -fno-stack-protector -ffreestanding -fno-builtin -I"$MLDR" -I"$REPO/src/startup/mldr")
clang "${CF[@]}" -c "$MLDR/macho_map.c" -o "$TM/macho_map.o"
clang "${CF[@]}" -c "$MLDR/gmem.c" -o "$TM/gmem.o"
clang "${CF[@]}" -c "$DYLD_DIR/launch.c" -o "$TM/launch.o"
clang -arch "$HOST_ARCH" -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$TM/macho_map.o" "$TM/gmem.o" "$TM/launch.o" -o "$TM/launch"
codesign -s - -f "$TM/launch" 2> /dev/null
cp "$PREBUILT_DYLD_DIR/dyld" "$TM/dyld"
codesign -s - -f "$TM/dyld" 2> /dev/null

# The three dylibs, one source: A is linked by the program (loaded and initialised before main), B and P are dlopened.
# A and B have an __objc_imageinfo section; P has none. Each has a C++ constructor that reports through the program's note().
cat > "$TM/lib.cpp" << 'EOF'
extern "C" void *dlsym(void *, const char *);
static void note(const char *s) { void (*f)(const char *) = (void (*)(const char *))dlsym((void *)-2, "note"); if (f) f(s); }
struct Ctor { Ctor() { note("ctor:" ID); } } ctor_object;
extern "C" void *MARKER(void) { return (void *)&MARKER; }
#ifdef IMAGEINFO
__asm__(".section __DATA,__objc_imageinfo,regular,no_dead_strip\n.long 0, 0\n.text\n");
#endif
EOF
# mkdylib DIR ARCH-ARGS... : libobjA, libobjB and libplain into DIR, install names from $INST
mkdylib() {
	local d="$1" inst="$2"; shift 2
	local n
	for n in A:IMAGEINFO B:IMAGEINFO P:NOINFO; do
		local id="${n%%:*}" info="${n##*:}" file
		case "$id" in A) file=libobjA ;; B) file=libobjB ;; P) file=libplain ;; esac
		clang++ "$@" -dynamiclib -O1 -fno-exceptions -fno-rtti -fno-stack-protector -ffreestanding -nostdlib -Wall -Werror \
			-D"$info" -DID="\"$id\"" -DMARKER="${file}_marker" -install_name "$inst/$file.dylib" -Wl,-no_fixup_chains \
			-x c++ "$TM/lib.cpp" -o "$d/$file.dylib" || return 1
		codesign -s - -f "$d/$file.dylib" 2> /dev/null || return 1
	done
}
echo "== host probe ($HOST_ARCH)"
mkdylib "$H" "@rpath" -arch "$HOST_ARCH" -mmacosx-version-min=11.0 -L"$SDK/usr/lib" -lSystem || { echo "FAIL: host dylibs"; exit 2; }
HCF=(-arch "$HOST_ARCH" -O1 -fno-inline -Wall -Werror -DHOST -Wl,-export_dynamic -L"$H" -lobjA -Wl,-rpath,@executable_path)
clang "${HCF[@]}" "$HERE/libsystem_dyld_objc.c" -o "$H/dyldobjc" || { echo "FAIL: host build"; exit 2; }
vtool -set-build-version macos 11.0 12.0 -replace -output "$H/dyldobjc" "$H/dyldobjc" && codesign -s - -f "$H/dyldobjc" 2> /dev/null # the SDK the program says it was built with
bound "$H/dyldobjc" "$H" > "$TM/host.out" || { echo "FAIL: host probe rc=$?"; cat "$TM/host.out"; exit 4; }
[ "$(grep -c '^pub\.' "$TM/host.out")" -gt 25 ] && ! grep -q '^pub\..*=0$' "$TM/host.out" || { echo "FAIL: host probe has false public lines"; grep '^pub\..*=0$' "$TM/host.out"; exit 4; }
echo "  ok: $(grep -c '^pub\.' "$TM/host.out") public lines, all true on the host"

mkdir -p "$TM/gl"
mkdylib "$TM/gl" /app "${GUEST_ARCH[@]}" -mmacosx-version-min=11.0 -L"$MD/tbd" -lSystem || { echo "FAIL: guest dylibs"; exit 2; }
cp "$TM/gl"/*.dylib "$R/app/"
clang "${GUEST_ARCH[@]}" -O1 -fno-inline -fno-stack-protector -ffreestanding -fno-builtin -Wall -Werror -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains \
	-Wl,-export_dynamic -L"$MD/tbd" -lSystem -L"$TM/gl" -lobjA \
	-I"$LIBSYS_DIR/libc/include" "$HERE/libsystem_dyld_objc.c" -o "$R/app/dyldobjc" || { echo "FAIL: guest build"; exit 2; }
vtool -set-build-version macos 11.0 12.0 -replace -output "$R/app/dyldobjc" "$R/app/dyldobjc" && codesign -s - -f "$R/app/dyldobjc" 2> /dev/null
R="$(cd "$R" && pwd -P)"

# guest_run DYLIB DYLD [ARGS...]: stdout in $TM/guest.out, stderr in $TM/guest.err, status in $rc
guest_run() {
	local dylib="$1" dyld="$2"; shift; shift
	rc=0
	cp "$dylib" "$R/usr/lib/libSystem.B.dylib" || return 1
	perl -e 'alarm shift; exec @ARGV' -- 30 "$TM/launch" --root "$R" "$dyld" "$R/app/dyldobjc" /app "$@" > "$TM/guest.out" 2> "$TM/guest.err" || rc=$?
}
# What dyld2 does with our program: libobjA's constructor ran before main; registering announces the two objc images already loaded
# (the program first), then init for both; a dlopened image without objc sections is silent; an objc one gets mapped, init, constructor,
# and unmapped on dlclose. A second registration replaces the first, announces nothing again (every image was announced) and re-sends init
# to the initialised images.
EXPECT="ctor:A,mapped(2):dyldobjc+libobjA.dylib,init:dyldobjc,init:libobjA.dylib,ctor:P,mapped(1):libobjB.dylib,init:libobjB.dylib,ctor:B,unmapped:libobjB.dylib,init2:dyldobjc,init2:libobjA.dylib,mapped2(1):libobjB.dylib,init2:libobjB.dylib,ctor:B,unmapped2:libobjB.dylib"
# guest_ok DYLIB DYLD: clean exit, public lines equal the host's, no bad private line, the event order as expected
guest_ok() {
	guest_run "$1" "$2"
	[ "$rc" = 0 ] || { echo "rc=$rc" > "$TM/why.out"; return 1; }
	diff <(grep '^pub\.' "$TM/host.out") <(grep '^pub\.' "$TM/guest.out") > "$TM/why.out" || return 1
	grep -q '=bad$' "$TM/guest.out" && { grep '=bad$' "$TM/guest.out" > "$TM/why.out"; return 1; }
	[ "$(grep -c '^priv\..*=ok$' "$TM/guest.out")" = 10 ] || { echo "missing private lines" > "$TM/why.out"; return 1; }
	[ "$(grep '^events=' "$TM/guest.out")" = "events=$EXPECT" ] || { grep '^events=' "$TM/guest.out" > "$TM/why.out"; return 1; }
}

echo "== guest vs host (differential), the event order, and the no-cache answers"
guest_ok "$MD/libSystem.B.dylib" "$TM/dyld" || { echo "FAIL: guest rc=$rc"; cat "$TM/why.out"; cat "$TM/guest.out"; head -c 300 "$TM/guest.err"; exit 4; }
echo "  ok: $(grep -c '^pub\.' "$TM/host.out") public lines identical, 15 events in order, 10 private checks ok"

echo "== an os-version set without a row stops the process"
guest_run "$MD/libSystem.B.dylib" "$TM/dyld" badset
{ [ "$rc" = 72 ] && grep -q 'does not know this os-version set' "$TM/guest.err" && ! grep -q answered "$TM/guest.out"; } || { echo "FAIL: badset rc=$rc"; head -c 300 "$TM/guest.err"; exit 4; }
echo "  ok: exit 72"

echo "== mutation probes (each must be caught)"
probe() { # NAME FILE SED
	mach_mutate "dob_$1" "$2" "$3"
	! guest_ok "$MUT" "$TM/dyld" || { echo "FAIL: mutation $1 not caught"; exit 6; }
	echo "  ok: $1 caught ($(head -c 70 "$TM/why.out" | tr '\n' ' '))"
}
probe slide_zero libsystem_dyld_objc.c 's/return ((long (\*)(const struct mach_header \*))ENTRY(image_slide_fn, "__dyld_get_image_slide"))(mh);/(void)mh; return 0;/'
probe header_past_boundary libsystem_dyld_objc.c 's/"__dyld_get_image_header_containing_address"))(addr)/"__dyld_get_image_header_containing_address"))((const char *)addr + 1)/'
probe path_past_boundary libsystem_dyld_objc.c 's/"__dyld_image_path_containing_address"))(addr)/"__dyld_image_path_containing_address"))((const char *)addr + 1)/'
probe dlopen_header_is_program libsystem_dyld_objc.c 's/ENTRY(dlopen_header_fn, "__dyld_get_dlopen_image_header")/ENTRY(dlopen_header_fn, "__dyld_get_prog_image_header")/'
probe cache_length_unset libsystem_dyld_objc.c 's/if (length) \*length = 0;//'
probe selector_found libsystem_dyld_objc.c 's/_dyld_get_objc_selector(const char \*name) { (void)name; return 0; }/_dyld_get_objc_selector(const char *name) { return name; }/'
probe sdk_equal_fails libsystem_dyld_objc.c 's/c\[4\] >= want.version/c[4] > want.version/'
probe sdk_set_row_wrong libsystem_dyld_objc.c 's/{ 0x007e40901, 0x000a1000 }/{ 0x007e40901, 0x000f0000 }/'
probe sdk_other_platform libsystem_dyld_objc.c 's/c\[2\] == want.platform \&\& //'

# dyld2 itself: a private copy of the sources, one line changed, built with the repo's build.sh (the whole dyld: no object is reused)
EXTM="$TM/extm"
dyld_mutant() { # NAME SED: $MUTDYLD is the built dyld
	local name="$1" expr="$2"
	[ -d "$EXTM" ] || cp -R "$CXX_EXT" "$EXTM"
	cp "$EXTM/dyld/src/dyld2.cpp" "$TM/dyld2.cpp.orig"
	sed -i '' -e "$expr" "$EXTM/dyld/src/dyld2.cpp"
	cmp -s "$TM/dyld2.cpp.orig" "$EXTM/dyld/src/dyld2.cpp" && { echo "FAIL: dyld probe $name changed nothing"; exit 6; }
	mkdir -p "$TM/dyldm_$name"
	EXT="$EXTM" OUT="$TM/dyldm_$name" JOBS=2 "$DYLD_DIR/build.sh" > "$TM/dyldm_$name.build" 2>&1 || { echo "FAIL: dyld probe $name did not build"; tail -5 "$TM/dyldm_$name.build"; exit 6; }
	cp "$TM/dyld2.cpp.orig" "$EXTM/dyld/src/dyld2.cpp"
	MUTDYLD="$TM/dyldm_$name/dyld"; codesign -s - -f "$MUTDYLD" 2> /dev/null
}
dyld_probe() { # NAME SED
	dyld_mutant "$1" "$2"
	! guest_ok "$MD/libSystem.B.dylib" "$MUTDYLD" || { echo "FAIL: dyld mutation $1 not caught"; exit 6; }
	echo "  ok: dyld $1 caught ($(grep '^events=' "$TM/guest.out" | head -c 150))"
}
# a control: the same build, nothing changed, must pass, or the two probes below prove nothing
dyld_control() {
	[ -d "$EXTM" ] || cp -R "$CXX_EXT" "$EXTM"
	mkdir -p "$TM/dyldm_control"
	EXT="$EXTM" OUT="$TM/dyldm_control" JOBS=2 "$DYLD_DIR/build.sh" > "$TM/dyldm_control.build" 2>&1 || { echo "FAIL: control dyld did not build"; tail -5 "$TM/dyldm_control.build"; exit 6; }
	codesign -s - -f "$TM/dyldm_control/dyld" 2> /dev/null
	guest_ok "$MD/libSystem.B.dylib" "$TM/dyldm_control/dyld" || { echo "FAIL: the unmutated rebuilt dyld fails the suite"; cat "$TM/why.out"; exit 6; }
	echo "  ok: control (rebuilt, unchanged dyld) passes"
}
dyld_control
dyld_probe init_after_constructor 's/if ( (state == dyld_image_state_dependents_initialized) \&\& (sNotifyObjCInit != NULL) \&\& image->notifyObjC() )/if ( (state == dyld_image_state_initialized) \&\& (sNotifyObjCInit != NULL) \&\& image->notifyObjC() )/'
dyld_probe preloaded_skipped 's/notifyBatchPartial(dyld_image_state_bound, true, NULL, false, true);/(void)0;/'

mach_no_strays
[ "$fail" = 0 ] && echo "libsystem_dyld_objc OK"
