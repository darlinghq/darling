#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Mutation probes: each edit to a scratch copy of src/startup/mldr/macos/dyld-port and src/startup/mldr/macos must make run.sh fail.
# Output goes under $WORK (default: a new temp dir). The fetched sources in EXT and MUSL are shared by all scratch trees and only read
# there; a missing one is fetched by the control run.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
MLDR="$REPO/src/startup/mldr/macos"
EXT="${EXT:-$REPO/build-macos/dyld/ext}"
MUSL="${MUSL:-$REPO/build-macos/musl}" # the default in a scratch tree is inside it, so each would fetch its own
WORK="${WORK:-$(mktemp -d)}"
bad=0

scratch() { # DIR: what run.sh reads, copied
	local d="$1"
	[ ! -e "$d" ] || { echo "FAIL: $d exists, WORK must be empty"; exit 1; }
	mkdir -p "$d/src/startup/mldr/macos"
	cp "$REPO"/src/startup/mldr/{loader.h,fat_slice.c,fat_slice.h} "$d/src/startup/mldr/" # macho_map.c includes them
	cp -R "$HERE" "$d/src/startup/mldr/macos/dyld-port"
	find "$MLDR" -maxdepth 1 -type f -exec cp {} "$d/src/startup/mldr/macos/" \;
	cp -R "$MLDR/libsystem" "$d/src/startup/mldr/macos/libsystem"
	cp -R "$MLDR/host" "$d/src/startup/mldr/macos/host"
	mkdir -p "$d/tests/mldr/macos" # run.sh checks the launcher imports, which reads the two Mach suites
	cp "$REPO"/tests/mldr/macos/{libsystem_hello.c,launcher_imports.sh,mach_m3.sh,mach_m4.sh} "$d/tests/mldr/macos/"
}
run_scratch() { SKIP_MACH_STEP=1 EXT="$EXT" MUSL="$MUSL" OUT="$1/out" "$1/src/startup/mldr/macos/dyld-port/run.sh" > "$1/log" 2>&1; }

probe() { # name, expected text in run.sh's log (one per line if either will do), file (relative to the repo), sed expression [, second file, second expression]
	local name="$1" pat="$2" want="${2//$'\n'/ or }" file="$3" expr="$4" d="$WORK/$1"
	scratch "$d"
	sed -i '' "$expr" "$d/$file"
	if cmp -s "$REPO/$file" "$d/$file"; then echo "FAIL probe $name: the edit changed nothing"; bad=1; return; fi
	if [ -n "${6:-}" ]; then
		sed -i '' "$6" "$d/$5"
		if cmp -s "$REPO/$5" "$d/$5"; then echo "FAIL probe $name: the second edit changed nothing"; bad=1; return; fi
	fi
	if run_scratch "$d"; then
		echo "FAIL probe $name: run.sh still passes"; bad=1
	elif ! grep -aqF -e "$pat" "$d/log"; then
		echo "FAIL probe $name: run.sh failed, but not with '$want'"; bad=1
	else
		echo "ok   probe $name: run.sh fails with '$want'"
	fi
}

# a probe means something only if the same tree passes unchanged
scratch "$WORK/control"
run_scratch "$WORK/control" || { echo "FAIL: the scratch tree itself fails, see $WORK/control/log"; tail -5 "$WORK/control/log"; exit 1; }

