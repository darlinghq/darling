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
	rm -rf "$TM/extb"; cp -cR "$CXX_EXT" "$TM/extb" && OUT="$PREBUILT_DYLD_DIR" EXT="$TM/extb" JOBS=2 "$DYLD_DIR/build.sh" > "$TM/dyld.build" 2>&1 || { tail -20 "$TM/dyld.build"; exit 2; }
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

# guest_run DYLIB DYLD [ARGS...]: stdout in $TM/guest.out, stderr in $TM/guest.err, status in $rc. APP names the program (default dyldobjc), SECS bounds the run.
guest_run() {
	local dylib="$1" dyld="$2"; shift; shift
	rc=0
	rm -f "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
	cp "$dylib" "$R/usr/lib/libSystem.B.dylib" || return 1
	perl -e 'alarm shift; exec @ARGV' -- "${SECS:-30}" "$TM/launch" --root "$R" "$dyld" "$R/app/${APP:-dyldobjc}" /app "$@" > "$TM/guest.out" 2> "$TM/guest.err" || rc=$?
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict"; exit 6; }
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
	[ "$(grep -c '^priv\..*=ok$' "$TM/guest.out")" = 11 ] || { echo "missing private lines" > "$TM/why.out"; return 1; }
	[ "$(grep '^events=' "$TM/guest.out")" = "events=$EXPECT" ] || { grep '^events=' "$TM/guest.out" > "$TM/why.out"; return 1; }
}

echo "== guest vs host (differential), the event order, and the no-cache answers"
guest_ok "$MD/libSystem.B.dylib" "$TM/dyld" || { echo "FAIL: guest rc=$rc"; cat "$TM/why.out"; cat "$TM/guest.out"; head -c 300 "$TM/guest.err"; exit 4; }
echo "  ok: $(grep -c '^pub\.' "$TM/host.out") public lines identical, 15 events in order, 11 private checks ok"

for i in $(seq 20); do guest_ok "$MD/libSystem.B.dylib" "$TM/dyld" || { echo "FAIL: clean repeat $i: rc=$rc"; cat "$TM/why.out"; exit 4; }; done
echo "  ok: 20 more clean runs"

echo "== an os-version set without a row stops the process"
guest_run "$MD/libSystem.B.dylib" "$TM/dyld" badset
{ [ "$rc" = 72 ] && grep -q 'does not know this os-version set' "$TM/guest.err" && ! grep -q answered "$TM/guest.out"; } || { echo "FAIL: badset rc=$rc"; head -c 300 "$TM/guest.err"; exit 4; }
echo "  ok: exit 72"

# The program's SDK: the same program re-stamped with other SDKs (and once with the old LC_VERSION_MIN_MACOSX form), run on the host and on
# the guest. Columns: macOS 10.11, 10.14, 10.15, 10.16, dyld_fall_2018_os_versions (10.14), dyld_fall_2020_os_versions (10.16), and an iOS 1.0 question that every macOS program answers false.
sdkrow() { case "$1" in 10.11) echo 1,0,0,0,0,0,0 ;; 10.14) echo 1,1,0,0,1,0,0 ;; 10.15) echo 1,1,1,0,1,0,0 ;; 10.16) echo 1,1,1,1,1,1,0 ;; esac; }
VARIANTS="10.11 10.14 10.15 10.16 min10.14"
for v in $VARIANTS; do
	case "$v" in
	min*) vt=(-set-version-min macos 11.0 "${v#min}") ;;
	*) vt=(-set-build-version macos 11.0 "$v") ;;
	esac
	vtool "${vt[@]}" -replace -output "$H/dyldobjc_$v" "$H/dyldobjc" && codesign -s - -f "$H/dyldobjc_$v" 2> /dev/null || { echo "FAIL: vtool host variant $v"; exit 2; }
	vtool "${vt[@]}" -replace -output "$R/app/dyldobjc_$v" "$R/app/dyldobjc" && codesign -s - -f "$R/app/dyldobjc_$v" 2> /dev/null || { echo "FAIL: vtool guest variant $v"; exit 2; }
