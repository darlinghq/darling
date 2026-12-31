#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Tests the install prefix of stand-in libraries (src/startup/mldr/macos/host_prefix/): layout and slices, install names, a CMake
# configure that sees only the prefix (the find_package and pkg_check_modules calls of cocotron), a program per package linked
# for both architectures, every stub (failure value or abort by name), the generated headers, and mutations of each check.
# Usage: host_prefix_test.sh [--no-mutations]
# Env: HP_OUT (build directory, default build-macos/host_prefix; built by build.sh when it has no prefix),
#      COCOTRON (a cocotron checkout: also checks uses/ and the lines that decisions.tsv cites),
#      DARLING (a Darling checkout with its header submodules: with COCOTRON, compiles real cocotron files, see host_prefix/cc.sh).
#      A check that needs an env variable that is missing is named in the last line as NOT RUN.
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
HP="$REPO/src/startup/mldr/macos/host_prefix"
FIX="$HERE/host_prefix"
LIBC="$REPO/src/startup/mldr/macos/libsystem/libc/include"
. "$REPO/src/startup/mldr/macos/host/host_arch.sh"
OUT="${HP_OUT:-$REPO/build-macos/host_prefix}"
ARCHS=($(grep -v '^#' "$HP/targets.tsv" | cut -f1))
HOSTPATHS="$FIX/host_paths.txt"
RES="$(clang -print-resource-dir)/include"
STEMS=(png freetype fontconfig jpeg tiff gif dbus-1 z)
FC_WANT="config=0 match=0 result=1 pattern=0 list: nfont=0 sfont=0 fonts=0 seen=0 result=1 sort: nfont=0 sfont=0 fonts=0 seen=0 result=1 destroyed"
export LC_ALL=C

fails=0
say() { echo "  $*"; }
bad() { echo "  FAIL: $*"; return 1; }
tgt() { echo "$1-apple-macos$(awk -F'\t' -v a="$1" '$1 == a { print $2 }' "$HP/targets.tsv")"; }
# run a program built for ARCH: natively on its own architecture, else under Rosetta (rc 99: cannot run it here)
run_arch() { local a="$1"; shift
	if [ "$a" = "$HOST_ARCH" ]; then "$@" < /dev/null; elif arch -"$a" /usr/bin/true 2> /dev/null; then arch -"$a" -e "DYLD_LIBRARY_PATH=${DYLD_LIBRARY_PATH:-}" "$@" < /dev/null; else return 99; fi; }
table() { grep -v '^#' "$1" | grep -v '^$'; }

if [ ! -f "$OUT/prefix/lib/libpng.dylib" ]; then
	echo "== building the prefix in $OUT"
	"$HP/build.sh" "$OUT" > "$OUT.build.log" 2>&1 || { cat "$OUT.build.log"; echo "FAIL: build.sh"; exit 1; }
fi
OUT="$(cd "$OUT" && pwd -P)"
W="$OUT/test"; rm -rf "$W"; mkdir -p "$W"

# ---- the checks: each takes a prefix directory and returns 1 on the first thing wrong ----

check_layout() { local P="$1" s a
	for s in "${STEMS[@]}"; do
		[ -f "$P/lib/lib$s.dylib" ] || { bad "missing lib$s.dylib"; return 1; }
		[ "$(lipo -archs "$P/lib/lib$s.dylib" | tr ' ' '\n' | sort | tr '\n' ' ')" = "$(printf '%s\n' "${ARCHS[@]}" | sort | tr '\n' ' ')" ] || { bad "lib$s.dylib does not have exactly the slices ${ARCHS[*]}"; return 1; }
	done
	for s in png.h libpng16/png.h pnglibconf.h jpeglib.h jconfig.h tiffio.h tiffconf.h gif_lib.h zlib.h zconf.h freetype2/ft2build.h \
		fontconfig/fontconfig.h dbus-1.0/dbus/dbus.h; do [ -f "$P/include/$s" ] || { bad "missing include/$s"; return 1; }; done
	[ -f "$P/lib/dbus-1.0/include/dbus/dbus-arch-deps.h" ] || { bad "missing dbus-arch-deps.h"; return 1; }
	[ -f "$P/lib/pkgconfig/fontconfig.pc" ] && [ -f "$P/lib/pkgconfig/dbus-1.pc" ] || { bad "missing pkg-config files"; return 1; }
	say "ok: ${#STEMS[@]} libraries, each arm64 + x86_64, headers, pkg-config files"
}

check_install_names() { local P="$1" pkg stem install a deps
	while IFS=$'\t' read -r pkg stem install _; do
		for a in "${ARCHS[@]}"; do
			[ "$(otool -arch "$a" -D "$P/lib/lib$stem.dylib" | tail -1)" = "$install" ] || { bad "lib$stem $a: install name is not $install"; return 1; }
			deps="$(otool -arch "$a" -L "$P/lib/lib$stem.dylib" | tail -n +2 | awk '{print $1}' | sort | tr '\n' ' ')"
			[ "$deps" = "$(printf '%s\n' "$install" /usr/lib/libSystem.B.dylib | sort | tr '\n' ' ')" ] || { bad "lib$stem $a: dependencies are $deps"; return 1; }
		done
		if strings -a "$P/lib/lib$stem.dylib" | grep -q -f "$HOSTPATHS"; then
			bad "lib$stem names a host path"; return 1; fi
	done < <(table "$HP/headers.tsv")
	say "ok: install names are the wrap_elf names, the only other dependency is the private libSystem, no host path inside"
}

