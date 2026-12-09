#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# The checks of the ppc-fat-slice test, run in the guest on the files build.sh made:
#
#   darling shell /Volumes/SystemRoot/<path>/run.sh /Volumes/SystemRoot/<path of the output directory>
#
# They are about which half of a universal binary runs (Mac OS X, Rosetta): the regular choice, the architecture
# preferences of posix_spawn, the exec affinity (sysctl.proc_exec_affinity), arch(1) and Launch Services
# (LSArchitecturePriority, LSPrefersPPC, LSRequiresNativeExecution and the user's "Open using Rosetta" setting).
# The checks of the PowerPC half need a build with DARLING_EMU_GUESTS ppc; without it they are skipped, and the
# checks of the Intel halves (the same ones that Mac OS X 10.14 and macOS 26 give the same answers to) run.
# Prints "PASS, 0 failures" and exits with 0 when everything holds.
D=${1:?usage: run.sh <directory of the files of build.sh>}
fails=0
native=x86_64

ok() { echo "PASS: $1"; }
bad() { echo "FAIL: $1 (got: $2, expected: $3)"; fails=$((fails + 1)); }

# expect <description> <expected value of arch=> <command...>: the architecture the last program of the command prints
expect() {
	local what=$1 want=$2 got
	shift 2
	got=$("$@" 2>&1 | sed -n 's/^arch=//p' | tail -1)
	if [ "$got" = "$want" ]; then ok "$what"; else bad "$what" "$got" "$want"; fi
}

# expect_line <description> <expected line> <command...>: the line must be in the output
expect_line() {
	local what=$1 want=$2 out
	shift 2
	out=$("$@" 2>&1)
	if printf '%s\n' "$out" | grep -qx -- "$want"; then ok "$what"; else bad "$what" "$out" "$want"; fi
}

# expect_failure <description> <text the message has> <command...>: the command fails and says so
expect_failure() {
	local what=$1 text=$2 out rc
	shift 2
	out=$("$@" 2>&1)
	rc=$?
	if [ $rc -ne 0 ] && printf '%s' "$out" | grep -q -- "$text"; then ok "$what"; else bad "$what" "$rc $out" "failure with $text"; fi
}

have_ppc=0
if "$D/thin.ppc" >/dev/null 2>&1; then have_ppc=1; fi

# ---- the regular choice: the native half of a universal file, whatever the parent
expect "the regular choice of a universal file is the native architecture" $native "$D/fat"
expect "the regular choice without the PowerPC half" $native "$D/fat-nonppc"
expect "an Intel parent of the other architecture starts the native half" $native "$D/thin.i386" spawn "$D/fat" -
expect "execv by an i386 parent starts the native half" $native "$D/thin.i386" exec "$D/fat"

# ---- posix_spawn binary preferences
expect "preference i386" i386 "$D/thin.x86_64" spawn "$D/fat" i386
expect "preference x86_64" x86_64 "$D/thin.x86_64" spawn "$D/fat" x86_64
expect "preferences i386, x86_64: the first" i386 "$D/thin.x86_64" spawn "$D/fat" i386,x86_64
expect "preferences x86_64, i386: the first" x86_64 "$D/thin.x86_64" spawn "$D/fat" x86_64,i386
expect "CPU_TYPE_ANY alone is the regular choice" $native "$D/thin.x86_64" spawn "$D/fat" any
expect_line "no entry of the list in the file: EBADARCH" "spawn=86" "$D/thin.x86_64" spawn "$D/fat-nonppc" ppc
expect "an unmatched entry, then a matched one" i386 "$D/thin.x86_64" spawn "$D/fat-nonppc" ppc,i386
expect "an unmatched entry, then CPU_TYPE_ANY" $native "$D/thin.x86_64" spawn "$D/fat-nonppc" ppc,any
expect "a file that is not universal ignores the preferences" i386 "$D/thin.x86_64" spawn "$D/thin.i386" ppc

