#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# fwbuild.py: a 3-file test framework with a resource and a backend (layout facts, no dyld needed), the capture's adversarial cases,
# two-pass links of cycles of 2 and 3 libraries, a host tool for HOST_ARCH (also as x86_64), and mutation probes.
# Env: OUT (build-macos/tests), HOST_ARCH, NO_ROSETTA=1 (leaves out what needs Rosetta, and says so). Prints "fwbuild_test OK".
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/tests}"
D="$OUT/fwbuild"
mkdir -p "$D"
FW="$REPO/src/startup/mldr/macos/fwbuild"
FX="$HERE/fwbuild"
export PYTHONDONTWRITEBYTECODE=1
# fwbuild takes the libSystem root and the libc headers as inputs, so the test uses a root that is not the private one:
# a stand-in libSystem.tbd with another install name and a header dir that only this root has
ALT="$D/altroot"
mkdir -p "$ALT/libsystem" "$ALT/include"
sed "s#/usr/lib/libSystem.B.dylib#/usr/lib/libSystemAlt.B.dylib#" "$REPO/src/startup/mldr/macos/libsystem/libSystem.tbd" > "$ALT/libsystem/libSystem.tbd"
printf '#define ALT_VALUE 7\n' > "$ALT/include/alt.h"
. "$REPO/src/startup/mldr/macos/host/host_arch.sh"  # sets HOST_ARCH or fails on an unsupported host
fail() { echo "FAIL: $*"; exit 1; }
build() { # script out libdirs...: python3 is the system one so the same line runs under arch -x86_64
	local script="$1" out="$2"; shift 2
	/usr/bin/python3 -I "$script" --libsystem "$ALT/libsystem" --darling-cmake "$REPO/cmake" --libc-include "$ALT/include" --out "$out" "$@"
}

# layout OUT: facts about OUT/root/System/Library/Frameworks/TestFw.framework, nonzero (and a message) at the first one that does not hold
layout() {
	local fw="$1/root/System/Library/Frameworks/TestFw.framework" v="$1/root/System/Library/Frameworks/TestFw.framework/Versions/A" r
	[ "$(otool -D "$v/TestFw" | tail -1)" = /System/Library/Frameworks/TestFw.framework/Versions/A/TestFw ] || { echo "install name"; return 1; }
	otool -L "$v/TestFw" | grep -qF /usr/lib/libSystemAlt.B.dylib || { echo "not linked against the libSystem root it was given"; return 1; }
	[ "$(readlink "$fw/Versions/Current")" = A ] || { echo "Versions/Current"; return 1; }
	[ "$(readlink "$fw/TestFw")" = Versions/Current/TestFw ] || { echo "top-level TestFw link"; return 1; }
	[ "$(readlink "$fw/Resources")" = Versions/Current/Resources ] || { echo "top-level Resources link"; return 1; }
	[ -f "$fw/TestFw" ] && lipo -archs "$fw/TestFw" | grep -qx "${WANT_ARCH:-arm64}" || { echo "binary through the link, ${WANT_ARCH:-arm64}"; return 1; }
	plutil -lint "$v/Resources/Info.plist" > /dev/null || { echo "Info.plist"; return 1; }
	[ "$(plutil -extract CFBundleExecutable raw "$v/Resources/Info.plist")" = TestFw ] &&
		[ "$(plutil -extract CFBundleIdentifier raw "$v/Resources/Info.plist")" = org.darlinghq.testfw ] || { echo "Info.plist keys"; return 1; }
	[ "$(cat "$v/Resources/greeting.txt")" = "hello from the resource" ] || { echo "resource"; return 1; }
	r="$v/Resources/Backends/Plug.backend/Contents"
	otool -hv "$r/MacOS/Plug" | grep -qw DYLIB || { echo "backend is not a shared dylib"; return 1; }
	[ "$(otool -D "$r/MacOS/Plug" | tail -1)" = "/System/Library/Frameworks/TestFw.framework/Versions/A/Resources/Backends/Plug.backend/Contents/MacOS/Plug" ] || { echo "backend install name"; return 1; }
	otool -L "$r/MacOS/Plug" | grep -qF "/System/Library/Frameworks/TestFw.framework/Versions/A/TestFw" || { echo "backend does not link the framework"; return 1; }
	[ "$(plutil -extract NSPrincipalClass raw "$r/Info.plist")" = PlugBackend ] || { echo "bundle Info.plist"; return 1; }
	[ "$(nm -gU "$v/TestFw" | awk '{print $3}' | LC_ALL=C sort | tr '\n' ' ')" = "_testfw_a _testfw_b " ] || { echo "exports ignored"; return 1; }
	[ "$(find "$1/work/TestFw/obj" -name '*.o' | wc -l | tr -d ' ')" = 3 ] || { echo "the excluded file was compiled"; return 1; }
	return 0
}

