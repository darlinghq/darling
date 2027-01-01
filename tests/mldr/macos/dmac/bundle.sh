#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# dmac run on .app bundles. Part 1 (no engine): Info.plist reading and every refusal, through --print-engine.
# Part 2: a bundle around each arch's libSystem-linked guest (the inputs libsys.sh uses) runs like its executable.
# Env: ENGINES, OUT, DMAC, REQUIRE, X86 I386 PPC ARM64_LIBC (as in libsys.sh), PART (plist: part 1, run: part 2, all: both).
set -uo pipefail
PART="${PART:-all}"; case "$PART" in plist|run|all) ;; *) echo "FAIL: PART must be plist, run or all"; exit 2;; esac
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../.." && pwd)"
ENG="${ENGINES:-$REPO/build-macos}"
OUT="${OUT:-$REPO/build-macos/dmac}/bundle"
X86="${X86:-$ENG/x86guest}"; I386="${I386:-$ENG/i386guest}"; PPCG="${PPC:-$ENG/ppcguest}"; ALIBC="${ARM64_LIBC:-$ENG/dyld/out/libc}"
DMAC="${DMAC:-$(env -u OUT "$REPO/src/startup/mldr/macos/dmac/build.sh" | tail -1)}"
rm -rf "$OUT"; mkdir -p "$OUT" && OUT="$(cd "$OUT" && pwd -P)" || exit 2
bad=0; skipped=()
. "$HERE/host_engines.sh"
skip() { echo "SKIP $1: $2"; skipped+=("$1"); }
lim() { perl -e 'alarm 30; exec @ARGV' -- "$@"; }

HEAD='<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">'
python3 -I "$REPO/src/startup/mldr/emu/fex/macos/mkguest.py" "$OUT/x64" --format x86_64
# mk NAME PLIST_BODY [EXEC_NAME]: NAME.app with that plist (HEAD + body + </plist>) and a Mach-O at Contents/MacOS/EXEC_NAME
mk() {
	local b="$OUT/$1.app"; mkdir -p "$b/Contents/MacOS"
	printf '%s%s</plist>\n' "$HEAD" "$2" > "$b/Contents/Info.plist"
	[ -z "${3:-}" ] || cp "$OUT/x64" "$b/Contents/MacOS/$3"
}
# mkb NAME CASE [EXEC_NAME]: NAME.app whose Info.plist is bplist_gen.py's CASE (plistlib FMT_BINARY or hand-laid bytes)
PYPL=python3; python3 -I -c 'import plistlib' 2> /dev/null || PYPL=/usr/bin/python3
mkb() { mk "$1" "" "${3:-}"; "$PYPL" -I "$HERE/bplist_gen.py" "$2" "$OUT/$1.app/Contents/Info.plist" || { echo "FAIL: bplist_gen.py $2"; bad=1; }; }
exe() { printf '<dict><key>CFBundleExecutable</key><string>%s</string></dict>' "$1"; }
# ok LABEL BUNDLE_ARG WANT_EXEC_NAME: dmac resolves BUNDLE_ARG (trailing '/' dropped) to BUNDLE_ARG/Contents/MacOS/NAME,
# the guest's argv[0], followed by the guest's own arguments
ok() {
	local out; out="$(lim "$DMAC" run --print-engine "$2" a1 2> "$OUT/err")"; local rc=$?
	local want="${2%/}/Contents/MacOS/$3"
	if [ "$rc" = 0 ] && [ "$(printf '%s\n' "$out" | grep -xF -A1 "arg $want" | tail -1)" = "arg a1" ]; then echo "ok: $1"
	else echo "FAIL: $1 rc=$rc: $(cat "$OUT/err") $(printf '%s' "$out" | tr '\n' ' ')"; bad=1; fi
}
# no NAME MSG: dmac refuses the bundle with 71 and a dmac: message containing MSG, and starts nothing
no() {
	lim "$DMAC" run --engines /nonexistent "$OUT/$1.app" > /dev/null 2> "$OUT/err"; local rc=$?
	if [ "$rc" = 71 ] && grep -q "^dmac: .*$2" "$OUT/err"; then echo "ok: refuses $1 (71)"; else echo "FAIL: $1 rc=$rc want 71 '$2': $(cat "$OUT/err")"; bad=1; fi
}