# configure the cocotron lookups with only the prefix visible; $2 = found.txt
# the two FIND_USE_* switches also hide the compilers from CMake, so they are named
configure() { local P="$1" B="$2"
	rm -rf "$B"
	PKG_CONFIG_LIBDIR="$P/lib/pkgconfig" env -u PKG_CONFIG_PATH -u CMAKE_PREFIX_PATH cmake -S "$FIX" -B "$B" \
		-DCMAKE_MAKE_PROGRAM=/usr/bin/make -DPKG_CONFIG_EXECUTABLE="$(command -v pkg-config)" \
		-DCMAKE_C_COMPILER="$(command -v clang)" -DCMAKE_OBJC_COMPILER="$(command -v clang)" \
		-DCMAKE_PREFIX_PATH="$P" -DCMAKE_FIND_ROOT_PATH="$P" -DCMAKE_FIND_USE_CMAKE_SYSTEM_PATH=OFF -DCMAKE_FIND_USE_SYSTEM_ENVIRONMENT_PATH=OFF \
		-DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF -DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF -DCMAKE_FIND_FRAMEWORK=NEVER \
		-DCMAKE_FIND_APPBUNDLE=NEVER -DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY -DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY \
		-DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY -DCMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER > "$B.log" 2>&1
}
check_cmake() { local P="$1" B="$W/cmake-$RANDOM" v
	configure "$P" "$B" || { bad "cmake does not configure (see $B.log)"; tail -5 "$B.log"; return 1; }
	local leak; leak="$(grep -v '^PKG_CONFIG_EXECUTABLE=' "$B/found.txt" | grep -f "$HOSTPATHS" || true)"
	[ -z "$leak" ] || { bad "a path outside the prefix was found: $leak"; return 1; }
	# every path that was found lies in the prefix, and exists
	local tok
	for tok in $(grep -v '^PKG_CONFIG_EXECUTABLE=' "$B/found.txt" | sed 's/^[A-Z_]*=//' | tr ';' '\n' | grep '/' || true); do
		case "$tok" in "$P"/*) [ -e "$tok" ] || { bad "$tok does not exist"; return 1; } ;; *) bad "$tok is outside the prefix"; return 1 ;; esac
	done
	grep -q '^PC_FONTCONFIG_FOUND=1' "$B/found.txt" && grep -q '^PC_DBUS_FOUND=1' "$B/found.txt" || { bad "pkg-config did not find fontconfig and dbus-1"; return 1; }
	grep -q '^PC_CAIRO_FOUND=$' "$B/found.txt" || { bad "cairo was found: something outside the prefix is visible"; return 1; }
	cp "$B/found.txt" "$W/found.txt"
	say "ok: Freetype PNG TIFF JPEG GIF ZLIB fontconfig dbus-1 found, all inside the prefix; cairo not found"
}
check_control() { # the same lookups without the restriction: shows that the restriction is what keeps Homebrew out
	local HB; HB="$(head -1 "$HOSTPATHS")"
	if [ ! -f "$HB/lib/libpng.dylib" ] && [ ! -f "$HB/lib/libfreetype.dylib" ]; then say "control: skipped (Homebrew has no png or freetype here)"; return 0; fi
	local B="$W/control"
	rm -rf "$B"; cmake -S "$FIX" -B "$B" -DCMAKE_PREFIX_PATH="$OUT/prefix" -DCMAKE_MAKE_PROGRAM=/usr/bin/make > "$B.log" 2>&1 || true
	if [ -f "$B/found.txt" ] && grep -q "$HB" "$B/found.txt"; then say "ok: control: without the restriction CMake finds Homebrew's copies"
	else say "control: unrestricted configure did not pick Homebrew (nothing to compare)"; fi
}

check_programs() { local P="$1" a prog var libs inc
	[ -f "$W/found.txt" ] || { bad "no found.txt"; return 1; }
	inc=(); for d in $(grep -E '^(FREETYPE|PNG|TIFF|JPEG|ZLIB|PC_FONTCONFIG|PC_DBUS)_INCLUDE_DIRS=|^GIF_INCLUDE_DIR=' "$W/found.txt" | sed 's/^[A-Z_]*=//' | tr ';' '\n' | sort -u); do inc+=("-I$d"); done
	for a in "${ARCHS[@]}"; do
		for prog in png:PNG_LIBRARIES freetype:FREETYPE_LIBRARY fontconfig:PC_FONTCONFIG_LINK_LIBRARIES jpeg:JPEG_LIBRARIES tiff:TIFF_LIBRARIES \
				gif:GIF_LIBRARY dbus:PC_DBUS_LINK_LIBRARIES zlib:ZLIB_LIBRARIES; do
			var="${prog#*:}"; prog="${prog%%:*}"
			libs=($(grep "^$var=" "$W/found.txt" | sed 's/^[A-Z_]*=//' | tr ';' '\n'))
			# -Wno-visibility: png.h declares a function taking struct tm, which our time.h lacks (see PROVENANCE.md)
			clang -target "$(tgt "$a")" -O2 -Wall -Werror -Wno-visibility -nostdinc -isystem "$LIBC" -isystem "$RES" "${inc[@]}" "$FIX/progs/$prog.c" \
				-nostdlib -Wl,-no_fixup_chains -L"$OUT/obj/ls-$a" -lSystem "${libs[@]}" -o "$W/$prog-$a" 2> "$W/$prog-$a.err" \
				|| { bad "$prog does not compile or link for $a"; head -5 "$W/$prog-$a.err"; return 1; }
			local so se rc
			so="$(DYLD_LIBRARY_PATH="$P/lib" run_arch "$a" "$W/$prog-$a" 2> "$W/$prog-$a.stderr")"; rc=$?
			se="$(cat "$W/$prog-$a.stderr")"
			[ "$rc" != 99 ] || { say "$prog $a: linked, not run (no Rosetta)"; continue; }
			if [ "$prog" = fontconfig ]; then
				[ "$rc" = 0 ] && [ "$so" = "$FC_WANT" ] || { bad "fontconfig $a: rc $rc, output '$so', $se"; return 1; }
			else
				local name; name="$(awk -v p="$prog" '$1==p{print $2}' <<< "png png_create_read_struct
freetype FT_Init_FreeType
jpeg jpeg_std_error
tiff TIFFSetWarningHandler
gif DGifOpen
dbus dbus_error_init
zlib inflateInit2_")"
				[ "$rc" = 134 ] && [ "$se" = "host_prefix stub: $name" ] || { bad "$prog $a: rc $rc, stderr '$se' (want rc 134 and 'host_prefix stub: $name')"; return 1; }
			fi
		done
	done
	say "ok: a program per package compiles against the real headers and links for arm64 and x86_64; each failure answer or abort is the expected one"
}

# the empty FcFontSet: a caller that walks it and destroys it, on both architectures (programs/fontconfig.c); with 5 million rounds, the
# memory of a destroy that frees nothing (16 bytes each) shows against a run without the rounds
check_fontset() { local P="$1" a so rc base loop r kb
	for a in "${ARCHS[@]}"; do
		[ -z "${2:-}" ] || [ "$2" = "$a" ] || continue # a mutation test asks for one architecture
		[ -x "$W/fontconfig-$a" ] || { bad "no fontconfig program for $a"; return 1; }
		so="$(DYLD_LIBRARY_PATH="$P/lib" run_arch "$a" "$W/fontconfig-$a" 2> /dev/null)"; rc=$?
		[ "$rc" != 99 ] || continue
		[ "$rc" = 0 ] && [ "$so" = "$FC_WANT" ] || { bad "fontconfig $a: rc $rc, output '$so'"; return 1; }
		# macOS strips DYLD_ variables when it starts /usr/bin/time, so the variable is given to arch, inside time, also on an arm64 host.
		# The program must exit 0: a dyld abort leaves a small figure that looks like no leak.
		for r in base loop; do
			local cmd=("$W/fontconfig-$a"); [ "$r" = loop ] && cmd+=(x)
			/usr/bin/time -l arch -"$a" -e "DYLD_LIBRARY_PATH=$P/lib" "${cmd[@]}" > /dev/null 2> "$W/time.err" < /dev/null; rc=$?
			[ "$rc" = 0 ] || { bad "fontconfig $a $r run: rc $rc: $(tail -2 "$W/time.err")"; return 1; }
			kb="$(awk '/maximum resident set size/ { print int($1 / 1024) }' "$W/time.err")"
			[ -n "$kb" ] || { bad "fontconfig $a: no memory figure"; return 1; }
			if [ "$r" = base ]; then base="$kb"; else loop="$kb"; fi
		done
		[ $((loop - base)) -lt 20000 ] || { bad "fontconfig $a: the set is not freed: $base KiB grew to $loop KiB over 5 million rounds"; return 1; }
	done
	say "ok: an empty FcFontSet from FcFontList and FcFontSort is walked and destroyed on both architectures, and the destroy frees it"
}

# build.sh refuses a root that holds the Inter system font (the stand-in FreeType would abort on it). PINS points nowhere: a build
# without the guard stops at the fetch, with another status, instead of downloading
check_no_inter() { local B="${1:-$HP/build.sh}" R="$W/inter-root" rc se
	rm -rf "$R"; mkdir -p "$R/usr/share/darling/fonts/Inter"
	se="$(PINS=/nonexistent DARLING_ROOT="$R" "$B" "$W/inter-out" 2>&1 > /dev/null)"; rc=$?
	[ "$rc" = 2 ] && grep -q 'Inter' <<< "$se" || { bad "a root with the Inter font was not refused: rc $rc: $se"; return 1; }
	say "ok: build.sh refuses a root that holds usr/share/darling/fonts/Inter"
}

# Real cocotron files that use the libraries, compiled against the prefix by host_prefix/cc.sh (env DARLING: a Darling checkout with its
# header submodules; COCOTRON: the cocotron checkout; HP_CC: another compile script): every undefined symbol of the package families
# must be exported by a stand-in. This is not the inventory's own list but what the compiler asked for. One architecture only (the first
# of targets.tsv), so an x86_64-only difference is not seen.
CC_FILES="Onyx2D/O2Font_freetype.m Onyx2D/O2ImageSource_PNG.m Onyx2D/O2ImageSource_GIF.m Onyx2D/O2ImageDecoder_JPEG_libjpeg.m
Onyx2D/O2Encoder_JPG.m Onyx2D/O2Encoder_PNG.m Onyx2D/O2TIFFImageDirectory.m Onyx2D/O2zlib.m Onyx2D/O2Path.m Onyx2D/O2Image+PDF.m
CoreText/CTFont.m AppKit/DarlingDisplay.m AppKit/NSDBusMenu.m"
SKIPPED=""
check_cocotron_symbols() { local P="$1" f o n=0 need have missing
	if [ -z "${DARLING:-}" ] || [ -z "${COCOTRON:-}" ]; then SKIPPED="$SKIPPED cocotron-symbols"; say "SKIPPED: DARLING and COCOTRON are not both set"; return 0; fi
	have="$(for l in "$P"/lib/*.dylib; do nm -arch "${ARCHS[0]}" -gU "$l" 2> /dev/null | awk '{print $3}'; done | sort -u)"
	for f in $CC_FILES; do
		o="$W/cc-${f//\//_}.o"
		"${HP_CC:-$FIX/cc.sh}" obj "$COCOTRON/$f" "$o" -I"$P/include" -I"$P/include/freetype2" -I"$P/include/dbus-1.0" -I"$P/lib/dbus-1.0/include" \
			> "$o.log" 2>&1 || { bad "$f does not compile against the prefix"; tail -3 "$o.log"; return 1; }
		need="$(nm -u "$o" | awk '{print $NF}' | grep -E '^_(png_|FT_|Fc[A-Z]|dbus_|jpeg_|TIFF|DGif|EGif|inflate|deflate|crc32|adler32|gif)' | sort -u)"
		missing="$(comm -23 <(echo "$need") <(echo "$have"))"
		[ -z "$missing" ] || { bad "$f needs what no stand-in exports: $(echo $missing)"; return 1; }
		n=$((n + $(echo "$need" | wc -l)))
	done
	say "ok: $n undefined package symbols of real cocotron files are all exported by the stand-ins"
}

# every stub, against inventory + decisions: failure value or abort by its name
check_functions() { local P="$1" INV="${2:-$OUT/gen/inv}" DEC="${3:-$HP/decisions.tsv}" a pkg stem name kind ret via params mode value nullargs outspec n=0
	for a in "${ARCHS[@]}"; do
		[ -x "$W/hp_call-$a" ] || clang -target "$(tgt "$a")" -O2 -nostdinc -ffreestanding -w "$FIX/hp_call.c" -o "$W/hp_call-$a" || { bad "hp_call does not build"; return 1; }
	done
	: > "$W/summary.txt"
	while IFS=$'\t' read -r pkg stem _; do
		local nfail=0 nabort=0 exp
		exp="$(awk -F'\t' '$2=="function"{print "_"$1}' "$INV/$pkg.tsv" | sort)"
		for a in "${ARCHS[@]}"; do
			[ "$(nm -arch "$a" -gU "$P/lib/lib$stem.dylib" | awk '{print $3}' | sort)" = "$exp" ] || { bad "$pkg $a: the exports are not the functions of the inventory"; return 1; }
		done
		while IFS=$'\t' read -r name kind ret via params; do
			[ "$kind" = function ] || continue
			mode=p; [ "$ret" = int ] && mode=i; [ "$ret" = void ] && mode=v
			local drow; drow="$(awk -F'\t' -v p="$pkg" -v n="$name" '$1==p && $2==n' "$DEC")"
			for a in "${ARCHS[@]}"; do
				local so se rc
				so="$(DYLD_LIBRARY_PATH="$P/lib" run_arch "$a" "$W/hp_call-$a" "$P/lib/lib$stem.dylib" "$name" "$mode" 2> "$W/err.txt")"; rc=$?
				se="$(cat "$W/err.txt")"
				[ "$rc" != 99 ] || continue
				if [ -n "$drow" ]; then
					IFS=$'\t' read -r _ _ value nullargs outspec _ <<< "$drow"
					[ "$value" = - ] || [ "$value" = freeset ] && value=0
					if [ "$value" = emptyset ]; then # a fresh set: a pointer, never NULL; check_fontset looks inside it
						[ "$rc" = 0 ] && [ -n "$so" ] && [ "$so" != 0 ] || { bad "$name $a: want an empty set, got rc $rc output '$so' $se"; return 1; }
					else
					[ "$rc" = 0 ] && [ "$so" = "$value" ] || { bad "$name $a: want failure value $value, got rc $rc output '$so' $se"; return 1; }
					fi
					if [ "$nullargs" != - ]; then
						local i
						for i in ${nullargs//,/ }; do
							se="$(DYLD_LIBRARY_PATH="$P/lib" run_arch "$a" "$W/hp_call-$a" "$P/lib/lib$stem.dylib" "$name" "$mode" "$i" 2>&1 > /dev/null)"; rc=$?
							[ "$rc" = 134 ] && [ "$se" = "host_prefix stub: $name: argument $i is not NULL" ] || { bad "$name $a: argument $i not NULL: rc $rc '$se'"; return 1; }
						done
					fi
				else
					[ "$rc" = 134 ] && [ "$se" = "host_prefix stub: $name" ] || { bad "$name $a: want abort naming itself, got rc $rc output '$so' stderr '$se'"; return 1; }
				fi
			done
			if [ -n "$drow" ]; then nfail=$((nfail + 1)); else nabort=$((nabort + 1)); fi
			n=$((n + 1))
		done < "$INV/$pkg.tsv"
		printf '%s\t%d\t%d\n' "$pkg" "$nfail" "$nabort" >> "$W/summary.txt"
	done < <(table "$HP/headers.tsv" | awk -F'\t' '{print $1"\t"$2}')
	say "ok: $n stubs on both architectures (failing/aborting per package: $(awk -F'\t' '{printf "%s %d/%d  ", $1, $2, $3}' "$W/summary.txt"))"
}

check_headers() { local P="$1" a pkg stem inc umb dirs extra
	grep -q 'define JPEG_LIB_VERSION  62' "$P/include/jconfig.h" && grep -q 'define LIBJPEG_TURBO_VERSION_NUMBER  3000004' "$P/include/jconfig.h" \
		&& grep -q 'define C_ARITH_CODING_SUPPORTED 1' "$P/include/jconfig.h" || { bad "jconfig.h is not the default build's"; return 1; }
	grep -q 'define TIFF_SSIZE_T int64_t' "$P/include/tiffconf.h" && grep -q 'define ZIP_SUPPORT 1' "$P/include/tiffconf.h" \
		&& grep -q '/\* #undef JBIG_SUPPORT \*/' "$P/include/tiffconf.h" || { bad "tiffconf.h is not the default build's"; return 1; }
	grep -q 'typedef long dbus_int64_t' "$P/lib/dbus-1.0/include/dbus/dbus-arch-deps.h" && grep -q 'DBUS_VERSION_STRING "1.16.2"' "$P/lib/dbus-1.0/include/dbus/dbus-arch-deps.h" || { bad "dbus-arch-deps.h is wrong"; return 1; }
	grep -q 'PNG_LIBPNG_VER_STRING "1.6.47"' "$P/include/png.h" && cmp -s "$P/include/pnglibconf.h" "$OUT/src/libpng/scripts/pnglibconf.h.prebuilt" || { bad "pnglibconf.h is not the prebuilt one"; return 1; }
	cmp -s "$P/include/freetype2/freetype/config/ftoption.h" "$OUT/src/freetype/include/freetype/config/ftoption.h" || { bad "ftoption.h is not the shipped one"; return 1; }
	grep -q '#cmakedefine\|@[A-Z_0-9]*@' "$P/include/jconfig.h" "$P/lib/dbus-1.0/include/dbus/dbus-arch-deps.h" && { bad "a template was not filled in"; return 1; }
	[ "$(grep -c '"@VAR@"' "$P/include/tiffconf.h")" = 1 ] && ! grep -v '"@VAR@"' "$P/include/tiffconf.h" | grep -q '#cmakedefine\|@[A-Z_0-9]*@' || { bad "tiffconf.h: a template was not filled in"; return 1; }
	# every umbrella header of headers.tsv parses against our private libc only, for both architectures
	local warn=0
	while IFS=$'\t' read -r pkg stem _ _ umb dirs; do
		extra=(); for d in $dirs; do extra+=(-I "$P/include/$d"); done
		for a in "${ARCHS[@]}"; do
			: > "$W/umb.c"; for h in $umb; do case "$h" in '!'*|*'*'*) continue ;; esac; echo "#include <$h>" >> "$W/umb.c"; done
			clang -target "$(tgt "$a")" -fsyntax-only -nostdinc -isystem "$LIBC" -isystem "$RES" "${extra[@]}" "$W/umb.c" 2> "$W/umb.err" \
				|| { bad "$pkg headers do not parse for $a"; head -5 "$W/umb.err"; return 1; }
			warn=$((warn + $(grep -c 'warning:' "$W/umb.err")))
		done
	done < <(table "$HP/headers.tsv")
	say "ok: generated headers are the default build's; every public header parses against the private libc ($warn warnings: png.h wants struct tm from time.h)"
}