probe glue-status "FAIL rc=0 want 7" src/startup/mldr/macos/dyld-port/rt/rt_sys.c 's/void rt_start_glue_exit(int status) { _exit(status); }/void rt_start_glue_exit(int status) { (void)status; _exit(0); }/'
probe no-executable-path "FAIL rc=99 want 0" src/startup/mldr/macos/dyld-port/launch.c 's/"executable_path="/"executable_pat="/'
probe no-main-header "FAIL rc=139 want 0" src/startup/mldr/macos/dyld-port/launch.c 's/vec\[k++\] = (char \*)text_base(&prog);/vec[k++] = 0;/'
probe jump-to-program $'FAIL rc=139 want 0\nFAIL rc=142 want 0' src/startup/mldr/macos/dyld-port/launch.c 's/HA_ABI_JUMP(vec, dyld.entry)/HA_ABI_JUMP(vec, prog.entry)/'
probe no-patch "FAIL rc=134 want 0" src/startup/mldr/macos/dyld-port/build.sh 's/\[ -e "\$p" \] \&\& patch/[ -e "$p" ] \&\& true/'
probe sdk-leak "these objects read Xcode SDK headers" src/startup/mldr/macos/dyld-port/build.sh 's|SYSINC=(-nostdinc -isystem "$W/sysroot/usr/include"|SYSINC=(-nostdinc -isystem "$SDK/usr/include" -isystem "$W/sysroot/usr/include"|'
probe dylinker-slide "launcher: segment outside guest window" src/startup/mldr/macos/macho_map.c 's/ || mh->filetype == MH_DYLINKER//'
probe no-unwinder "symbol(s) not found" src/startup/mldr/macos/dyld-port/cxxrt-sources.sh 's/UnwindLevel1.c //'
probe guest-prefix "FAIL: no dyld statistics" src/startup/mldr/macos/dyld-port/launch.c 's/envp\[i\] + 6/envp[i]/'
probe gpl-header "FAIL rt " src/startup/mldr/macos/dyld-port/rt/rt.h 's|^#include <stdarg.h>|#include <stdarg.h>\n#include "../../sys_arm64.h"|'
P2=src/startup/mldr/macos/dyld-port/patches/0002-confine-loads-to-the-root.patch
probe no-root-patch "FAIL: neg_host: want dyld's refusal" src/startup/mldr/macos/dyld-port/build.sh 's#patches/\*.patch#patches/0001*.patch#'
probe no-pre-open-gate "FAIL: neg_host: want dyld's refusal" $P2 's/(gLinkContext.rootPaths != NULL) \&\& !pathUnderRoot(path) )/(gLinkContext.rootPaths != NULL) \&\& 0 )/'
probe no-post-open-check "FAIL: neg_symlink" $P2 's/|| !pathUnderRoot(opened) )/|| 0 )/'
probe root-var-misnamed "FAIL: hello through the private libSystem" src/startup/mldr/macos/dyld-port/launch.c 's/"DYLD_ROOT_PATH="/"DYLD_ROOT_PATHS="/'
probe wrong-root "FAIL: hello through the private libSystem" src/startup/mldr/macos/dyld-port/launch.c 's|abs_path(root, rootvar + 15)|abs_path("/usr", rootvar + 15)|'
probe root-not-canonical "FAIL: root through a symlink" src/startup/mldr/macos/dyld-port/launch.c 's|abs_path(root, rootvar + 15);|{ char *d = rootvar + 15; for (const char *c = root; (*d++ = *c++);) ; }|'
probe host-dyld-env-passes "FAIL: host DYLD_*" src/startup/mldr/macos/dyld-port/launch.c 's|if (has_prefix(envp\[i\], "DYLD_")) continue;||'
probe guest-root-allowed "GUEST_DYLD_ROOT_PATH accepted" src/startup/mldr/macos/dyld-port/launch.c 's|macho_die("the root is set only by --root");|(void)0;|'
probe checker-blind "selftest: foreign text was accepted" src/startup/mldr/macos/dyld-port/deps_regions.py 's/raise AssertionError("foreign executable region/pass  # raise AssertionError("foreign executable region/'
probe no-sibling-component-check "FAIL: neg_sibling" $P2 's/ \&\& (path\[len\] == .\/.) )/ )/'
probe colon-check-off "FAIL: colon root" src/startup/mldr/macos/dyld-port/launch.c 's/macho_die("root contains a colon")/(void)0/'
probe root-halt-off "FAIL: colon root" $P2 's/^+\(.*\)halt("DYLD_ROOT_PATH contains a non-absolute path\\n");/+\1{ gLinkContext.rootPaths = NULL; break; }/' src/startup/mldr/macos/dyld-port/launch.c 's/macho_die("root contains a colon")/(void)0/'
[ "$bad" = 0 ] && echo "probes PASS" || { echo "probes FAIL"; exit 1; }