if [ $have_ppc = 1 ]; then
	expect "preference ppc" ppc "$D/thin.x86_64" spawn "$D/fat" ppc
	expect "preferences ppc, i386: ppc" ppc "$D/thin.x86_64" spawn "$D/fat" ppc,i386
	expect "preferences i386, ppc: i386" i386 "$D/thin.x86_64" spawn "$D/fat" i386,ppc
	expect "preferences ppc, CPU_TYPE_ANY: ppc" ppc "$D/thin.x86_64" spawn "$D/fat" ppc,any
	expect "a universal file of ppc and i386 with the preference ppc" ppc "$D/thin.x86_64" spawn "$D/fat-ppc" ppc
	expect "a universal file of ppc and i386 without preferences" i386 "$D/thin.x86_64" spawn "$D/fat-ppc" -

	# ---- a PowerPC parent: the programs it starts stay PowerPC when they have a PowerPC half (Rosetta's behaviour)
	expect "ppc parent: posix_spawn of a universal file" ppc "$D/thin.ppc" spawn "$D/fat" -
	expect "ppc parent: an explicit preference wins" i386 "$D/thin.ppc" spawn "$D/fat" i386
	expect "ppc parent: execv" ppc "$D/thin.ppc" exec "$D/fat"
	expect "ppc parent: fork and execv" ppc "$D/thin.ppc" forkexec "$D/fat"
	expect "ppc parent: a universal file without the PowerPC half" $native "$D/thin.ppc" forkexec "$D/fat-nonppc"
	expect "ppc parent: a program that is not universal" x86_64 "$D/thin.ppc" spawn "$D/thin.x86_64" -

	# ---- the exec affinity
	expect "exec affinity ppc" ppc "$D/thin.x86_64" affinity ppc "$D/fat"
	expect "exec affinity i386" i386 "$D/thin.x86_64" affinity i386 "$D/fat"
	expect "exec affinity ppc, file without ppc: a preference only" $native "$D/thin.x86_64" affinity ppc "$D/fat-nonppc"
fi
expect "exec affinity i386 (Intel only)" i386 "$D/thin.x86_64" affinity i386 "$D/fat-nonppc"

# ---- arch(1)
expect "arch -i386" i386 arch -i386 "$D/fat"
expect "arch -x86_64" x86_64 arch -x86_64 "$D/fat"
expect "arch -arch i386" i386 arch -arch i386 "$D/fat"
expect "arch -i386 -x86_64: the first" i386 arch -i386 -x86_64 "$D/fat"
expect "arch -x86_64 -i386: the first" x86_64 arch -x86_64 -i386 "$D/fat"
expect "arch -32" i386 arch -32 "$D/fat"
expect "arch -64" x86_64 arch -64 "$D/fat"
expect "ARCHPREFERENCE" i386 env ARCHPREFERENCE=i386 arch "$D/fat"
expect_failure "arch of an unknown architecture" "Unknown architecture: foo" arch -foo "$D/fat"
# a file that is not universal is started whatever the list says (macOS 26; Mac OS X 10.14 refuses it)
expect "arch -i386 of a thin x86_64 program" x86_64 arch -i386 "$D/thin.x86_64"
if [ $have_ppc = 1 ]; then
	expect "arch -ppc" ppc arch -ppc "$D/fat"
	expect "arch -arch ppc" ppc arch -arch ppc "$D/fat"
	expect "arch -ppc -i386: the first" ppc arch -ppc -i386 "$D/fat"
	expect "arch -i386 -ppc: the first" i386 arch -i386 -ppc "$D/fat"
	expect "ARCHPREFERENCE ppc,i386" ppc env ARCHPREFERENCE=ppc,i386 arch "$D/fat"
	expect_failure "arch -ppc of a file without the PowerPC half" "Bad CPU type in executable" arch -ppc "$D/fat-nonppc"
else
	expect_failure "arch -ppc without PowerPC support" "Unknown architecture: ppc" arch -ppc "$D/fat"
fi