check_uses() { local U="${1:-$HP/uses}"
	[ -n "${COCOTRON:-}" ] || { SKIPPED="$SKIPPED uses"; say "SKIPPED: COCOTRON is not set (uses/ and the cited lines are not compared)"; return 0; }
	python3 -I "$HP/uses.py" "$COCOTRON" "$W/uses" || { bad "uses.py"; return 1; }
	diff -r "$U" "$W/uses" > "$W/uses.diff" || { bad "cocotron uses other names than uses/ lists (diff in $W/uses.diff)"; head -10 "$W/uses.diff"; return 1; }
	local pkg name value na out reason use guard f l
	while IFS=$'\t' read -r pkg name value na out reason use guard; do
		for ref in "use:$use" "guard:$guard"; do
			f="${ref#*:}"; l="${f##*:}"; f="${f%:*}"
			[ -n "$(sed -n "${l}p" "$COCOTRON/$f" 2> /dev/null)" ] || { bad "$name: $f:$l does not exist"; return 1; }
		done
		f="${use%:*}"; l="${use##*:}"
		sed -n "${l}p" "$COCOTRON/$f" | grep -q "\b$name\b\|O2Font\(List\|Sort\|Match\)Fonts" || { bad "$name: the line $use does not call it"; return 1; }
	done < <(table "$HP/decisions.tsv")
	say "ok: uses/ equals what cocotron uses now; every cited use line calls its function"
}

