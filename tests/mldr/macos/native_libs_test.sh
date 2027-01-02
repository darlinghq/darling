#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# native_libs/check.py on small stand-ins of the picture and font libraries, for arm64 and x86_64: a good set passes, and each planted defect is
# found with its own message. Needs no network, no input and no build of the real libraries, and runs nothing that it builds.
# With NL_LIBS=OUT (an output directory of build.sh), LIBSYSTEM_<ARCH> and LIBZ_<ARCH> it checks the real libraries of that architecture too.
# Prints "native_libs_test OK".
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
NL="$(cd "$HERE/../../../src/startup/mldr/macos/native_libs" && pwd)"
export PYTHONDONTWRITEBYTECODE=1 ZERO_AR_DATE=1
D="$(mktemp -d "${TMPDIR:-/tmp}/native_libs.XXXXXX")"
trap 'rm -rf "$D"' EXIT
fail() { echo "FAIL: $*"; exit 1; }
pin() { awk -F'\t' -v n="$1" '$1 == n { print $2 }' "$NL/pins.tsv"; }

tbd() { # tbd FILE INSTALL_NAME SYMBOLS: a link stub
	printf -- "--- !tapi-tbd\ntbd-version:     4\ntargets:         [ arm64-macos, x86_64-macos ]\ninstall-name:    '%s'\nexports:\n  - targets:         [ arm64-macos, x86_64-macos ]\n    symbols:         [ %s ]\n...\n" "$2" "$3" > "$1"
}
lib() { # lib DIR NAME PACKAGE SOURCE [LINK ARGS...]: DIR/libNAME.dylib as build.sh makes it, from one line of C; later arguments win
	local d="$1" n="$2" p="$3"; printf '%s\n' "$4" > "$d/$n.c"; shift 4
	clang -arch "${ARCH_OF:-$A}" -mmacosx-version-min=11.0 -ffreestanding -fno-stack-protector -dynamiclib -nostdlib -isysroot "$D/nosdk" \
		-Wl,"${FIXUPS:--no_fixup_chains}" -Wl,-not_for_dyld_shared_cache -install_name "${NAME_OF:-/usr/lib/native/lib$n.dylib}" -compatibility_version "${COMPAT:-1.0.0}" \
		-current_version "${VERSION:-$(pin "$p")}" -L"${SYS_OF:-$S}" -lSystem "$d/$n.c" "$@" -o "$d/lib$n.dylib" 2> "$d/$n.log" || { cat "$d/$n.log"; fail "cannot build the stand-in $n"; }
}
PNG='void *malloc(unsigned long); int inflate(void *); int png_read(void) { return inflate(malloc(4)); }'
JPEG='void *malloc(unsigned long); void *jpeg_read(void) { return malloc(4); }'
TIFF='void *jpeg_read(void); void *tiff_read(void) { return jpeg_read(); }'
HB='void *malloc(unsigned long); void *hb_shape(void) { return malloc(4); }'
FW='int png_read(void); extern int late(void) __attribute__((weak_import)); int fw(void) { return &late ? late() : png_read(); }'
object() { printf '%s\n' "$2" > "$1/hb.c"; clang -arch "$A" -mmacosx-version-min=11.0 -ffreestanding -fno-stack-protector -fvisibility=hidden -c "$1/hb.c" -o "$1/harfbuzz.o"; }
fw() { NAME_OF="${FW_NAME:-/System/Library/Frameworks/Fw.framework/Versions/A/Fw}" VERSION="${FW_VERSION:-2.1}" lib "$1" Fw - "$FW" "$1/libpng.dylib" -Wl,-U,_late; }
good() { # good DIR: the whole set
	mkdir -p "$1"
	lib "$1" png libpng "$PNG" "$Z"; lib "$1" jpeg libjpeg-turbo "$JPEG"; lib "$1" tiff tiff "$TIFF" "$1/libjpeg.dylib"
	lib "$1" gif giflib 'int gif_read(void) { return 1; }'; lib "$1" FreeType freetype 'int FT_Init(void) { return 1; }'
	object "$1" "$HB"; fw "$1"
	printf '[library]\nname = Fw\ntarget = Fw_@ARCH@\nkind = framework\ninstall_name = /System/Library/Frameworks/Fw.framework/Versions/A/Fw\ncurrent_version = 2.1\ncompat_version = 1\nldflags = -Wl,-U,_late\n' > "$1/fw.cfg"
}
check() { python3 -I "$NL/check.py" "$A" "$1" --libsystem "$S" --libz "$Z" --framework "$1/fw.cfg" "$1/libFw.dylib"; }