echo "== framework: 3 files, a resource, a bundle, one exclusion with its reason"
rm -rf "$D/fw" "$D/cy" "$D/cy2" "$D/host" "$D/rosetta"
build "$FW/fwbuild.py" "$D/fw" "$FX/fw" > "$D/fw.log" 2>&1 || { cat "$D/fw.log"; fail "framework build"; }
layout "$D/fw" || fail "framework layout"
echo "ok: install name, Versions/Current and the two top-level links, Info.plist, resource, the backend dylib linked to the framework, the exports list, 3 objects"

echo "ok: linked against the stand-in libSystem root and compiled with its header dir (alt.h), not against any built-in path"
/usr/bin/python3 -I "$FW/fwbuild.py" --out "$D/n1" "$FX/fw" > "$D/n1.log" 2>&1 && fail "built without --libsystem"
/usr/bin/python3 -I "$FW/fwbuild.py" --libsystem "$ALT/libsystem" --darling-cmake "$REPO/cmake" --out "$D/n2" "$FX/fw" > "$D/n2.log" 2>&1 && fail "built without --libc-include"
grep -q 'no --libc-include' "$D/n2.log" || fail "no --libc-include message"
mkdir -p "$D/emptyroot"
/usr/bin/python3 -I "$FW/fwbuild.py" --libsystem "$D/emptyroot" --darling-cmake "$REPO/cmake" --libc-include "$ALT/include" --out "$D/n3" "$FX/fw" > "$D/n3.log" 2>&1 && fail "built with a root that has no libSystem.tbd"
echo "ok: --libsystem and --libc-include are required, and a root without libSystem.tbd is refused"