# ---- Launch Services
if [ "${LS_TESTS:-1}" = 1 ]; then
	W=$(mktemp -d /tmp/ppc-fat-slice.XXXXXX)
	trap 'rm -rf "${W:?}"' EXIT
	# mkapp <name> <binary> <extra plist entries>
	mkapp() {
		local n=$1 bin=$2 extra=$3
		mkdir -p "${W:?}/$n.app/Contents/MacOS"
		cp "$bin" "$W/$n.app/Contents/MacOS/$n"
		cat > "$W/$n.app/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>$n</string>
<key>CFBundleIdentifier</key><string>test.ppcfat.$n</string>
<key>CFBundleName</key><string>$n</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>LSUIElement</key><true/>
$extra
</dict></plist>
PLIST
	}
	priority() { printf '<key>LSArchitecturePriority</key><array>'; for a in "$@"; do printf '<string>%s</string>' "$a"; done; printf '</array>'; }
	# launches the application and waits for what it logs
	launched() {
		local n=$1 i
		open -n "${W:?}/$n.app" --args log "$W/$n.out" >"$W/$n.open" 2>&1
		for i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20; do
			[ -s "$W/$n.out" ] && break
			sleep 1
		done
		sed -n 's/^arch=//p' "$W/$n.out" 2>/dev/null
	}
	# ls_expect <name> <binary> <expected> <plist entries>
	ls_expect() {
		local n=$1 got
		mkapp "$n" "$2" "$4"
		got=$(launched "$n")
		if [ "$got" = "$3" ]; then ok "Launch Services: $n"; else bad "Launch Services: $n" "$got" "$3"; fi
	}

	ls_expect plain "$D/fat" $native ""
	ls_expect pri_i386_x64 "$D/fat" i386 "$(priority i386 x86_64)"
	ls_expect pri_x64_i386 "$D/fat" x86_64 "$(priority x86_64 i386)"
	ls_expect pri_i386 "$D/fat" i386 "$(priority i386)"
	ls_expect pri_unknown "$D/fat" i386 "$(priority bogus i386)"
	ls_expect pri_thin_other "$D/thin.i386" i386 "$(priority x86_64)"
	ls_expect native_only "$D/fat" $native "<key>LSRequiresNativeExecution</key><true/>"
	ls_expect native_i386 "$D/fat" i386 "<key>LSRequiresNativeExecution</key><true/>$(priority i386 x86_64)"
	if [ $have_ppc = 1 ]; then
		ls_expect pri_ppc "$D/fat" ppc "$(priority ppc)"
		ls_expect pri_ppc_i386 "$D/fat" ppc "$(priority ppc i386)"
		ls_expect pri_i386_ppc "$D/fat" i386 "$(priority i386 ppc)"
		ls_expect prefers_ppc "$D/fat" ppc "<key>LSPrefersPPC</key><true/>"
		ls_expect native_ppc_i386 "$D/fat" i386 "<key>LSRequiresNativeExecution</key><true/>$(priority ppc i386)"
		ls_expect native_prefers_ppc "$D/fat" $native "<key>LSRequiresNativeExecution</key><true/><key>LSPrefersPPC</key><true/>"
		ls_expect thin_ppc "$D/thin.ppc" ppc ""

		# the user's "Open using Rosetta" setting, in either direction
		mkapp userset "$D/fat" ""
		defaults write com.apple.LaunchServices LSOpenUsingRosetta -dict test.ppcfat.userset -bool true
		got=$(launched userset)
		if [ "$got" = ppc ]; then ok "Launch Services: the user's Open using Rosetta setting"; else bad "Launch Services: the user's Open using Rosetta setting" "$got" ppc; fi
		mkapp userclear "$D/fat" "<key>LSPrefersPPC</key><true/>"
		defaults write com.apple.LaunchServices LSOpenUsingRosetta -dict test.ppcfat.userclear -bool false
		got=$(launched userclear)
		if [ "$got" = $native ]; then ok "Launch Services: the user's setting overrides LSPrefersPPC"; else bad "Launch Services: the user's setting overrides LSPrefersPPC" "$got" $native; fi
		defaults delete com.apple.LaunchServices LSOpenUsingRosetta

		# LSRequiresNativeExecution refuses an application that has only PowerPC code
		mkapp ppconly "$D/thin.ppc" "<key>LSRequiresNativeExecution</key><true/>"
		got=$(launched ppconly)
		if [ -z "$got" ]; then ok "Launch Services: LSRequiresNativeExecution refuses a PowerPC-only application"; else bad "Launch Services: LSRequiresNativeExecution refuses a PowerPC-only application" "$got" "no launch"; fi
	fi
fi

if [ $fails -ne 0 ]; then
	echo "$fails check(s) failed"
	exit 1
fi
echo "PASS, 0 failures"