if [ "$PART" != run ]; then
mk plain "$(exe tool)" tool; ok plain "$OUT/plain.app" tool
ok trailing-slash "$OUT/plain.app/" tool
ln -s plain.app "$OUT/link.app"; ok "symlinked bundle keeps its own path" "$OUT/link.app" tool
mk bom "$(exe tool)" tool; { printf '\xef\xbb\xbf'; cat "$OUT/bom.app/Contents/Info.plist"; } > "$OUT/bom.plist"; mv "$OUT/bom.plist" "$OUT/bom.app/Contents/Info.plist"; ok "UTF-8 byte order mark" "$OUT/bom.app" tool
mk decoy '<dict><key>CFBundleExecutableX</key><string>decoy</string><key>CFBundleExecutable</key><string>tool</string></dict>' tool; ok "longer key is not the key" "$OUT/decoy.app" tool
mk utf8 "$(exe 'caf&#xE9;-&#x20AC;-&#x1F600;')" "$(printf 'caf\xc3\xa9-\xe2\x82\xac-\xf0\x9f\x98\x80')"; ok "2-, 3- and 4-byte UTF-8 references" "$OUT/utf8.app" "$(printf 'caf\xc3\xa9-\xe2\x82\xac-\xf0\x9f\x98\x80')"
deep() { local i o="" c=""; for ((i = 0; i < $1; i++)); do o="$o<array>"; c="</array>$c"; done; printf '<dict><key>A</key>%s%s<key>CFBundleExecutable</key><string>tool</string></dict>' "$o" "$c"; }
mk deep64 "$(deep 64)" tool; ok "values nested 64 deep (the limit)" "$OUT/deep64.app" tool
mk keys '<dict><!-- c --><key>CFBundleName</key><string>x</string><key>Nested</key><dict><key>CFBundleExecutable</key><string>decoy</string></dict><key>List</key><array><string>CFBundleExecutable</string><true/></array><key>Flag</key><false/><key>CFBundleExecutable</key> <string>to<!-- split -->ol</string></dict>' tool
ok keys "$OUT/keys.app" tool
mk entity "$(exe 'a&amp;b&#46;&#x41;')" 'a&b.A'; ok entity "$OUT/entity.app" 'a&b.A'