check_fetch() { # a pinned archive with a wrong hash must not be used. The archive comes from a file:// URL: no network
	local FETCH="${FETCH:-$HP/fetch.sh}" arc
	local D="$W/fetch"; rm -rf "$D"; mkdir -p "$D/dl"
	arc="$(ls "$OUT"/dl/giflib-*.tar.gz 2> /dev/null | head -1)"; [ -n "$arc" ] || { bad "no downloaded giflib archive to serve"; return 1; }
	{ head -1 "$HP/pins.tsv"; grep '^giflib' "$HP/pins.tsv" | awk -F'\t' -v u="file://$arc" 'BEGIN{OFS="\t"} {$3 = "0" substr($3, 2); $5 = u; print}'; } > "$D/pins.tsv"
	local rc=0; FETCH_PROTO='=file' PINS="$D/pins.tsv" "$FETCH" "$D/dl" "$D/src" > "$D/log" 2>&1 || rc=$?
	[ "$rc" = 1 ] && grep -q 'FAIL: giflib: sha256' "$D/log" && [ ! -e "$D/src/giflib" ] || { bad "a wrong hash was accepted (rc $rc)"; return 1; }
	say "ok: a wrong pinned hash stops the fetch before anything is extracted"
}

check_tbd_stub() { local T="$W/tbd" rc=0
	rm -rf "$T"; mkdir -p "$T"
	printf 'exports:\n  - symbols: [ _foo, _bar ]\n' > "$T/missing.tbd"
	python3 -I "$HP/tbd_stub.py" "$T/missing.tbd" "$T/missing.out" || { bad "tbd_stub failed on missing dyld_stub_binder"; return 1; }
	[ "$(grep -ow 'dyld_stub_binder' "$T/missing.out" | wc -l | tr -d ' ')" = 1 ] || { bad "tbd_stub did not add dyld_stub_binder once"; return 1; }
	printf 'exports:\n  - symbols: [ _foo, dyld_stub_binder, _bar ]\n' > "$T/mid.tbd"
	python3 -I "$HP/tbd_stub.py" "$T/mid.tbd" "$T/mid.out" || { bad "tbd_stub failed on middle dyld_stub_binder"; return 1; }
	cmp -s "$T/mid.tbd" "$T/mid.out" || { bad "tbd_stub modified a stub that already has dyld_stub_binder"; return 1; }
	printf 'exports:\n  - other: []\n' > "$T/bad.tbd"
	python3 -I "$HP/tbd_stub.py" "$T/bad.tbd" "$T/bad.out" > /dev/null 2>&1 || rc=$?
	[ "$rc" != 0 ] || { bad "tbd_stub accepted a stub without symbols:"; return 1; }
	say "ok: tbd_stub.py adds dyld_stub_binder once when absent, skips it anywhere in symbols, and fails without symbols"
}