total=0
planted() { # planted MESSAGE COMMAND...: a copy of the good set that COMMAND (with $M for the copy) breaks; the check must fail, and say MESSAGE
	local want="$1"; shift; total=$((total + 1)); M="$D/$A-$total"; cp -R "$G" "$M"
	"$@"
	if check "$M" > "$M/out" 2>&1; then cat "$M/out"; fail "$A: not found: $want"; fi
	want="${want//\{M\}/$M}"
	grep -qF -- "WRONG: $want" "$M/out" || { cat "$M/out"; fail "$A: another message than: $want"; }
	echo "ok: $A: $(grep -F -- "WRONG: $want" "$M/out" | head -1 | cut -c8-)"
}
p_arch() { ARCH_OF="$OTHER" lib "$M" gif giflib 'int gif_read(void) { return 1; }'; }
p_fat() { cp "$M/libgif.dylib" "$M/one"; p_arch; mv "$M/libgif.dylib" "$M/two"; lipo -create "$M/one" "$M/two" -output "$M/libgif.dylib"; }
p_name() { NAME_OF=/opt/lib/libgif.dylib lib "$M" gif giflib 'int gif_read(void) { return 1; }'; }
p_compat() { COMPAT=0 lib "$M" gif giflib 'int gif_read(void) { return 1; }'; }
p_version() { VERSION=1.6.47 lib "$M" png libpng "$PNG" "$Z"; }
p_system() { SYS_OF="$D/$A-newer" lib "$M" gif giflib 'int brand_new(void); int gif_read(void) { return brand_new(); }'; }
p_extra() { lib "$M" gif giflib 'int host_only(void); int gif_read(void) { return host_only(); }' "$D/$A-newer/host.tbd"; }
p_flat() { lib "$M" gif giflib 'int nobody(void); int gif_read(void) { return nobody(); }' -Wl,-undefined,dynamic_lookup; }
p_chained() { FIXUPS=-fixup_chains lib "$M" gif giflib 'int a; int *gif_read = &a;'; }
p_missing() { mv "$M/libgif.dylib" "$M/away"; }
p_jpeg() { lib "$M" jpeg libjpeg-turbo 'int other(void) { return 1; }'; }
p_runtime() { object "$M" "$HB void *_Znwm(unsigned long); void *more(void) { return _Znwm(4); }"; }
p_noshape() { object "$M" 'int other(void) { return 1; }'; }
p_hb_global() { printf '%s\n' "$HB" > "$M/hb.c"; clang -arch "$A" -mmacosx-version-min=11.0 -ffreestanding -fno-stack-protector -c "$M/hb.c" -o "$M/harfbuzz.o"; }
p_fwname() { FW_NAME=/System/Library/PrivateFrameworks/Fw.framework/Versions/A/Fw fw "$M"; }
p_fwversion() { FW_VERSION=1 fw "$M"; }
p_fwlate() { sed -i '' '/^ldflags/d' "$M/fw.cfg"; }
p_fwpng() { lib "$M" png libpng 'int inflate(void *); int other(void) { return inflate(0); }' "$Z"; }

mkdir "$D/nosdk"
for pair in arm64:x86_64 x86_64:arm64; do
	A="${pair%%:*}"; OTHER="${pair#*:}"
	S="$D/$A-system"; Z="$S/libz.tbd"; G="$D/$A-good"; total=0; mkdir "$S" "$D/$A-newer"
	tbd "$S/libSystem.tbd" /usr/lib/libSystem.B.dylib "_malloc, dyld_stub_binder"; tbd "$Z" /usr/lib/libz.1.dylib _inflate
	tbd "$D/$A-newer/libSystem.tbd" /usr/lib/libSystem.B.dylib "_malloc, _brand_new, dyld_stub_binder"; tbd "$D/$A-newer/host.tbd" /usr/lib/libhost.dylib _host_only
	good "$G"; check "$G" > "$D/good.log" 2>&1 || { cat "$D/good.log"; fail "$A: the good set"; }
	echo "ok: $A: a good set of five libraries, the object and a framework passes"
	planted "libgif.dylib: is for $OTHER, not $A" p_arch
	planted "libgif.dylib: is for " p_fat
	planted "libgif.dylib: install name /opt/lib/libgif.dylib" p_name
	planted "libgif.dylib: compatibility version 0.0.0" p_compat
	planted "libpng.dylib: version 1.6.47, not $(pin libpng)" p_version
	planted "libgif.dylib: libSystem does not export _brand_new" p_system
	planted "libgif.dylib: loads /usr/lib/libhost.dylib" p_extra
	planted "libgif.dylib: _nobody is bound to no library" p_flat
	planted "libgif.dylib: has chained fixups" p_chained
	planted "libgif.dylib: {M}/libgif.dylib is missing" p_missing
	planted "libtiff.dylib: libjpeg does not export _jpeg_read" p_jpeg
	planted "harfbuzz.o: libSystem does not export __Znwm" p_runtime
	planted "harfbuzz.o: has no hb_shape" p_noshape
	planted "harfbuzz.o: exports _hb_shape instead of staying hidden" p_hb_global
	planted "Fw: install name /System/Library/PrivateFrameworks" p_fwname
	planted "Fw: version 1.0.0, not 2.1.0" p_fwversion
	planted "Fw: _late is bound to no library" p_fwlate
	planted "Fw: libpng does not export _png_read" p_fwpng
	echo "$A: $total of $total planted defects found"
	s="LIBSYSTEM_$A" z="LIBZ_$A"
	if [ -n "${NL_LIBS:-}" ] && [ -n "${!s:-}" ] && [ -n "${!z:-}" ]; then
		python3 -I "$NL/check.py" "$A" "$NL_LIBS/$A/lib" --libsystem "${!s}" --libz "${!z}" || fail "$A: the real libraries"
	else echo "NOT RUN: the real $A libraries (NL_LIBS, $s, $z)"; fi