done
otool -l "$R/app/dyldobjc_min10.14" | grep -q LC_VERSION_MIN_MACOSX && ! otool -l "$R/app/dyldobjc_min10.14" | grep -q LC_BUILD_VERSION || { echo "FAIL: variant min10.14 is not an LC_VERSION_MIN_MACOSX program"; exit 2; }
echo "== the program's SDK, five variants, host and guest"
for v in $VARIANTS; do
	want="sdk=$(sdkrow "${v#min}")"
	got="$(bound "$H/dyldobjc_$v" "$H" sdk | grep '^sdk=')"
	[ "$got" = "$want" ] || { echo "FAIL: host $v: $got, expected $want"; exit 4; }
done
# variants_ok DYLIB DYLD: every variant answers as the host does, which is the table
variants_ok() {
	local v got
	for v in $VARIANTS; do
		APP="dyldobjc_$v" guest_run "$1" "$2" sdk
		got="$(grep '^sdk=' "$TM/guest.out")"
		[ "$rc" = 0 ] && [ "$got" = "sdk=$(sdkrow "${v#min}")" ] || { echo "variant $v: rc=$rc $got" > "$TM/why.out"; return 1; }
	done
}
variants_ok "$MD/libSystem.B.dylib" "$TM/dyld" || { echo "FAIL: $(cat "$TM/why.out")"; exit 4; }
echo "  ok: 5 variants x 7 questions, host and guest agree with the table"

echo "== the notifier under threads"
# threads_ok DYLIB DYLD: four threads (two dlopen and dlclose, one registers, one queries) finish, every query is right, every mapped has its unmapped
threads_ok() {
	SECS=25 guest_run "$1" "$2" threads
	[ "$rc" = 0 ] || { echo "rc=$rc" > "$TM/why.out"; return 1; }
	[ "$(grep -c '^priv\.threads_.*=ok$' "$TM/guest.out")" = 4 ] || { grep threads "$TM/guest.out" > "$TM/why.out"; return 1; }
}
threads_ok "$MD/libSystem.B.dylib" "$TM/dyld" || { echo "FAIL: threads rc=$rc"; cat "$TM/guest.out"; head -c 300 "$TM/guest.err"; exit 4; }
echo "  ok: $(grep '^threads=' "$TM/guest.out")"

echo "== mutation probes (each must be caught)"
probe() { # NAME FILE SED [CHECK [EVIDENCE]]: CHECK (guest_ok, variants_ok or threads_ok) must fail on the mutated libSystem; EVIDENCE is a pattern the guest's stdout must hold, or rc=N
	mach_mutate "dob_$1" "$2" "$3"
	! "${4:-guest_ok}" "$MUT" "$TM/dyld" || { echo "FAIL: mutation $1 not caught"; exit 6; }
	case "${5:-}" in
	"") ;;
	rc=*) [ "$rc" = "${5#rc=}" ] || { echo "FAIL: mutation $1 ended with rc=$rc, expected ${5#rc=}"; exit 6; } ;;
	*) grep -q "$5" "$TM/guest.out" || { echo "FAIL: mutation $1 failed without the evidence '$5' (rc=$rc)"; exit 6; } ;;
	esac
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
# slide_rep NAME SED: the mutated slide wrapper, 20 runs, each must answer the non-header line wrongly (never crash or hang instead)
slide_rep() {
	mach_mutate "dob_$1" libsystem_dyld_objc.c "$2"
	local i
	for i in $(seq 20); do
		guest_run "$MUT" "$TM/dyld"
		grep -qx 'pub.slide_of_a_non_header_is_0=0' "$TM/guest.out" || { echo "FAIL: mutation $1, run $i: rc=$rc without the wrong slide line"; exit 6; }
	done
	echo "  ok: $1 caught in 20 of 20 runs"
}
slide_rep slide_no_magic_check 's/if (!mh || \*(const u32 \*)mh != 0xfeedfacf) return 0;//'
slide_rep slide_rejects_only_ffffffff 's/if (!mh || \*(const u32 \*)mh != 0xfeedfacf) return 0;/if (!mh || *(const u32 *)mh == 0xffffffffu) return 0;/'
probe immutable_false libsystem_dyld_objc.c 's/return ((_Bool (\*)(const void \*, size_t))ENTRY(immutable_fn, "__dyld_is_memory_immutable"))(addr, length);/(void)addr; (void)length; return 0;/'
probe sdk_2018_row_is_11_0 libsystem_dyld_objc.c 's/{ 0x007e20901, 0x000a0e00 }/{ 0x007e20901, 0x000b0000 }/' variants_ok
probe sdk_2020_row_is_10_11 libsystem_dyld_objc.c 's/{ 0x007e40901, 0x000a1000 }/{ 0x007e40901, 0x000a0b00 }/' variants_ok
probe sdk_version_min_ignored libsystem_dyld_objc.c 's/if (c\[0\] == 0x24 \&\& c\[1\] >= 16 \&\& want.platform == 1 \&\& c\[3\] >= want.version) return 1;//' variants_ok
probe sdk_min_form_any_platform libsystem_dyld_objc.c 's/c\[1\] >= 16 \&\& want.platform == 1 \&\& /c[1] >= 16 \&\& /' variants_ok
probe notifier_lock_and_unlock_removed libsystem_dyld_objc.c 's/libsystem_dyld_lock();//;s/libsystem_dyld_unlock();//' threads_ok '^OVERLAP:'
probe notifier_unlock_removed libsystem_dyld_objc.c 's/libsystem_dyld_unlock();//' threads_ok rc=142

# dyld2 itself: a private copy of the sources (cp -c: a clone on APFS, about 5 MiB instead of 150), one line changed, built with the repo's build.sh (the whole dyld: no object is reused)
EXTM="$TM/extm"
dyld_mutant() { # NAME SED: $MUTDYLD is the built dyld
	local name="$1" expr="$2"
	[ -d "$EXTM" ] || cp -cR "$CXX_EXT" "$EXTM"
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
	rm -rf "${TM:?}/dyldm_$1" # each build is large; its .build log stays
}
# a control: the same build, nothing changed, must pass, or the two probes below prove nothing
dyld_control() {
	[ -d "$EXTM" ] || cp -cR "$CXX_EXT" "$EXTM"
	mkdir -p "$TM/dyldm_control"
	EXT="$EXTM" OUT="$TM/dyldm_control" JOBS=2 "$DYLD_DIR/build.sh" > "$TM/dyldm_control.build" 2>&1 || { echo "FAIL: control dyld did not build"; tail -5 "$TM/dyldm_control.build"; exit 6; }
	codesign -s - -f "$TM/dyldm_control/dyld" 2> /dev/null
	guest_ok "$MD/libSystem.B.dylib" "$TM/dyldm_control/dyld" || { echo "FAIL: the unmutated rebuilt dyld fails the suite"; cat "$TM/why.out"; exit 6; }
	echo "  ok: control (rebuilt, unchanged dyld) passes"
	rm -rf "${TM:?}/dyldm_control"
}
dyld_control
dyld_probe init_after_constructor 's/if ( (state == dyld_image_state_dependents_initialized) \&\& (sNotifyObjCInit != NULL) \&\& image->notifyObjC() )/if ( (state == dyld_image_state_initialized) \&\& (sNotifyObjCInit != NULL) \&\& image->notifyObjC() )/'
dyld_probe preloaded_skipped 's/notifyBatchPartial(dyld_image_state_bound, true, NULL, false, true);/(void)0;/'

mach_no_strays
[ "$fail" = 0 ] && echo "libsystem_dyld_objc OK"