echo "== host_prefix: prefix $OUT/prefix"
P0="$OUT/prefix"
for c in check_layout check_install_names check_cmake check_control check_programs check_functions check_fontset check_cocotron_symbols check_headers; do
	"$c" "$P0" || { echo "FAIL: $c"; fails=$((fails + 1)); }
done
for c in check_no_inter check_uses check_fetch check_tbd_stub; do "$c" || { echo "FAIL: $c"; fails=$((fails + 1)); }; done
[ "$fails" = 0 ] || { echo "host_prefix: $fails check(s) failed"; exit 1; }

# without Rosetta the x86_64 programs and stubs are linked but not run
for a in "${ARCHS[@]}"; do rc=0; run_arch "$a" /usr/bin/true || rc=$?; [ "$rc" != 99 ] || SKIPPED="$SKIPPED $a-programs"; done
SK=""; [ -z "$SKIPPED" ] || SK=" (NOT RUN:$SKIPPED)"
[ "${1:-}" != --no-mutations ] || { echo "host_prefix: all checks passed (mutations skipped)$SK"; exit 0; }

# ---- mutations: each changes the prefix (or its recipe) and one check must catch it with rc 1; any other rc, a kill (137) or
# a pass does not count ----
echo "== mutations"
M="$W/mut"; mkdir -p "$M"
caught=0; total=0
mutant() { # mutant NAME CHECK [CHECK-ARGS...] (the mutated prefix is $M/prefix; mutate before calling)
	local name="$1"; shift; total=$((total + 1))
	"$@" > "$M/$name.out" 2>&1; local rc=$?
	if [ "$rc" = 1 ]; then caught=$((caught + 1)); echo "  caught: $name"
	else echo "  NOT CAUGHT: $name (rc $rc)"; sed 's/^/    /' "$M/$name.out" | tail -3; fi
	[ -n "${KEEP:-}" ] || rm -rf "$M"/m-* "$M"/hp-* # a rebuilt prefix is about 80 MB
}
fresh() { rm -rf "$M/prefix"; cp -R "$P0" "$M/prefix"; }
rebuild() { # rebuild NAME ENV...: a full build with a changed recipe into $M/NAME, same downloads
	local n="$1"; shift; rm -rf "$M/$n"; mkdir -p "$M/$n"; ln -s "$OUT/dl" "$M/$n/dl"
	env DL="$OUT/dl" "$@" "${RB_HP:-$HP}/build.sh" "$M/$n" > "$M/$n.log" 2>&1 || { echo "  build for $n failed"; tail -3 "$M/$n.log"; return 1; }
}

