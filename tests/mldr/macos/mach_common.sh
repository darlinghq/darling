#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Shared by the Mach tests (libsystem_mach.sh and later ones): builds the private libSystem and the launcher once through
# libsystem_run.sh's libsys_build, builds guests against it, runs them with an alarm bound, and runs mutation probes on a scratch copy.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/tests}"
MLDR="${MACHO_MAP_DIR:-$REPO/src/startup/mldr/macos}"
. "$HERE/../../../src/startup/mldr/macos/libsystem/libc/shared_cache.sh"
refuse_shared "$OUT"
mkdir -p "$OUT"
. "$HERE/../../../src/startup/mldr/macos/host/host_arch.sh"
require_host_arch arm64 "arm64-native guests run in-process (co-residence path)"
SDK="$(xcrun --show-sdk-path)"
cat > "$OUT/ent.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>com.apple.security.get-task-allow</key><true/></dict></plist>
PLIST
. "$HERE/libsystem_run.sh"
MD="$OUT/libsystem/mach"
fail=0
check() { echo "FAIL: $*"; fail=1; }
bound() { perl -e 'alarm 30; exec @ARGV' -- "$@"; } # every guest run is bounded: a mutated call may hang (rc 142)

mach_build() { # build the dylib, launcher and tbd into $MD once per run
	mkdir -p "$OUT/libsystem"
	[ "${MACH_SKIP_BUILD:-0}" = 1 ] && [ -s "$MD/libSystem.B.dylib" ] && return 0
	libsys_build mach > "$OUT/libsystem/mach.build" 2>&1 || { echo "FAIL: libsystem build"; tail -5 "$OUT/libsystem/mach.build"; exit 2; }
}
mach_guest() { # NAME SRC [clang args]: guest linked against the private libSystem stub into $MD/NAME
	local n="$1" src="$2"; shift 2
	clang -arch arm64 -O1 -fno-stack-protector -ffreestanding -fno-builtin -Wall -Werror -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains \
		-Wl,-bind_at_load -L"$MD/tbd" -lSystem -I"$HERE" "$@" "$src" -o "$MD/$n" && codesign -s - -f "$MD/$n" 2> /dev/null
}
# mach_run NAME [DYLIB] [args...]: guest under the launcher, stdout to $MD/NAME.out, status in $rc (never aborts the script)
mach_run() {
	local n="$1" dylib="${2:-$MD/libSystem.B.dylib}"; shift; shift || true
	rc=0; bound "$MD/launcher" "$MD/$n" "$dylib" "$@" > "$MD/$n.out" 2> "$MD/$n.err" || rc=$?
}
wantkv() { grep -qx "${2%%=*}=0x$(printf '%016x' "0x${2#*=}")" "$1" || return 1; }
want_all() { # FILE KEY=HEX...: 0 if every line is present; prints the first missing one
	local f="$1"; shift
	for l in "$@"; do wantkv "$f" "$l" || { echo "missing $l"; return 1; }; done
}
# mach_mutate NAME FILE SED: dylib built from a scratch copy of the source with one edit; path in $MUT. A build failure is a probe error.
mach_mutate() {
	local name="$1" file="$2" expr="$3" src="$OUT/libsystem/msrc_$1"
	rm -rf "$src"; cp -R "$LIBSYS_DIR" "$src"
	sed -i '' -e "$expr" "$src/$file"
	cmp -s "$LIBSYS_DIR/$file" "$src/$file" && { echo "FAIL: probe $name changed nothing"; exit 6; }
	mkdir -p "$OUT/libsystem/mm_$name"
	"$src/build.sh" "$src" "$OUT/libsystem/mm_$name" > "$OUT/libsystem/mm_$name.build" 2>&1 || { echo "FAIL: probe $name did not build (probe error)"; tail -3 "$OUT/libsystem/mm_$name.build"; exit 6; }
	MUT="$OUT/libsystem/mm_$name/libSystem.B.dylib"
}
# mach_no_strays: no launcher or helper of ours may outlive the tests
mach_no_strays() {
	local s r; r="$(cd "$OUT" && pwd -P)/" # a program started through a resolved path
	s="$(ps -axww -o pid=,command= | awk -v o="$OUT/" -v r="$r" '{ p = $1; sub(/^ *[0-9]+ +/, ""); if (index($0, o) == 1 || index($0, r) == 1) print p, $0 }')"
	[ -z "$s" ] || { echo "FAIL: stray processes: $s"; exit 3; }
}