mkdir -p "$OUT/noplist.app/Contents/MacOS"; no noplist "no Contents/Info.plist"
# binary plists (bplist00)
u16="$(printf 'caf\xc3\xa9-\xe2\x82\xac-\xf0\x9f\x98\x80')"
mk ctrl "$(exe 'a&#27;[2Jb&#155;c')"; no ctrl 'Contents/MacOS/a?\[2Jb?c: No such file' # XML: ESC, and U+009B as C2 9B
mkb bplain plain tool; ok "binary plist" "$OUT/bplain.app" tool
mkb butf16 utf16 "$u16"; ok "binary plist, UTF-16BE name with a surrogate pair" "$OUT/butf16.app" "$u16"
mkb blong longname "$(printf 't%.0s' {1..20})"; ok "binary plist, extended string count (20)" "$OUT/blong.app" "$(printf 't%.0s' {1..20})"
mkb blong2 longname2 "$(printf 'u%.0s' {1..200})"; ok "binary plist, 2-byte extended string count (200)" "$OUT/blong2.app" "$(printf 'u%.0s' {1..200})"
mkb bdecoy decoy tool; ok "binary plist, decoy keys and nested values" "$OUT/bdecoy.app" tool
mkb bmany manykeys tool; ok "binary plist, 301 keys, 2-byte references" "$OUT/bmany.app" tool
mkb bkey16 utf16key tool; ok "binary plist, UTF-16BE key" "$OUT/bkey16.app" tool
mkb btwice twice tool; no btwice "appears twice"
mkb bmissing missing tool; no bmissing "CFBundleExecutable is missing"
mkb bemptydict emptydict tool; no bemptydict "CFBundleExecutable is missing"
mkb bnotstr notstring tool; no bnotstr "CFBundleExecutable is not a string"
mkb bnotstr2 notstring2 tool; no bnotstr2 "CFBundleExecutable is not a string"
mkb brootlist rootlist tool; no brootlist "top-level value is not a dict"
mkb brootstr rootstr tool; no brootstr "top-level value is not a dict"
mkb bkeyint keyint tool; no bkeyint "key in the top-level dict is not a string"
mkb bempty empty; no bempty "'' is not a file name"
mkb bdotdot dotdot; no bdotdot "'..' is not a file name"
mkb bslash slash; no bslash "'a/b' is not a file name"
mkb bnul nul; no bnul "holds a NUL"
mkb bnul16 nul16; no bnul16 "holds a NUL"
mkb bhigh high; no bhigh "byte above 0x7f"
mkb blonehigh lonehigh; no blonehigh "lone high surrogate"
mkb blonehigh2 lonehigh_end; no blonehigh2 "lone high surrogate"
mkb blonelow lonelow; no blonelow "lone low surrogate"
mkb btoolong toolong; no btoolong "CFBundleExecutable is too long"
mkb bname255 name255 "$(printf 't%.0s' {1..255})"; ok "binary plist, name of 255 bytes (the longest)" "$OUT/bname255.app" "$(printf 't%.0s' {1..255})"
mkb bname256 name256; no bname256 "CFBundleExecutable is too long"
mkb bctrl ctrl; no bctrl "Contents/MacOS/a?\[2Jb?: No such file"
mkb bversion version; no bversion "unsupported binary plist version"
mkb bmagic magic; no bmagic "unsupported binary plist version"
for c in short short2 osz0 osz9 rsz0 rsz9 tab_low tab_high tab_wrap nobj0 nobj_big nobj_wrap top_big ref_big off_low off_high dict_count dict_count2 ext_bad ext_cut ext_big str_cut str16_cut; do
	case "$c" in
	short|short2) m="not a bplist00 file";; osz*) m="offset size in the trailer";; rsz*) m="reference size in the trailer";;
	tab_*) m="offset table is outside the file";; nobj*) m="object count does not fit";; top_big) m="top object is out of range";;
	ref_big) m="reference out of range";; off_*) m="object offset out of range";; dict_count*) m="dict runs past the offset table";;
	ext_bad) m="bad extended count";; ext_cut|ext_big|str_cut|str16_cut) m="runs past the offset table";; esac
	mkb "b$c" "$c" tool; no "b$c" "$m"