fresh; sed -i '' 's|^Cflags: -I${includedir}$|Cflags: -I${includedir}/nowhere|' "$M/prefix/lib/pkgconfig/fontconfig.pc"
mutant "fontconfig.pc points at a missing include directory" check_cmake "$M/prefix"
fresh; HB="$(head -1 "$HOSTPATHS")"; sed -i '' "s|^Cflags: \(.*\)\$|Cflags: \1 -I$HB/include|" "$M/prefix/lib/pkgconfig/dbus-1.pc"
mutant "dbus-1.pc adds a Homebrew include path" check_cmake "$M/prefix"
fresh; rm "$M/prefix/include/png.h" "$M/prefix/include/libpng16/png.h"
mutant "png.h removed" check_cmake "$M/prefix"
fresh; install_name_tool -id /usr/lib/libpng.dylib "$M/prefix/lib/libpng.dylib" 2> /dev/null
mutant "libpng install name is not the wrapper's" check_install_names "$M/prefix"
fresh; lipo -thin arm64 "$M/prefix/lib/libz.dylib" -output "$M/z.thin" && mv "$M/z.thin" "$M/prefix/lib/libz.dylib"
mutant "libz has no x86_64 slice" check_layout "$M/prefix"
fresh; rm "$M/prefix/include/dbus-1.0/dbus/dbus-types.h"
mutant "a dbus header missing" check_headers "$M/prefix"
fresh; sed -i '' 's/define JPEG_LIB_VERSION  62/define JPEG_LIB_VERSION  80/' "$M/prefix/include/jconfig.h"
mutant "jconfig.h emulates libjpeg 8" check_headers "$M/prefix"
if [ -n "${DARLING:-}" ] && [ -n "${COCOTRON:-}" ]; then
	fresh; printf 'int not_png;\n' > "$M/empty.c"; clang -target "$(tgt "${ARCHS[0]}")" -dynamiclib -nostdlib -o "$M/prefix/lib/libpng.dylib" "$M/empty.c" 2> /dev/null
	mutant "libpng exports nothing" check_cocotron_symbols "$M/prefix"