incr_of() { # a header change must recompile its users, and an untouched tree must compile nothing
	local m="$1"; rm -rf "$m/inc"; mkdir -p "$m/inc"; cp -R "$FX/fw" "$m/inc/fw"
	build "$m/src/fwbuild.py" "$m/out" "$m/inc/fw" > /dev/null 2>&1 || { echo "build failed"; return 1; }
	build "$m/src/fwbuild.py" "$m/out" "$m/inc/fw" 2>&1 | grep -q '^TestFw: 3 sources, 0 compiled' || { echo "an untouched tree was recompiled"; return 1; }
	sleep 1; touch "$m/inc/fw/src/a.h"
	build "$m/src/fwbuild.py" "$m/out" "$m/inc/fw" 2>&1 | grep -q '^TestFw: 3 sources, 1 compiled' || { echo "a changed header did not recompile its user"; return 1; }
}
echo "== incremental builds and cfg checks"
mkdir -p "$D/incr/src"; cp "$FW"/*.py "$FW"/*.cmake "$FW"/module_warnings.txt "$D/incr/src/"; incr_of "$D/incr" > "$D/incr.log" 2>&1 || { cat "$D/incr.log"; fail "incremental build"; }
echo "ok: an untouched tree compiles nothing, a changed header recompiles only its user"
addcfg() { awk -v l="$2" '{print} /^version = A$/{print l}' "$1" > "$1.new" && mv "$1.new" "$1"; } # one more key in [library]
cfgcheck() { # name cfg-line expected: the framework fixture with one more cfg line must be refused
	local d="$D/cfg/$1"; rm -rf "$d"; mkdir -p "$d"; cp -R "$FX/fw" "$d/fw"; addcfg "$d/fw/macos.cfg" "$2"
	if build "$FW/fwbuild.py" "$d/out" "$d/fw" > "$d/log" 2>&1; then fail "cfg $1 was accepted"; fi
	grep -qF -- "$3" "$d/log" || { cat "$d/log"; fail "cfg $1: wrong message, wanted: $3"; }
}
cfgcheck stale_file 'file = src/unused.c : flags=-DX' 'for sources that are not built'
cfgcheck absolute_resource 'resource = res/greeting.txt > /etc/x' 'must stay inside Resources'
cfgcheck escaping_resource 'resource = res/greeting.txt > ../x' 'must stay inside Resources'
cfgcheck shipped_plist 'resource = res/greeting.txt > Info.plist' 'would replace Info.plist'
cfgcheck tool_for_the_guest 'arch = host' 'is built for the guest, not host'
cfgcheck unknown_key 'link = -lfoo' 'unknown key'
cfgcheck stub_key_is_gone 'stub = list' 'unknown key'
cfgcheck bad_install_name 'install_name = /usr/lib/libTestFw.dylib' 'is not <path>.framework'
d="$D/cfg/private"; rm -rf "$d"; mkdir -p "$d"; cp -R "$FX/fw" "$d/fw"
addcfg "$d/fw/macos.cfg" 'install_name = /System/Library/PrivateFrameworks/Outer.framework/Versions/A/Frameworks/TestFw.framework/Versions/A/TestFw'
build "$FW/fwbuild.py" "$d/out" "$d/fw" > "$d/log" 2>&1 || { cat "$d/log"; fail "nested private framework"; }
[ -x "$d/out/root/System/Library/PrivateFrameworks/Outer.framework/Versions/A/Frameworks/TestFw.framework/Versions/A/TestFw" ] || fail "a nested private framework is not placed by its install name"
d="$D/cfg/dotdot"; rm -rf "$d"; mkdir -p "$d"; cp -R "$FX/fw" "$d/fw"
addcfg "$d/fw/macos.cfg" 'install_name = /System/Library/Frameworks/../../../../escape.framework/Versions/A/TestFw'
build "$FW/fwbuild.py" "$d/out" "$d/fw" > "$d/log" 2>&1 && fail "an install name that leaves the root was accepted"
grep -qF 'does not stay under the root' "$d/log" || fail "dotdot install name: wrong message"
# the outer framework is built after the nested one: the nested one must survive, and the parent gets its Frameworks link
d="$D/cfg/outer"; rm -rf "$d"; mkdir -p "$d/outer"; cp -R "$FX/fw" "$d/fw"; addcfg "$d/fw/macos.cfg" 'install_name = /System/Library/PrivateFrameworks/Outer.framework/Versions/A/Frameworks/TestFw.framework/Versions/A/TestFw'
printf 'set(outer_sources o.c)\nadd_library(Outer SHARED ${outer_sources})\n' > "$d/outer/CMakeLists.txt"; echo 'int outer_fn(void) { return 1; }' > "$d/outer/o.c"
printf '[library]\nname = Outer\ntarget = Outer\nkind = framework\ninstall_name = /System/Library/PrivateFrameworks/Outer.framework/Versions/A/Outer\ncflags = -ffreestanding\n' > "$d/outer/macos.cfg"
build "$FW/fwbuild.py" "$d/out" "$d/fw" "$d/outer" > "$d/log" 2>&1 || { cat "$d/log"; fail "nested framework then its parent"; }
O="$d/out/root/System/Library/PrivateFrameworks/Outer.framework"
[ -x "$O/Versions/A/Frameworks/TestFw.framework/Versions/A/TestFw" ] && [ "$(readlink "$O/Frameworks")" = Versions/Current/Frameworks ] && [ -x "$O/Versions/A/Outer" ] || fail "the nested framework or the Frameworks link did not survive building the parent"
echo "ok: file entries must name built sources, resources stay inside Resources and cannot replace Info.plist, arch must fit kind, a nested private framework lands at its install name"

cfgcheck exclusion_without_reason 'exclude = src/c.c' 'has no reason'
cfgcheck stale_exclusion 'exclude = src/zzz.c : not a source' 'excluded but not in the CMake source list'
d="$D/cfg/bad_name"; rm -rf "$d"; mkdir -p "$d"; cp -R "$FX/fw" "$d/fw"; sed -i '' 's/^name = TestFw/name = bad name!/' "$d/fw/macos.cfg"
build "$FW/fwbuild.py" "$d/out" "$d/fw" > "$d/log" 2>&1 && fail "a library name with a space and a bang was accepted"
grep -qF 'a library name is letters' "$d/log" || { cat "$d/log"; fail "bad name: wrong message"; }
echo "ok: an exclusion needs a reason, and one that matches no listed source is stale; a library name is checked"

echo "== CMake is the reader: the adversarial cases (adv_*.txt) give CMake's own list or fail loud"
DARLING_CMAKE="$REPO/cmake" python3 -I "$FX/adv.py" || fail "adversarial cases"

arch_of() { # --arch x86_64: CMake makes the x86_64 target and takes that branch, the sources, the framework and its backend are x86_64, and the .tbd too
	local m="$1" o; rm -rf "$m/x86"; mkdir -p "$m/x86/ls"; cp -R "$FX/fw" "$m/x86/fw"
	sed 's/arm64-macos/x86_64-macos/g' "$ALT/libsystem/libSystem.tbd" > "$m/x86/ls/libSystem.tbd"
	sed 's/^target = .*/target = TestFw_@ARCH@/' "$FX/fw/macos.cfg" > "$m/x86/fw/macos.cfg"
	printf '%s\n' 'if(DARLING_ARCHS STREQUAL "x86_64")' '	add_library(TestFw_x86_64 SHARED ${testfw_sources} src/only64.c)' 'endif()' >> "$m/x86/fw/CMakeLists.txt"
	echo 'int only64; typedef char here[__x86_64__ ? 1 : -1];' > "$m/x86/fw/src/only64.c"
	o="$(/usr/bin/python3 -I "$m/src/fwbuild.py" --arch x86_64 --libsystem "$m/x86/ls" --darling-cmake "$REPO/cmake" --libc-include "$ALT/include" --out "$m/x86/out" "$m/x86/fw" 2>&1)" || { echo "$o"; return 1; }
	[ "$(ls "$m/x86/out/work/TestFw/obj" | grep -c 'only64.*\.o$')" = 1 ] || { echo "the x86_64 branch of the CMake file was not taken"; return 1; }
	[ "$(find "$m/x86/out/root" -type f \( -name TestFw -o -name Plug \) | xargs -n1 lipo -archs | sort | uniq -c | tr -s ' ')" = " 2 x86_64" ] || { echo "framework or backend is not x86_64"; return 1; }
	o="$(python3 -I -c "