done
# every case again through dmac_bundle.c built with ASan and UBSan, each in an exact-size heap buffer (a mutant that reads
# past the file but still refuses it is caught here; a missing sanitizer runtime fails)
if OUT="$OUT" PYPL="$PYPL" "$HERE/bplist_unit.sh" > "$OUT/unit.out" 2>&1; then cat "$OUT/unit.out"; else cat "$OUT/unit.out"; bad=1; fi
mk missing '<dict><key>CFBundleName</key><string>x</string></dict>' tool; no missing "CFBundleExecutable is missing"
mk nestedonly '<dict><key>Sub</key><dict><key>CFBundleExecutable</key><string>tool</string></dict></dict>' tool; no nestedonly "CFBundleExecutable is missing"
mk emptydict '<dict/>' tool; no emptydict "CFBundleExecutable is missing"
mk notstring '<dict><key>CFBundleExecutable</key><array><string>tool</string></array></dict>' tool; no notstring "is not a <string>"
mk twice "$(exe tool | sed 's|</dict>||')<key>CFBundleExecutable</key><string>tool</string></dict>" tool; no twice "appears twice"
mk dotdot "$(exe ..)"; no dotdot "'..' is not a file name"
mk dot "$(exe .)"; no dot "'.' is not a file name"
mk slash "$(exe ../../x64)"; no slash "is not a file name"
mk emptyname '<dict><key>CFBundleExecutable</key><string/></dict>'; no emptyname "'' is not a file name"
mk noexec "$(exe tool)"; no noexec "Contents/MacOS/tool: No such file or directory"
mk badent "$(exe 'a&foo;')"; no badent "unknown entity"
mk nul "$(exe 'a&#0;')"; no nul "out of range"
mk cdata "$(exe '<![CDATA[tool]]>')"; no cdata "CDATA"
mk dtd "" tool; printf '<!DOCTYPE plist [<!ENTITY x "tool">]><plist><dict><key>CFBundleExecutable</key><string>&x;</string></dict></plist>' > "$OUT/dtd.app/Contents/Info.plist"; no dtd "internal subset"
mk trailing "$(exe tool)" tool; printf '<dict/>' >> "$OUT/trailing.app/Contents/Info.plist"; no trailing "content after </plist>"
mk unterminated "" tool; printf '%s<dict><key>CFBundleExecutable</key><string>tool' "$HEAD" > "$OUT/unterminated.app/Contents/Info.plist"; no unterminated "Info.plist"
# symlinks out of the bundle: the executable, Contents/MacOS, Contents and Info.plist each resolve outside
mk out-exec "$(exe tool)"; ln -s "$OUT/x64" "$OUT/out-exec.app/Contents/MacOS/tool"; no out-exec "Contents/MacOS/tool resolves outside the bundle"
mk out-macos "$(exe x64)"; rmdir "$OUT/out-macos.app/Contents/MacOS"; ln -s "$OUT" "$OUT/out-macos.app/Contents/MacOS"; no out-macos "resolves outside the bundle"
mk out-plist-src "$(exe tool)" tool; mk out-plist "" tool; ln -sf "$OUT/out-plist-src.app/Contents/Info.plist" "$OUT/out-plist.app/Contents/Info.plist"; no out-plist "Info.plist resolves outside the bundle"
mk decoyonly '<dict><key>CFBundleExecutableX</key><string>tool</string></dict>' tool; no decoyonly "CFBundleExecutable is missing"
mk deep65 "$(deep 65)" tool; no deep65 "nested too deeply"
mk surrogate "$(exe 'a&#xD800;')"; no surrogate "out of range"
mk nulbyte "" tool; printf '%s<dict><key>CFBundleExecutable</key><string>tool\0x</string></dict></plist>' "$HEAD" > "$OUT/nulbyte.app/Contents/Info.plist"; no nulbyte "NUL byte"
mk mismatch '<dict><key>A</key><array></dict><key>CFBundleExecutable</key><string>tool</string></dict>' tool; no mismatch "mismatched close tag"
mk lone "" tool; printf '%s<' "$HEAD" > "$OUT/lone.app/Contents/Info.plist"; no lone "unterminated tag"
mk big "$(exe tool)" tool; head -c 1100000 /dev/zero | tr '\0' ' ' >> "$OUT/big.app/Contents/Info.plist"; no big "not a regular file of at most 1 MiB"
mk fifoplist "" tool; rm "$OUT/fifoplist.app/Contents/Info.plist"; mkfifo "$OUT/fifoplist.app/Contents/Info.plist"; no fifoplist "not a regular file of at most 1 MiB"
mk fifoexec "$(exe tool)"; mkfifo "$OUT/fifoexec.app/Contents/MacOS/tool"; no fifoexec "Contents/MacOS/tool is not a regular file"
mk direxec "$(exe tool)"; mkdir "$OUT/direxec.app/Contents/MacOS/tool"; no direxec "Contents/MacOS/tool is not a regular file"
# a sibling whose name starts with the bundle's: the containment compare needs the '/' after the bundle path
mkdir -p "$OUT/pre.app2/MacOS"; cp "$OUT/x64" "$OUT/pre.app2/MacOS/tool"; mk pre "$(exe tool)"; rmdir "$OUT/pre.app/Contents/MacOS"
ln -s ../../pre.app2/MacOS "$OUT/pre.app/Contents/MacOS"; no pre "Contents/MacOS/tool resolves outside the bundle"
mkdir -p "$OUT/out-contents.app"; ln -s "$OUT/plain.app/Contents" "$OUT/out-contents.app/Contents"; no out-contents "Info.plist resolves outside the bundle"
# a directory that is not named .app is not a bundle: dmac reads it as a file and fails with 68, as before
mkdir -p "$OUT/notabundle"; "$DMAC" run "$OUT/notabundle" > /dev/null 2>&1; rc=$?
[ "$rc" = 68 ] && echo "ok: a plain directory is still PROG unreadable (68)" || { echo "FAIL: plain directory rc=$rc want 68"; bad=1; }
fi