fi
# a copy of the recipe without the Inter guard, next to symlinks to the siblings of host_prefix/ that build.sh needs
mkdir -p "$M/hp-nointer"; for e in "$HP"/../*; do [ "${e##*/}" = host_prefix ] || ln -s "$(cd "$HP/.." && pwd -P)/${e##*/}" "$M/hp-nointer/${e##*/}"; done
cp -R "$HP" "$M/hp-nointer/host_prefix"; sed -i '' '/^\[ -z "\${DARLING_ROOT:-}" \]/,/exit 2; }$/d' "$M/hp-nointer/host_prefix/build.sh"
cmp -s "$HP/build.sh" "$M/hp-nointer/host_prefix/build.sh" && echo "  mutation nointer changed nothing"
mutant "build.sh without the Inter guard" check_no_inter "$M/hp-nointer/host_prefix/build.sh"

# recipe mutations: a full build with changed decisions
sed 's/^fontconfig\tFcInitLoadConfig\t/fontconfig\tFcInitLoadConfigNOT\t/' "$HP/decisions.tsv" > "$M/dec-typo.tsv"
sed '/^fontconfig\tFcInitLoadConfig\t/d' "$HP/decisions.tsv" > "$M/dec-no-initloadconfig.tsv"
{ cat "$HP/decisions.tsv"; printf 'freetype\tFT_Init_FreeType\t1\t-\t-\tmutation\tx:1\tx:1\n'; } > "$M/dec-ft.tsv"
sed 's/^\(fontconfig\tFcConfigSubstitute\t\)0/\11/' "$HP/decisions.tsv" > "$M/dec-value.tsv"
sed 's/^\(fontconfig\tFcPatternDestroy\t-\t\)0/\1-/' "$HP/decisions.tsv" > "$M/dec-guard.tsv"
# the empty FcFontSet: a recipe that answers wrongly must fail check_fontset (decisions.tsv or the generator changed)
sed 's/^\(fontconfig\tFcFontList\t\)emptyset/\10/' "$HP/decisions.tsv" > "$M/dec-listnull.tsv"
sed 's/^\(fontconfig\tFcFontSort\t\)emptyset/\10/' "$HP/decisions.tsv" > "$M/dec-sortnull.tsv"
for n in listnull sortnull; do cmp -s "$HP/decisions.tsv" "$M/dec-$n.tsv" && echo "  mutation $n changed nothing"; done
for n in listnull sortnull; do
	if rebuild "m-$n" HP_DECISIONS="$M/dec-$n.tsv"; then
		case $n in listnull) d="FcFontList answers NULL" ;; sortnull) d="FcFontSort answers NULL" ;; esac
		mutant "$d" check_fontset "$M/m-$n/prefix"
	else total=$((total + 1)); echo "  NOT CAUGHT: $n (build failed)"; fi
