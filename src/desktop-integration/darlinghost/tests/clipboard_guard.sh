#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# A guest under dh-run, without a sandbox, cannot look up the Mac's clipboard service, whose name is also that of Darling's own.
# Usage: clipboard_guard.sh BINDIR (dh-run and dh-provider of tools/build_host.sh). Prints "ok"/"FAIL" lines, ends 1 on any FAIL.
HERE=$(cd "$(dirname "$0")" && pwd); BIN=$1; T=$(mktemp -d) || exit 2; trap 'rm -rf "$T"' EXIT; bad=0
clang -O1 -Wall -Wextra -I"$HERE/../provider" "$HERE/lookup_guest.c" "$HERE/../provider/dh_bootstrap_raw.c" -o "$T/guest" || exit 2
N=com.apple.pasteboard.1; C=com.apple.system.notification_center; U=org.darlinghq.no-such-name
printf '%s\n' $N $N.mach $C > "$T/list"
# These guests are Mac programs without a window, so launch's first_window.sh cannot start them: a home and a temporary folder of their own, set here.
mkdir "$T/home" "$T/tmp"; export HOME=$T/home CFFIXED_USER_HOME=$T/home TMPDIR=$T/tmp/
check() { if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: '$2', not '$3'"; bad=1; fi; }
run() { "$BIN/dh-run" --offscreen --provider "$BIN/dh-provider" "$@" -- "$T/guest" $N $N.mach $C $U 2> "$T/err" | awk '{print $2}' | tr '\n' ' '; }
check "control: outside dh-run the Mac gives the clipboard's port" "$("$T/guest" --mac $N | awk '{print $2}')" found
check "no list: every name of the Mac is refused" "$(run)" "refused refused refused refused "
check "a list with the clipboard on it: still refused, and the other listed name is found" "$(run --allowlist "$T/list")" "refused refused found refused "
exit $bad
