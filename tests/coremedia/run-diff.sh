#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# run-diff.sh [--sanitize] [--archs "arm64 x86_64"] [--update [--accept-os-version]]
# Runs diff_cases.c against Darling's CoreMedia and CoreVideo objects (over Apple's CoreFoundation) and against
# Apple's own frameworks, and compares the two outputs. The cases are the ones the tests of tests/src do not reach.
#
# The differences are pinned exactly in expected_diffs.txt (scope, D or K, text): D is a line Darling prints that
# Apple's output does not have, K is a key Apple prints that Darling does not. A difference that changes, appears or
# disappears fails, and known_diff_causes.txt must say why each key differs. Keys that are not compared at all are
# listed, with the reason, in diff_cases.c.
#
# Apple's output depends on the macOS version: the pins say which one they come from. On another version the
# comparison is not judged: the script says how many differences it did not judge and exits 77 (a skip), but a build,
# binding or crash error still fails. --update rewrites the pins for this version, and refuses when they come from
# another one unless --accept-os-version is given. cm_public_stubs.txt, the CoreMedia functions that the SDK declares
# and CoreMedia.c only stubs out, works the same way by SDK version; a listed name that is no longer a stub
# but still defined only prints a note, so that implementing a function needs no change here.
# Environment: see common.sh, and COREMEDIA_FAKE_OS_VERSION and COREMEDIA_FAKE_SDK_VERSION to test the above.
. "$(dirname "${BASH_SOURCE[0]}")/common.sh"

update= accept_version=
while [ $# -gt 0 ]; do
	case $1 in
	--sanitize) COREMEDIA_SANITIZE=1; cflags="$cflags $sanitize_flags" ;;
	--archs) COREMEDIA_ARCHS=$2; shift ;;
	--update) update=1 ;;
	--accept-os-version) accept_version=1 ;;
	*) echo "usage: $0 [--sanitize] [--archs ARCHS] [--update [--accept-os-version]]" >&2; exit 2 ;;
	esac
	shift
done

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

# has_cause <key>: known_diff_causes.txt lines are "<key glob> | <cause>". A glob holds no brackets.
has_cause() {
	local key=$1 pattern
	while IFS= read -r pattern; do
		pattern=${pattern%% | *}
		case $pattern in \#* | '') continue ;; esac
		# shellcheck disable=SC2053
		[[ $key == $pattern ]] && return 0
	done <"$here/known_diff_causes.txt"
	return 1
}

# actual_diffs <darling output> <apple output>: the D and K lines, tab separated, sorted.
actual_diffs() {
	{
		comm -23 <(sort -u "$1") <(sort -u "$2") | awk '{ print "D\t" $0 }'
		comm -13 <(sed 's/: .*//' "$1" | sort -u) <(sed 's/: .*//' "$2" | sort -u) | awk '{ print "K\t" $0 }'
	} | sort
}

pinned_os=$(sed -n 's/^# macOS \(.*\)/\1/p' "$here/expected_diffs.txt")
this_os=$(os_version)
if [ -z "$update" ] && ! [[ $pinned_os =~ ^[0-9]+\.[0-9]+$ ]]; then
	fail "expected_diffs.txt has no valid \"# macOS major.minor\" line"
fi

compare() { # compare <arch> <darling output> <apple output>
	local arch=$1 actual=$work/actual_$arch expected=$work/expected_$arch kind line key d k
	actual_diffs "$2" "$3" >"$actual"
	cp "$actual" "$work/pinned_$arch.txt"
	d=$(grep -c '^D' "$actual")
	k=$(grep -c '^K' "$actual")
	echo "$arch: $(wc -l <"$2" | tr -d ' ') lines; Darling prints $d lines that Apple's output lacks, Apple prints $k keys that Darling lacks"
	[ -z "$update" ] || return 0
	if [ "$pinned_os" != "$this_os" ]; then
		echo "pins are from macOS $pinned_os, this is $this_os: $((d + k)) differences not judged"
		not_judged="$not_judged $arch differences from Apple's output,"
		return 0
	fi
	awk -F'\t' -v arch="$arch" '$1 == "all" || $1 == arch { print $2 "\t" $3 }' "$here/expected_diffs.txt" |
		sort >"$expected"
	if ! diff "$expected" "$actual" >"$work/diff_$arch"; then
		fail "$arch: the differences from Apple's output are not the pinned ones (< pinned, > now):"
		sed -n 's/^\([<>]\) \(.*\)/DIFFERS \1 \2/p' "$work/diff_$arch" | cut -c1-200 | head -40
	fi
	while IFS=$'\t' read -r kind line; do
		key=$line
		[ "$kind" = D ] && key=${line%%: *}
		has_cause "$key" || fail "$arch: no cause in known_diff_causes.txt for $kind: $key"
	done <"$actual"
}

