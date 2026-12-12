#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Mutation probes: each edit to a scratch copy of src/startup/mldr/macos/dyld-port and src/startup/mldr/macos must make run.sh fail.
# Output goes under $WORK (default: a new temp dir); the fetched sources in EXT are shared, never written.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
MLDR="$REPO/src/startup/mldr/macos"
EXT="${EXT:-$REPO/build-macos/dyld/ext}"
WORK="${WORK:-$(mktemp -d)}"
bad=0

probe() { # name, file (relative to the repo), sed expression
	local name="$1" file="$2" expr="$3" d="$WORK/$1"
	mkdir -p "$d/src/startup/mldr/macos"
	cp -R "$HERE" "$d/src/startup/mldr/macos/dyld-port"
	find "$MLDR" -maxdepth 1 -type f -exec cp {} "$d/src/startup/mldr/macos/" \;
	sed -i '' "$expr" "$d/$file"
	if cmp -s "$REPO/$file" "$d/$file"; then echo "FAIL probe $name: the edit changed nothing"; bad=1; return; fi
	if EXT="$EXT" OUT="$d/out" "$d/src/startup/mldr/macos/dyld-port/run.sh" > "$d/log" 2>&1; then
		echo "FAIL probe $name: run.sh still passes"; bad=1
	else
		echo "ok   probe $name: run.sh fails"
	fi
}

probe glue-status src/startup/mldr/macos/dyld-port/rt/rt_sys.c 's/void rt_start_glue_exit(int status) { _exit(status); }/void rt_start_glue_exit(int status) { (void)status; _exit(0); }/'
probe no-executable-path src/startup/mldr/macos/dyld-port/launch.c 's/"executable_path="/"executable_pat="/'
probe no-main-header src/startup/mldr/macos/dyld-port/launch.c 's/vec\[k++\] = (char \*)text_base(&prog);/vec[k++] = 0;/'
probe jump-to-program src/startup/mldr/macos/dyld-port/launch.c 's/"r"(dyld.entry)/"r"(prog.entry)/'
probe no-patch src/startup/mldr/macos/dyld-port/build.sh 's/\[ -e "\$p" \] \&\& patch/[ -e "$p" ] \&\& true/'
probe sdk-leak src/startup/mldr/macos/dyld-port/build.sh 's|SYSINC=(-nostdinc -isystem "$W/sysroot/usr/include"|SYSINC=(-nostdinc -isystem "$SDK/usr/include" -isystem "$W/sysroot/usr/include"|'
probe dylinker-slide src/startup/mldr/macos/macho_map.c 's/ || mh->filetype == MH_DYLINKER//'
probe no-unwinder src/startup/mldr/macos/dyld-port/build.sh 's/UnwindLevel1.c //'
probe guest-prefix src/startup/mldr/macos/dyld-port/launch.c 's/envp\[i\] + 6/envp[i]/'
probe gpl-header src/startup/mldr/macos/dyld-port/rt/rt.h 's|^#include <stdarg.h>|#include <stdarg.h>\n#include "../../sys_arm64.h"|'
[ "$bad" = 0 ] && echo "probes PASS" || { echo "probes FAIL"; exit 1; }