done
for n in nfont1 nofree; do
	# a copy of the recipe that still finds libsystem/ and the other siblings of host_prefix/
	rm -rf "$M/hp-$n"; mkdir "$M/hp-$n"; for e in "$HP"/../*; do [ "${e##*/}" = host_prefix ] || ln -s "$(cd "$HP/.." && pwd -P)/${e##*/}" "$M/hp-$n/${e##*/}"; done
	cp -R "$HP" "$M/hp-$n/host_prefix"
	case $n in
	nfont1) d="the empty set claims one font"; sed -i '' 's|return (void \*)calloc(1, 16);|void *p = calloc(1, 16); if (p) ((int *)p)[0] = 1; return p;|' "$M/hp-$n/host_prefix/gen_stubs.py" ;;
	nofree) d="FcFontSetDestroy frees nothing"; sed -i '' 's| free((void \*)a0); }| }|' "$M/hp-$n/host_prefix/gen_stubs.py" ;;
	esac
	if cmp -s "$HP/gen_stubs.py" "$M/hp-$n/host_prefix/gen_stubs.py"; then total=$((total + 1)); echo "  NOT CAUGHT: $d (the mutation changed nothing)"
	elif RB_HP="$M/hp-$n/host_prefix" rebuild "m-$n"; then
		# the leak and the wrong set must show on each architecture, not only on the first one the check looks at
		for a in "${ARCHS[@]}"; do
			if [ "$a" = "${ARCHS[${#ARCHS[@]}-1]}" ]; then KEEP=; else KEEP=1; fi
			mutant "$d ($a)" check_fontset "$M/m-$n/prefix" "$a"
		done
		KEEP=
	else total=$((total + 1)); echo "  NOT CAUGHT: $n (build failed)"; fi
done
for n in no-initloadconfig ft value guard; do
	if rebuild "m-$n" HP_DECISIONS="$M/dec-$n.tsv"; then
		case $n in
		no-initloadconfig) d="FcInitLoadConfig aborts instead of failing" ;;
		ft) d="FT_Init_FreeType returns instead of aborting" ;;
		value) d="FcConfigSubstitute returns 1" ;;
		guard) d="FcPatternDestroy takes any argument" ;;
		esac
		mutant "$d" check_functions "$M/m-$n/prefix" "$M/m-$n/gen/inv" "$HP/decisions.tsv"
	else total=$((total + 1)); echo "  NOT CAUGHT: $n (build failed)"; fi
done
mutant "decisions.tsv names a function that is not in a header" env HP_DECISIONS="$M/dec-typo.tsv" python3 -I "$HP/gen_stubs.py" "$OUT/gen/inv" "$M/gen-typo"
if [ -n "${COCOTRON:-}" ]; then
	cp -R "$HP/uses" "$M/uses"; sed -i '' '/^FcFontMatch\t/d' "$M/uses/fontconfig.txt"
	mutant "uses/fontconfig.txt lacks a name cocotron uses" check_uses "$M/uses"
fi
sed '/\[ "\$got" = "\$sha" \]/d' "$HP/fetch.sh" > "$M/fetch-nohash.sh"; chmod +x "$M/fetch-nohash.sh"
fetch_nohash() { FETCH="$M/fetch-nohash.sh" check_fetch; }
mutant "fetch.sh without the hash check" fetch_nohash
echo "host_prefix: $caught of $total mutations caught"
[ "$caught" = "$total" ] || exit 1
echo "host_prefix: all checks passed$SK"