import sys
sys.path.insert(0, '$m/src')
import util
util.set_guest('x86_64'); util.write_tbd('$m/x86/t.tbd', '/t', ['_a'])" 2>&1)" || { echo "$o"; return 1; }
	[ "$(grep -c 'x86_64-macos' "$m/x86/t.tbd")" = 2 ] || { echo "the .tbd names another architecture"; return 1; }
}
echo "== --arch: the guest's architecture"
mkdir -p "$D/arch/src"; cp "$FW"/*.py "$FW"/*.cmake "$FW"/module_warnings.txt "$D/arch/src/"; arch_of "$D/arch" > "$D/arch.log" 2>&1 || { cat "$D/arch.log"; fail "--arch x86_64"; }
build "$FW/fwbuild.py" "$D/noarch" --arch ppc "$FX/fw" > "$D/noarch.log" 2>&1 && fail "--arch ppc was taken"
grep -q -- '--arch ppc: a guest is one of arm64, x86_64' "$D/noarch.log" || { cat "$D/noarch.log"; fail "--arch ppc: no clear message"; }
echo "ok: x86_64 takes its own target, branch, objects, backend and .tbd; an unknown architecture is refused"

objc_of() { # objcflags reach the .m file and not the .c files next to it
	local m="$1" o; rm -rf "$m/objc"; mkdir -p "$m/objc"; cp -R "$FX/fw" "$m/objc/fw"
	sed 's/src\/c\.c/src\/d.m/' "$FX/fw/CMakeLists.txt" > "$m/objc/fw/CMakeLists.txt"
	cmp -s "$FX/fw/CMakeLists.txt" "$m/objc/fw/CMakeLists.txt" && { echo "the fixture has no src/c.c to replace"; return 1; }
	{ sed 's/^file = .*/objcflags = -DONLY_OBJC=1/' "$FX/fw/macos.cfg"; } > "$m/objc/fw/macos.cfg"
	echo 'typedef char here[ONLY_OBJC]; int testfw_c(void) { return 7; }' > "$m/objc/fw/src/d.m"
	printf '#ifdef ONLY_OBJC\n#error objcflags in a C file\n#endif\n' >> "$m/objc/fw/src/b.c"
	o="$(build "$m/src/fwbuild.py" "$m/objc/out" "$m/objc/fw" 2>&1)" || { echo "$o"; return 1; }
}
echo "== objcflags"
mkdir -p "$D/objc/src"; cp "$FW"/*.py "$FW"/*.cmake "$FW"/module_warnings.txt "$D/objc/src/"; objc_of "$D/objc" > "$D/objc.log" 2>&1 || { cat "$D/objc.log"; fail "objcflags"; }
echo "ok: objcflags reach Objective-C sources only"

echo "== two-pass link of a 2-library cycle (P needs Q, Q needs P)"
build "$FW/fwbuild.py" "$D/cy" "$FX/cycle/p" "$FX/cycle/q" > "$D/cy.log" 2>&1 || { cat "$D/cy.log"; fail "cycle build"; }
grep -q "^P: pass 1 and pass 2 export the same 2 symbols; Q match their .tbd$" "$D/cy.log" || { cat "$D/cy.log"; fail "no pass check"; }
[ "$(nm -gU "$D/cy/lib/libP.dylib" | awk '{print $3}' | tr '\n' ' ')" = "_p_fn _p_other " ] || fail "P exports"
otool -L "$D/cy/lib/libP.dylib" | grep -qF /usr/lib/libQ.dylib || fail "P does not depend on Q"
otool -L "$D/cy/lib/libQ.dylib" | grep -qF /usr/lib/libP.dylib || fail "Q does not depend on P"
otool -l "$D/cy/lib/libP.dylib" | grep -q LC_LOAD_UPWARD_DYLIB || fail "P's dependency on Q is not an upward load command"
otool -l "$D/cy/lib/libQ.dylib" | grep -q LC_REEXPORT_DYLIB || fail "Q does not re-export P"
echo "ok: P links against Q's .tbd, Q against P, P is relinked against the real Q; both passes export _p_fn _p_other and Q's exports match its .tbd"

build "$FW/fwbuild.py" "$D/cy2" "$FX/cycle2/l" "$FX/cycle2/u1" "$FX/cycle2/u2" > "$D/cy2.log" 2>&1 || { cat "$D/cy2.log"; fail "cycle with two upper libraries"; }
[ "$(otool -l "$D/cy2/lib/libL.dylib" | grep -c LC_LOAD_UPWARD_DYLIB)" = 2 ] || fail "L does not load both upper libraries as upward"
echo "ok: a library with two upward entries is linked against both .tbd files, relinked, and loads both upward"
tbd_of() { # the .tbd an upper library was linked against must equal its final exports: a tampered one is refused
	local m="$1"; cp "$D/cy/tbd/Q.tbd" "$m/Q.tbd"; sed -i '' 's/q_fn, //; s/, q_fn//' "$m/Q.tbd"
	python3 -I -c "
import sys
sys.path.insert(0, '$m/src')
import fwbuild
from util import Fail
class U: name = 'Q'; tbd = '$m/Q.tbd'; bin = '$D/cy/lib/libQ.dylib'
try:
    fwbuild.check_tbd(U)
except Fail:
    sys.exit(0)
sys.exit(1)"
}
relink_of() { # an upper library whose exports grew after its .tbd was written must fail the second pass (the links themselves are faked)
	local m="$1"; printf '%s\n' "--- !tapi-tbd" "tbd-version: 4" "targets: [ arm64-macos ]" "install-name: '/usr/lib/libU.dylib'" "exports:" \
		"  - targets: [ arm64-macos ]" "    symbols: [ _u_fn ]" "..." > "$m/U.tbd"
	python3 -I -c "
import sys
sys.path.insert(0, '$m/src')
import fwbuild
from util import Fail
fwbuild.run = lambda *a, **k: ''
fwbuild.os.replace = lambda *a: None
fwbuild.nm = lambda path, flags: ['_l_fn'] if 'L' in path else ['_u_fn', '_u_gained_later']
class L:
    name = 'L'; out = 'L'; bin = 'L'; pass1 = ['_l_fn']
    def link_args(self, *a): return []
class U: name = 'U'; tbd = '$m/U.tbd'; bin = 'U'
try:
    fwbuild.relink(L(), [U()], [])
except Fail:
    sys.exit(0)
sys.exit(1)"
}
symbols_of() { python3 -I -c "
import sys
sys.path.insert(0, '$1/src')
from util import Fail, same_symbols
same_symbols('t', ['a'], ['a'])
try:
    same_symbols('t', ['a'], ['b'])
except Fail:
    sys.exit(0)
sys.exit(1)"; }
echo "== host tool for HOST_ARCH ($HOST_ARCH here)"
build "$FW/fwbuild.py" "$D/host" "$FX/tool" > /dev/null 2>&1 || fail "host tool build"
[ "$(lipo -archs "$D/host/bin/hosttool")" = "$HOST_ARCH" ] && [ "$("$D/host/bin/hosttool")" = "$HOST_ARCH" ] || fail "host tool is not $HOST_ARCH"
echo "ok: built for $HOST_ARCH and runs"
if [ "$HOST_ARCH" != x86_64 ]; then
	rm -rf "$D/hx"; HOST_ARCH=x86_64 build "$FW/fwbuild.py" "$D/hx" "$FX/tool" > /dev/null 2>&1 || fail "HOST_ARCH=x86_64 host tool build"
	[ "$(lipo -archs "$D/hx/bin/hosttool")" = x86_64 ] || fail "HOST_ARCH in the environment did not choose the host tool's architecture"
	echo "ok: HOST_ARCH=x86_64 builds the host tool for x86_64 from an arm64 python"
	if [ "${NO_ROSETTA:-0}" = 1 ]; then echo "NOT RUN (NO_ROSETTA=1): fwbuild.py, the adversarial cases and the host tool under Rosetta"; else
	arch -x86_64 /usr/bin/true 2> /dev/null || fail "Rosetta 2 is not available: the x86_64 host build cannot be smoke-run"
	HOST_ARCH=x86_64 arch -x86_64 /usr/bin/python3 -I "$FW/fwbuild.py" --libsystem "$ALT/libsystem" --darling-cmake "$REPO/cmake" --libc-include "$ALT/include" --out "$D/rosetta" "$FX/fw" "$FX/tool" > "$D/rosetta.log" 2>&1 || { cat "$D/rosetta.log"; fail "x86_64 build under Rosetta"; }
	[ "$(lipo -archs "$D/rosetta/bin/hosttool")" = x86_64 ] && [ "$(arch -x86_64 "$D/rosetta/bin/hosttool")" = x86_64 ] || fail "x86_64 host tool"
	layout "$D/rosetta" || fail "layout from the x86_64 fwbuild"
	cmp -s "$D/fw/root/System/Library/Frameworks/TestFw.framework/Versions/A/Resources/Info.plist" "$D/rosetta/root/System/Library/Frameworks/TestFw.framework/Versions/A/Resources/Info.plist" || fail "Info.plist differs between host archs"
	DARLING_CMAKE="$REPO/cmake" arch -x86_64 /usr/bin/python3 -I "$FX/adv.py" > "$D/adv_x86.log" 2>&1 || { cat "$D/adv_x86.log"; fail "adversarial cases under an x86_64 python"; }
	echo "ok: the adversarial cases give the same lists under an x86_64 python (cmake itself is arm64 here; the host identity is fixed in the project)"
	echo "ok: fwbuild.py under Rosetta (x86_64 python and clang) builds the x86_64 host tool, which runs, and the same arm64 guest framework layout"
	fi
fi

echo "== mutation probes (each breaks fwbuild or the reader and the suite must notice)"
mutate() { # name file sed-expression check-function: a copy of fwbuild/ with one edit; the check function must fail on it
	local m="$D/mut/$1"; rm -rf "$m"; mkdir -p "$m/src" "$m/host"; cp "$REPO/src/startup/mldr/macos/host/host_arch.sh" "$m/host/"  # util.py reads ../host/host_arch.sh
	cp "$FW"/*.py "$FW"/*.cmake "$FW"/module_warnings.txt "$m/src/"
	sed -i '' -e "$3" "$m/src/$2"
	cmp -s "$FW/$2" "$m/src/$2" && fail "mutation $1 changed nothing"
	if "$4" "$m" > "$m/log" 2>&1; then fail "mutation '$1' survived the suite"; fi
	echo "ok: mutation '$1' is caught ($(head -1 "$m/log" | cut -c1-90))"
}
layout_of() { local m="$1" msg; build "$m/src/fwbuild.py" "$m/out" "$FX/fw" > "$m/build.log" 2>&1 || { echo "build failed"; return 1; }
	msg="$(layout "$m/out" 2>&1)" || { echo "layout: $msg"; return 1; }; }
mutate no_versions_current layout.py '/Versions", "Current"/d' layout_of
mutate no_top_link layout.py '/os.symlink("Versions\/Current\/" + lib.name/d' layout_of
mutate no_resources_link layout.py '/os.symlink("Versions\/Current\/Resources"/d' layout_of
mutate no_info_plist layout.py 's/^    plist(os.path.join(res, "Info.plist"), lib.name/    (lambda *a: None)(os.path.join(res, "Info.plist"), lib.name/' layout_of
mutate resource_dropped layout.py 's/for r in lib.sec.get("resource", \[\]):/for r in []:/' layout_of
mutate bundle_dropped layout.py 's/for bname in \[k for k in lib.secs if k.startswith("bundle ")\]:/for bname in []:/' layout_of
mutate file_flags_ignored fwbuild.py 's/return c + shlex.split(opts.get("flags", ""))/return c + shlex.split("")/' layout_of
mutate exports_ignored fwbuild.py 's/c += \["-Wl,-exported_symbols_list," + self.sub(e)\]/pass/' layout_of
mutate dirty_always_false fwbuild.py 's/        return any(not os.path.exists(d) or/        return False and any(not os.path.exists(d) or/' incr_of
mutate wrong_install_name fwbuild.py 's/"-install_name", self.install,/"-install_name", self.install + "x",/' layout_of
adv_of() { ADV_STOP=1 FWBUILD_DIR="$1/src" DARLING_CMAKE="$REPO/cmake" python3 -I "$FX/adv.py"; }
cycle_of() { build "$1/src/fwbuild.py" "$1/out" "$FX/cycle/p" "$FX/cycle/q" > "$1/b.log" 2>&1 || { echo "cycle build failed: $(grep -m1 "^FAIL" "$1/b.log")"; return 1; }
	grep -q 'pass 1 and pass 2 export the same 2 symbols' "$1/b.log" || { echo "the two passes do not agree on 2 symbols"; return 1; }
	otool -l "$1/out/lib/libP.dylib" | grep -q LC_LOAD_UPWARD_DYLIB || { echo "P has no upward load command"; return 1; }
	otool -l "$1/out/lib/libQ.dylib" | grep -q LC_REEXPORT_DYLIB || { echo "Q does not re-export P"; return 1; }; }
mutate reexport_dropped fwbuild.py 's/c += \["-Wl,-reexport_library," + ctx.dep(d)\]/c += [ctx.dep(d)]/' cycle_of
mutate upward_as_plain_dependency fwbuild.py 's/c += \["-Wl,-upward_library," + u for u in upward\]/c += list(upward)/' cycle_of
cycle2_of() { build "$1/src/fwbuild.py" "$1/out" "$FX/cycle2/l" "$FX/cycle2/u1" "$FX/cycle2/u2" > "$1/b.log" 2>&1 || { echo "build failed: $(grep -m1 '^FAIL' "$1/b.log")"; return 1; }; }
mutate only_the_first_upward_tbd fwbuild.py 's/l.link(objs\[l.name\], l.out, tbds)/l.link(objs[l.name], l.out, tbds[:1])/' cycle2_of
hostarch_of() { rm -rf "$1/out"; HOST_ARCH=x86_64 build "$1/src/fwbuild.py" "$1/out" "$FX/tool" > /dev/null 2>&1 && [ "$(lipo -archs "$1/out/bin/hosttool")" = x86_64 ]; }
mutate host_arch_env_ignored util.py 's/^    return os.environ.get("HOST_ARCH") or run(/    return run(/' hostarch_of
mutate upper_exports_vs_tbd_unchecked fwbuild.py 's/tbd_symbols(u.tbd), nm(u.bin, "-gU")/nm(u.bin, "-gU"), nm(u.bin, "-gU")/' tbd_of
mutate relink_skips_the_tbd_check fwbuild.py 's/^        check_tbd(u)$/        pass/' relink_of
mutate same_symbols_always_equal util.py 's/    if set(a) != set(b):/    if False:/' symbols_of
mutate capture_host_processor_is_the_machine capture.py 's/        "set(CMAKE_HOST_SYSTEM_PROCESSOR %s)" % GUEST\["processor"\],/        "",/' adv_of
mutate capture_system_processor_unset capture.py 's/ "-DCMAKE_SYSTEM_PROCESSOR=" + GUEST\["processor"\],//' adv_of
mutate capture_empty_platform_variables_are_defined capture.cmake 's/if(NOT "${${v}}" STREQUAL "")/if(TRUE)/' adv_of
mutate capture_module_warning_unpinned module_warnings.txt '/^darling_lib.cmake DARLING_LIB_ARCHS /d' adv_of
pins_enforced_of() { # with no pins at all the capture must refuse the warnings Darling's modules give
	grep -v '^[a-z_]*\.cmake ' "$1/src/module_warnings.txt" > "$1/src/pins.empty" && mv "$1/src/pins.empty" "$1/src/module_warnings.txt"
	if ADV_STOP=1 FWBUILD_DIR="$1/src" DARLING_CMAKE="$REPO/cmake" python3 -I "$FX/adv.py" > "$1/pins.log" 2>&1; then echo "unpinned module warnings were accepted"; return 1; fi
	grep -q "does not pin" "$1/pins.log" || { echo "wrong failure: $(head -c 200 "$1/pins.log")"; return 1; }
}
mutate capture_module_warning_pin_ignored capture.py 's/            if key not in pins:/            if False:/' pins_enforced_of
mutate capture_unpinned_warnings_tolerated capture.py 's/^    if new:/    if False:/' pins_enforced_of
mutate capture_archs_fixed capture.py 's/CACHE STRING "")'"'"' % GUEST\["arch"\]/CACHE STRING "")'"'"' % "x86_64"/' adv_of
mutate capture_root_variables_unchecked capture.py 's/^                if t in roots and t not in known and t not in mine:/                if False:/' adv_of
mutate capture_root_cmakelists_skipped capture.py 's/^    files = \[os.path.join(tree, "CMakeLists.txt"), os.path.join(tree, "src", "CMakeLists.txt")\]/    files = [os.path.join(tree, "src", "CMakeLists.txt")]/' adv_of
mutate capture_src_cmakelists_skipped capture.py 's/^    files = \[os.path.join(tree, "CMakeLists.txt"), os.path.join(tree, "src", "CMakeLists.txt")\]/    files = [os.path.join(tree, "CMakeLists.txt")]/' adv_of
mutate capture_parent_cmakelists_skipped capture.py 's/^    while os.path.isfile(os.path.join(d, "CMakeLists.txt")) and/    while False and/' adv_of
mutate capture_foreach_reads_count_as_assigned capture.py 's/assigned.update(a\[:a.index("IN")\] if "IN" in a else a\[:1\])/assigned.update(a)/' adv_of
mutate capture_list_reads_count_as_assigned capture.py 's/assigned.add(a\[-1\] if a\[0\].upper() in ("LENGTH", "GET", "JOIN", "FIND", "SUBLIST") else a\[1\])/assigned.add(a[1])/' adv_of
mutate capture_target_off_ignored capture.py 's/ and a\[i + 1\] not in off:/:/' adv_of
mutate capture_target_stub_not_made capture.py 's/^            lines.append("add_library(%s INTERFACE IMPORTED GLOBAL)" % m.group(2))/            pass/' adv_of
mutate capture_global_property_allow_ignored capture.py 's/props | lifted_props | off:/props:/' adv_of
mutate capture_comparison_operand_checked capture.py 's/if prev in COMPARISONS:/if False:/' adv_of
mutate capture_bare_right_operand_unchecked capture.py "s/'\"%s\"' % tok in text or/True or/" adv_of
mutate capture_matches_pattern_checked capture.py 's/if prev == "MATCHES":/if prev == "NEVER":/' adv_of
mutate capture_host_commands_allowed capture.py 's/^HOST_COMMANDS = {.*$/HOST_COMMANDS = set()/' adv_of
mutate capture_cmake_identity_unchecked capture.py 's/if (root and root in s) or (version and version in s):/if False:/' adv_of
mutate capture_drops_the_config capture.py 's/        for k, v in set_pairs(e):/        for k, v in []:/' adv_of
mutate capture_ignores_cmake_warnings capture.py 's/        elif not skipped(m.group(1)):/        elif False:/' adv_of
mutate capture_ignores_errors_after_the_first capture.py 's/    stray = \[b for b in errors if END not in b\]/    stray = []/' adv_of
mutate capture_uses_newer_policies capture.py 's/cmake_minimum_required(VERSION 3.13)/cmake_minimum_required(VERSION 3.25)/' adv_of
mutate capture_keeps_the_host_name capture.py 's/"set(CMAKE_HOST_SYSTEM_NAME Linux)",/"",/' adv_of
mutate capture_system_is_the_host capture.py 's/"-DCMAKE_SYSTEM_NAME=Linux",/"-DTP_UNUSED=1",/' adv_of
mutate capture_condition_operands_unchecked capture.py 's/ and tok not in OPERATORS else/ and tok not in OPERATORS | {"WANT_B", "Other", "add_more"} else/' adv_of
mutate capture_cfg_value_is_code capture.py 's/^    return re.sub(r.(\["\\\\$@\]).*$/    return v/' adv_of
mutate capture_sentinel_check_off capture.py 's/        if SENTINEL in s:/        if False:/' adv_of
mutate capture_sentinel_only_at_the_start capture.py 's/        if SENTINEL in s:/        if s.startswith(SENTINEL):/' adv_of
mutate capture_empty_value_stays_empty capture.py 's/ if v else SENTINEL + k//' adv_of
mutate capture_skips_the_condition_check capture.py 's/^    check_conditions(.*$/    pass/' adv_of
mutate capture_cmake_language_unchecked capture.py 's/elif c == "cmake_language":/elif c == "no_cmake_language":/' adv_of
mutate capture_build_dir_sources_allowed capture.py 's/            if s.startswith(os.path.join(out, "build") + "\/"):/            if False:/' adv_of
mutate capture_throwaway_dir_sources_allowed capture.py 's/            if s.startswith(os.path.join(out, "top") + os.sep):/            if False:/' adv_of
mutate capture_set_reason_unchecked capture.py "s/raise Fail(\"set = %s has no reason (write 'NAME=VALUE... : reason')\" % entry)/pass/" adv_of
mutate capture_off_reason_unchecked capture.py "s/raise Fail(\"off = %s has no reason (write 'NAME... : reason')\" % e)/pass/" adv_of
mutate capture_allows_generator_expressions capture.cmake 's/message(FATAL_ERROR "generator expression/message(STATUS "generator expression/' adv_of
mutate capture_object_libraries_not_expanded capture.cmake 's/^\t\t\tget_target_property(obj_sources ${obj} SOURCES)/\t\t\tset(obj_sources "")/' adv_of
mutate capture_relative_sources_not_resolved capture.cmake 's/^\t\tset(s "${dir}\/${s}")/\t\tset(s "${s}")/' adv_of
mutate capture_allows_find_package capture.cmake 's/foreach(c find_package pkg_check_modules)/foreach(c)/' adv_of
mutate capture_expanded_exists_unchecked capture.py 's/t in ("EXISTS", "IS_DIRECTORY", "IS_SYMLINK", "IS_NEWER_THAN") and/t in () and/' adv_of
mutate capture_glob_unchecked capture.py 's/elif c == "file" and a and a\[0\] in ("GLOB", "GLOB_RECURSE") and any(under(p) for p in a\[1:\]):/elif False:/' adv_of
mutate capture_target_test_unchecked capture.py 's/ and a\[i + 1\] not in made and/ and False and/' adv_of
mutate capture_global_property_unchecked capture.py 's/ and a\[a.index("PROPERTY") + 1\] not in props | lifted_props | off:/ and False:/' adv_of
mutate capture_project_name_unchecked capture.py 's/if any(re.search(r"CMAKE_PROJECT_NAME", tok) for tok in a):/if False:/' adv_of
mutate capture_outside_include_unchecked capture.py 's/^        return any(p == d or p.startswith(d + os.sep) for p in .*$/        return not os.path.realpath(path).startswith(libdir + os.sep)/' adv_of
mutate capture_nested_objects_flattened capture.cmake 's/if(o MATCHES "\\\\$<")/if(FALSE)/' adv_of
mutate capture_generated_output_in_source_dir capture.cmake 's/if(generated AND NOT EXISTS "${dir}\/${s}")/if(FALSE)/' adv_of
mutate capture_off_truth_unchecked capture.py 's/^    if wrong:/    if False:/' adv_of
mutate capture_allow_command_reason_optional capture.py 's/(execute_process|cmake_host_system_information)\\s\*:\\s\*(\\S\.\*)"/(execute_process|cmake_host_system_information)(\\s*:.*)?"/' adv_of
mutate capture_host_apple_not_unset capture.py 's/^        "unset(CMAKE_HOST_APPLE)",$/        "",/' adv_of
mutate capture_sdk_generators_run capture.cmake 's/^function(generate_sdk_framework)/function(generate_sdk_framework_x)/' adv_of
mutate arch_capture_stays_arm64 capture.py 's/CACHE STRING "")'"'"' % GUEST\["arch"\]/CACHE STRING "")'"'"' % "arm64"/' arch_of
mutate arch_tbd_stays_arm64 util.py 's/% (GUEST\["arch"\], install, GUEST\["arch"\]/% ("arm64", install, "arm64"/' arch_of
mutate arch_not_replaced_in_cfg fwbuild.py 's/x.replace("@ARCH@", GUEST\["arch"\])/x/' arch_of
mutate objcflags_ignored fwbuild.py 's/words(s, "objcflags")/[]/' objc_of
mutate objcflags_in_c fwbuild.py 's/if lang.startswith("objective-c"):/if True:/' objc_of
mutate tbd_missing_a_symbol fwbuild.py 's/write_tbd(ul.tbd, ul.install, nm(scratch, "-gU"))/write_tbd(ul.tbd, ul.install, nm(scratch, "-gU")[1:])/' cycle_of
P2='s/    run(l.link_args(objs, out, \[u.bin for u in uppers\]), "pass 2 link " + l.name)/    run(l.link_args(objs, out, [u.bin for u in uppers]) + ["-Wl,-exported_symbol,_p_fn"], "pass 2 link " + l.name)/'
mutate pass2_exports_differ fwbuild.py "$P2" cycle_of
echo "fwbuild_test OK"