# Part 2: bundle B around guest G; `dmac run B ARGS` and `dmac run <B's executable> ARGS` agree on status,
# stdout and the engine banner (native: all of stderr, the launcher prints no banner; ppcg_host prints a per-run window address), and the status is the row's
banner() { grep -E '^(fex_host|ppcg_host): host arch=' "$1" | head -1; }
same_err() { if [ "$1" = "$HOST_ARCH" ]; then cmp -s "$2" "$3"; else [ -n "$(banner "$2")" ] && [ "$(banner "$2")" = "$(banner "$3")" ]; fi; }
erow() { # ARCH NAME STATUS GUEST OPT VAL [ARG...]
	local arch="$1" name="$2" want="$3" g="$4" opt="$5" val="$6"; shift 6
	local b="$OUT/$arch-$name.app"; mkdir -p "$b/Contents/MacOS"; cp -p "$g" "$b/Contents/MacOS/$name"
	exe "$name" | { printf '%s' "$HEAD"; cat; echo '</plist>'; } > "$b/Contents/Info.plist"
	local x r1 r2; x="$(cd "$b/Contents/MacOS" && pwd -P)/$name"
	(cd "$OUT" && lim env -i PATH=/usr/bin:/bin "$DMAC" run --engines "$ENG" "$opt" "$val" "$b" "$@" > "$b.1.out" 2> "$b.1.err" < /dev/null); r1=$?
	(cd "$OUT" && lim env -i PATH=/usr/bin:/bin "$DMAC" run --engines "$ENG" "$opt" "$val" "$x" "$@" > "$b.2.out" 2> "$b.2.err" < /dev/null); r2=$?
	if [ "$r1" = "$want" ] && [ "$r2" = "$want" ] && [ -s "$b.1.out" ] && cmp -s "$b.1.out" "$b.2.out" && same_err "$arch" "$b.1.err" "$b.2.err"; then
		echo "ok: $arch $name.app (status $want, same stdout and $([ "$arch" = "$HOST_ARCH" ] && echo stderr || echo banner) as its executable)"
	else echo "FAIL: $arch $name.app rc=$r1/$r2 want $want: $(tail -2 "$b.1.err" | tr '\n' ' ')"; bad=1; fi
}
if [ "$PART" != plist ]; then
for p in "x86_64:$X86" "i386:$I386" "ppc:$PPCG"; do
	a="${p%%:*}"; d="${p#*:}"; e="$ENG/fex/fex_host"; [ "$a" = ppc ] && e="$ENG/ppc/build/ppcg_host"
	if why="$(no_engine "$a")"; then skip "$a" "$why"; continue; fi
	if [ "$a" = "$HOST_ARCH" ]; then skip "$a" "no $a guest dyld is built yet"; continue; fi
	if [ ! -x "$e" ] || [ ! -f "$d/g/hello" ] || [ ! -f "$d/lib/libSystem.B.dylib" ]; then skip "$a" "the engine and the $a guest harness (see libsys.sh)"; continue; fi
	if [ "$a" = ppc ]; then erow "$a" hello 7 "$d/g/hello" --libsystem "$d/lib/libSystem.B.dylib" 7
	else erow "$a" hello 7 "$d/g/hello" --libsystem "$d/lib/libSystem.B.dylib" 0 7; fi
done
if why="$(no_engine arm64)"; then skip arm64 "$why"
elif [ ! -x "$ENG/dyld/out/test/launch" ] || [ ! -f "$ALIBC/root/app/libc_misc" ]; then skip arm64 "dyld-port/run.sh and libc.sh"
else # libc_misc writes in its work dir, so it gets a copy: the inputs stay as built and runs can overlap
	R="$(cd "$ALIBC/root" && pwd -P)"; cp -pR "$ALIBC/work" "$OUT/work"; erow arm64 libc_misc 9 "$R/app/libc_misc" --root "$R" "$OUT/work" first second; fi
fi

if [ "${#skipped[@]}" -gt 0 ]; then echo "SKIPPED: ${skipped[*]}"; else echo "SKIPPED: none"; fi
for a in ${skipped[@]+"${skipped[@]}"}; do case ",${REQUIRE:-}," in *",$a,"*) echo "FAIL: $a is required but its inputs are not built"; bad=1;; esac; done
exit $bad