# The names Darling's CoreMedia.c stubs out (a function with no arguments returning void*), and the part of them
# that the SDK's CoreMedia headers declare. Both are host-side lookups; the list file holds only names.
check_stubs() {
	local sdk stubs=$work/stubs public=$work/public listed=$work/listed pinned_sdk this_sdk
	grep -ohE '^void\* CM[A-Za-z0-9_]*\(void\)' "$frameworks/CoreMedia/src/CoreMedia.c" | sed -e 's/^void\* //' \
		-e 's/(void)$//' | sort -u >"$stubs"
	grep -v '^#' "$here/cm_public_stubs.txt" | sort -u >"$listed"
	if ! [ -s "$stubs" ]; then
		fail "found no stubs in CoreMedia.c: has their form changed?"
		return
	fi
	if [ -n "$(comm -13 "$stubs" "$listed")" ]; then
		nm -gU "$objs"/*.o 2>/dev/null | sed -n 's/^[0-9a-f]* T _//p' | sort -u >"$work/defined"
		if [ -n "$(comm -13 "$stubs" "$listed" | comm -23 - "$work/defined")" ]; then
			fail "listed in cm_public_stubs.txt but not defined any more: $(comm -13 "$stubs" "$listed" | comm -23 - "$work/defined" | head -5 | tr '\n' ' ')"
			return
		fi
		echo "note: no longer a stub, can leave cm_public_stubs.txt: $(comm -13 "$stubs" "$listed" | tr '\n' ' ')"
		comm -12 "$stubs" "$listed" >"$listed.left" && mv "$listed.left" "$listed"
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

for arch in $(host_archs); do
	echo "== $arch: Darling objects and Apple frameworks${COREMEDIA_SANITIZE:+ (ASan, UBSan)}"
	objs=$work/objs_$arch
	build_objects "$arch" "$objs" || { fail "$arch: Darling objects do not build"; continue; }
	par "$cc" -arch "$arch" $cflags $includes "$here/diff_cases.c" "$objs"/*.o $frameworks_link \
		-o "$work/cases_dar_$arch"
	par "$cc" -arch "$arch" -O1 -w "$here/diff_cases.c" -framework CoreMedia -framework CoreVideo \
		$frameworks_link -o "$work/cases_apple_$arch"
	par_wait || { fail "$arch: diff_cases does not link"; continue; }
	check_binding "$work/cases_dar_$arch" "$arch diff_cases"
	run_test 60 "$work/cases_dar_$arch" >"$work/dar_$arch.txt" 2>"$work/dar_$arch.err" ||
		fail "$arch: the Darling run failed"
	run_test 60 "$work/cases_apple_$arch" >"$work/apple_$arch.txt" 2>&1 || fail "$arch: the Apple run failed"
	compare "$arch" "$work/dar_$arch.txt" "$work/apple_$arch.txt"
done
check_stubs

if [ -n "$update" ] && [ $failures -eq 0 ]; then
	if [ ! -f "$work/pinned_arm64.txt" ] || [ ! -f "$work/pinned_x86_64.txt" ]; then
		echo "--update needs both arm64 and x86_64"
		exit 1
	fi
	if [ -n "$pinned_os" ] && [ "$pinned_os" != "$this_os" ] && [ -z "$accept_version" ]; then
		echo "the pins are from macOS $pinned_os, this is $this_os: --update would replace them; give --accept-os-version to do so"
		exit 1
	fi
	a=$work/pinned_arm64.txt x=$work/pinned_x86_64.txt
	{
		echo "# macOS $this_os"
		echo "# Written by run-diff.sh --update. Fields: scope (all, arm64 or x86_64), D or K, text."
		comm -12 "$a" "$x" | awk '{ print "all\t" $0 }'
		comm -23 "$a" "$x" | awk '{ print "arm64\t" $0 }'
		comm -13 "$a" "$x" | awk '{ print "x86_64\t" $0 }'
	} >"$here/expected_diffs.txt"
	echo "expected_diffs.txt: $(grep -vc '^#' "$here/expected_diffs.txt") lines"
fi
finish run-diff