done

# root_tbd.py, with the last architecture ($A, the other one is $OTHER): a root whose libSystem.B has one name of its own and re-exports a library with another one
R="$D/root"; mkdir -p "$R/usr/lib/system"
sub() {
	local out="" ins="" c="" prev="" a re=()
	for a in "$@"; do
		case "$prev" in
			-o) [ -z "$out" ] || fail "sub(): duplicate -o"; out="$a"; prev=""; continue ;;
			-install_name) [ -z "$ins" ] || fail "sub(): duplicate -install_name"; ins="$a"; prev=""; continue ;;
		esac
		case "$a" in
			-o|-install_name) prev="$a" ;;
			-Wl,-reexport_library,*) re+=(-reexport_library "${a#-Wl,-reexport_library,}") ;;
			*.c) [ -z "$c" ] || fail "sub(): duplicate source $a"; c="$a" ;;
			*) fail "sub(): unexpected arg $a" ;;
		esac
	done
	[ -z "$prev" ] || fail "sub(): missing value for $prev"
	[ -n "$out" ] && [ -n "$ins" ] && [ -n "$c" ] || fail "sub(): requires -o, -install_name, and one .c file"
	local sys=()
	case "$ins" in /usr/lib/system/*) ;; *) [ "${#re[@]}" -gt 0 ] || sys=(-L"$S" -lSystem) ;; esac
	local o="$D/$(basename "$out").o"
	clang -arch "$A" -mmacosx-version-min=11.0 -ffreestanding -fno-stack-protector -isysroot "$D/nosdk" -c "$c" -o "$o"
	ld -dylib -arch "$A" -platform_version macos 11.0 11.0 -syslibroot "$D/nosdk" -fixup_chains -not_for_dyld_shared_cache \
		-dylib_install_name "$ins" ${re[@]+"${re[@]}"} ${sys[@]+"${sys[@]}"} "$o" -o "$out"
}
echo 'int inner(void) { return 1; }' > "$D/inner.c"; echo 'int outer(void) { return 2; }' > "$D/outer.c"
sub -install_name /usr/lib/system/libinner.dylib "$D/inner.c" -o "$R/usr/lib/system/libinner.dylib"
sub -install_name /usr/lib/libSystem.B.dylib "$D/outer.c" -Wl,-reexport_library,"$R/usr/lib/system/libinner.dylib" -o "$R/usr/lib/libSystem.B.dylib"
RT="$NL/../fwbuild/root_tbd.py"
python3 -I "$RT" "$R" "$A" "$D/rt" > "$D/rt.log" 2>&1 || { cat "$D/rt.log"; fail "root_tbd.py"; }
grep -q 'symbols: *\[ _inner, _outer \]' "$D/rt/libSystem.tbd" || { cat "$D/rt/libSystem.tbd"; fail "root_tbd.py: not the two names"; }
python3 -I "$RT" "$R" "$OTHER" "$D/rt2" > "$D/rt.log" 2>&1 && fail "root_tbd.py took a root without $OTHER code"
grep -q "has no $OTHER code" "$D/rt.log" || { cat "$D/rt.log"; fail "root_tbd.py: no clear message for the architecture"; }
mv "$R/usr/lib/system/libinner.dylib" "$D/away"
python3 -I "$RT" "$R" "$A" "$D/rt3" > "$D/rt.log" 2>&1 && fail "root_tbd.py took a root that lacks a re-exported library"
grep -q 'libinner.dylib is not there' "$D/rt.log" || { cat "$D/rt.log"; fail "root_tbd.py: no clear message for a missing library"; }
# Symlink escaping the root (relative and absolute), and @rpath re-exports must be refused
mkdir -p "$D/escape/usr/lib"
echo 'int host(void) { return 3; }' > "$D/host.c"
sub -install_name /usr/lib/liboutside.dylib "$D/host.c" -o "$D/outside.dylib"
ln -s "$D/outside.dylib" "$D/escape/usr/lib/libSystem.B.dylib"
python3 -I "$RT" "$D/escape" "$A" "$D/rt4a" > "$D/rt.log" 2>&1 && fail "root_tbd.py followed an absolute symlink onto host"
grep -q 'libSystem.B.dylib is not there' "$D/rt.log" || { cat "$D/rt.log"; fail "root_tbd.py: absolute symlink did not stay inside root"; }
ln -sf "../../../outside.dylib" "$D/escape/usr/lib/libSystem.B.dylib"
python3 -I "$RT" "$D/escape" "$A" "$D/rt4b" > "$D/rt.log" 2>&1 && fail "root_tbd.py followed a relative symlink outside root"
grep -q 'symlink escapes root' "$D/rt.log" || { cat "$D/rt.log"; fail "root_tbd.py: no clear message for escaping relative symlink"; }
mkdir -p "$D/relroot/usr/lib"
echo 'int rel(void) { return 4; }' > "$D/rel.c"
sub -install_name @rpath/librel.dylib "$D/rel.c" -o "$D/librel.dylib"
sub -install_name /usr/lib/libSystem.B.dylib "$D/outer.c" -Wl,-reexport_library,"$D/librel.dylib" -o "$D/relroot/usr/lib/libSystem.B.dylib"
python3 -I "$RT" "$D/relroot" "$A" "$D/rt5" > "$D/rt.log" 2>&1 && fail "root_tbd.py accepted an @rpath re-export"
grep -q 'unsupported re-export path @rpath/librel.dylib' "$D/rt.log" || { cat "$D/rt.log"; fail "root_tbd.py: no clear message for @rpath"; }
echo "ok: root_tbd.py lists what libSystem re-exports, and refuses missing libraries, wrong arch, escaping symlinks, and @rpath re-exports"

LIBSYSTEM="$S" LIBZ="$Z" LIBC_INCLUDE=/ "$NL/build.sh" ppc "$D/out" > "$D/ppc.log" 2>&1 && fail "build.sh took ppc"
grep -q 'no recipe for ppc' "$D/ppc.log" || { cat "$D/ppc.log"; fail "build.sh ppc: no clear message"; }
LIBSYSTEM="$D" LIBZ="$Z" LIBC_INCLUDE=/ "$NL/build.sh" arm64 "$D/out" > "$D/nosys.log" 2>&1 && fail "build.sh built without a libSystem.tbd"
grep -q 'has no libSystem.tbd' "$D/nosys.log" || { cat "$D/nosys.log"; fail "build.sh: no clear message for a missing libSystem.tbd"; }
LIBSYSTEM="$S" LIBZ="$Z" LIBC_INCLUDE=/ "$NL/build.sh" arm64 "$D/out" ../../bad > "$D/trav.log" 2>&1 && fail "build.sh took traversal library name"
grep -q 'unknown library ../../bad' "$D/trav.log" || { cat "$D/trav.log"; fail "build.sh traversal: no clear message"; }
LIBSYSTEM="$S" LIBZ="$Z" LIBC_INCLUDE=/ "$NL/build.sh" arm64 "$D/out" tiff > "$D/tiff.log" 2>&1 && fail "build.sh built tiff without jpeg"
grep -q 'tiff needs jpeg' "$D/tiff.log" || { cat "$D/tiff.log"; fail "build.sh tiff: no clear message"; }
LIBSYSTEM="$S" LIBZ="$Z" LIBC_INCLUDE="$D/missing-inc" "$NL/build.sh" arm64 "$D/out" gif > "$D/inc.log" 2>&1 && fail "build.sh accepted missing LIBC_INCLUDE"
grep -q 'no directory' "$D/inc.log" || { cat "$D/inc.log"; fail "build.sh LIBC_INCLUDE: no clear message"; }
LIBSYSTEM="$S" LIBZ="$Z" LIBC_INCLUDE=/ CXX_INCLUDE="$D/missing-cxx" "$NL/build.sh" arm64 "$D/out" harfbuzz > "$D/cxx.log" 2>&1 && fail "build.sh accepted missing CXX_INCLUDE"
grep -q 'no directory' "$D/cxx.log" || { cat "$D/cxx.log"; fail "build.sh CXX_INCLUDE: no clear message"; }
echo "ok: build.sh refuses bad arch, missing libSystem.tbd, unknown/traversal lib, tiff without jpeg, and missing include dirs before downloading anything"
echo "native_libs_test OK"
