#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# run-diff.sh: pins the CoreMedia functions that the SDK declares and Darling's CoreMedia.c only stubs out
# (cm_public_stubs.txt), so that a stub becoming real, or a new public stub, is noticed and the list updated. The list
# is from one SDK version: on another, new public stubs are not judged (exit 77), but a listed name that is no longer
# a stub always fails.
# Environment: see common.sh, and COREMEDIA_FAKE_SDK_VERSION to test the above.
. "$(dirname "${BASH_SOURCE[0]}")/common.sh"

# os_version, sdk_version: major.minor, as the pins record them.
os_version() {
	local v=${COREMEDIA_FAKE_OS_VERSION:-$(sw_vers -productVersion)}
	echo "$v" | cut -d. -f1,2
}
sdk_version() {
	local v=$COREMEDIA_FAKE_SDK_VERSION
	[ -n "$v" ] || v=$(plutil -extract Version raw -o - "$(xcrun --show-sdk-path 2>/dev/null)/SDKSettings.plist" 2>/dev/null)
	echo "$v" | cut -d. -f1,2
}

# The names Darling's CoreMedia.c stubs out (a function with no arguments returning void*), and the part of them
# that the SDK's CoreMedia headers declare. Both are host-side lookups; the list file holds only names.
check_stubs() {
	local sdk stubs=$work/stubs public=$work/public listed=$work/listed pinned_sdk this_sdk
	grep -ohE '^void\* CM[A-Za-z0-9_]*\(void\)' "$frameworks/CoreMedia/src/CoreMedia.c" | sed -e 's/^void\* //' \
		-e 's/(void)$//' | sort -u >"$stubs"
	grep -v '^#' "$here/cm_public_stubs.txt" | sort -u >"$listed"
	if [ -n "$(comm -13 "$stubs" "$listed")" ]; then
		fail "listed in cm_public_stubs.txt but no longer a stub: $(comm -13 "$stubs" "$listed" | head -5 | tr '\n' ' ')"
		return
	fi
	pinned_sdk=$(sed -n 's/^# SDK \(.*\)/\1/p' "$here/cm_public_stubs.txt")
	this_sdk=$(sdk_version)
	if ! [[ $pinned_sdk =~ ^[0-9]+\.[0-9]+$ ]]; then
		fail "cm_public_stubs.txt has no valid \"# SDK major.minor\" line"
		return
	fi
	if [ "$pinned_sdk" != "$this_sdk" ]; then
		echo "stub list is from SDK $pinned_sdk, this is ${this_sdk:-unknown}: new public stubs not judged"
		not_judged="$not_judged public stubs,"
		return
	fi
	sdk=$(xcrun --show-sdk-path 2>/dev/null)/System/Library/Frameworks/CoreMedia.framework/Headers
	grep -ohE '\bCM[A-Za-z0-9_]+\b' "$sdk"/*.h | sort -u | comm -12 - "$stubs" >"$public"
	if ! diff "$public" "$listed" >"$work/stubs.diff"; then
		fail "public CoreMedia stubs differ from cm_public_stubs.txt (< now, > listed):"
		head -20 "$work/stubs.diff"
	else
		echo "stubs: $(wc -l <"$public" | tr -d ' ') public CoreMedia functions are still stubs, as listed"
	fi
}

check_stubs
finish run-diff
