#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# tests/coreaudio/dhb/dhb.sh [--only link] [--tsan|--asan] [--arch arm64|x86_64] [--mutants]: builds the libdarlinghost backend of CoreAudio
# (src/CoreAudio/CoreAudio/darlinghost/) with the HAL sources it stands on, against the scripted provider of dhb_fake.h, and runs dhb_test.
# Host program, no Darling needed; the host's CoreFoundation serves the few string calls. Exits 1 if a check failed.
set -uo pipefail
D="$(cd "$(dirname "$0")" && pwd)"; REPO="$(cd "$D/../../.." && pwd)"
CA="$REPO/src/CoreAudio/CoreAudio"; DH="$REPO/src/desktop-integration/darlinghost/include"
ONLY=; SAN=; ARCH=$(uname -m); MUT=0
while [ $# -gt 0 ]; do case "$1" in --only) ONLY=$2; shift ;; --tsan) SAN="-fsanitize=thread" ;; --asan) SAN="-fsanitize=address,undefined -fno-sanitize-recover=all" ;; --arch) ARCH=$2; shift ;; --mutants) MUT=1 ;; *) echo "usage: dhb.sh [--only link] [--tsan|--asan] [--arch A] [--mutants]" >&2; exit 2 ;; esac; shift; done
# a forked child of the test makes threads: TSan would end it (and it sees nothing in a child); symbols are not needed
export TSAN_OPTIONS="${TSAN_OPTIONS:+$TSAN_OPTIONS:}die_after_fork=0:symbolize=0"; export ASAN_OPTIONS="${ASAN_OPTIONS:+$ASAN_OPTIONS:}symbolize=0"
# every entry of the device has its child guard (grep case)
"$(dirname "$0")/forkguard.sh" >/dev/null || { "$(dirname "$0")/forkguard.sh"; exit 1; }
W=$(mktemp -d "${TMPDIR:-/tmp}/dhb.XXXXXX"); trap 'rm -rf "$W"' EXIT
build() { # $1 output, $2 the CoreAudio source directory (the mutants use a copy)
	local ca=$2 src=("$2/AudioHardwareImpl.cpp" "$2/AudioHardwareStream.cpp" "$2/AudioHardwareListenerRegistry.cpp" "$D/dhb_test.cpp" "$D/dhb_streams.cpp" "$D/dhb_deaths.cpp" "$D/dhb_races.cpp" "$D/dhb_times.cpp" "$D/dhb_life.cpp" "$D/dhb_dev.cpp") f
	for f in "$ca"/darlinghost/*.cpp; do case "$f" in */DHApiReal.cpp) ;; *) src+=("$f") ;; esac; done # the test has its own DHGetApi
	clang++ -arch "$ARCH" -std=c++17 -O1 -g -Wall -Wextra -Wno-unused-parameter -Wno-error=unused-variable -Werror -DDH_TEST_HOOKS $SAN -I"$REPO/src/CoreAudio/include" \
		-I"$REPO/src/frameworks/CoreServices/include" -I"$ca" -I"$ca/darlinghost" -I"$DH" -I"$D" -framework CoreFoundation "${src[@]}" -o "$1"
}
# the product has none of the test hooks: the backend compiled WITHOUT -DDH_TEST_HOOKS must not mention DHGetHooks or std::bad_alloc (which only throwInStart throws)
product_hooks() { # $1 the CoreAudio source directory; prints why it is not clean
	local f o n=0 bad=0
	for f in "$1"/darlinghost/*.cpp; do
		o="$W/product-$n.o"; n=$((n + 1))
		clang++ -arch "$ARCH" -std=c++17 -O1 -Wall -Wextra -Wno-unused-parameter -Werror -I"$REPO/src/CoreAudio/include" -I"$REPO/src/frameworks/CoreServices/include" -I"$1" -I"$1/darlinghost" -I"$DH" -I"$D" -c "$f" -o "$o" 2> "$W/product.log" || { echo "$f does not build as product: $(head -1 "$W/product.log")"; bad=1; continue; }
		nm "$o" | grep -E "DHGetHooks|bad_alloc" | head -2 | sed "s|^|$(basename "$f") has |" | grep . && bad=1
	done
	return $bad
}
if product_hooks "$CA" > "$W/product.txt"; then echo "ok   the product build has no test hook (no DHGetHooks, no bad_alloc)"; else echo "FAIL the product build has a test hook"; cat "$W/product.txt"; exit 1; fi
build "$W/t" "$CA" 2> "$W/build.log" || { echo "FAIL build"; head -20 "$W/build.log"; exit 1; }
"$W/t" $ONLY; rc=$?
if [ $MUT = 1 ]; then
	# Each planted defect: a sed edit of one backend file, a build, and the named check must fail.
	mutant() { # name, file, sed expression, the check that must be red, the section of dhb_test that has it
		[ -z "${MUTNAME:-}" ] || case "$1" in *"$MUTNAME"*) ;; *) return 0;; esac # MUTNAME=stall: only defects with that word in the name
		[ -z "${MUTSEC:-}" ] || [ "$5" = "$MUTSEC" ] || return 0 # MUTSEC=streams: only the defects of that section
		rm -rf "$W/m"; cp -R "$CA" "$W/m"
		sed "$3" "$W/m/darlinghost/$2" > "$W/m/darlinghost/$2.new" && mv "$W/m/darlinghost/$2.new" "$W/m/darlinghost/$2"
		cmp -s "$CA/darlinghost/$2" "$W/m/darlinghost/$2" && { echo "FAIL mutant $1: the edit changed nothing"; rc=1; return; }
		if [ "$4" = "@product" ]; then # a hook that reaches the product build must turn product_hooks red (no test build needed)
			if product_hooks "$W/m" > /dev/null; then echo "FAIL mutant $1: the product check stays green"; rc=1; else echo "ok   mutant $1: the product check is red"; fi; return
		fi
		if [ "$4" = "@forkguard" ]; then # the guard list: an entry without its guard must turn forkguard.sh red (no build needed)
			if "$D/forkguard.sh" "$W/m/darlinghost" > /dev/null; then echo "FAIL mutant $1: forkguard.sh stays green"; rc=1; else echo "ok   mutant $1: forkguard.sh is red"; fi; return
		fi
		if ! build "$W/tm" "$W/m" 2> "$W/mb.log"; then echo "FAIL mutant $1: does not build"; head -3 "$W/mb.log"; rc=1; return; fi
		perl -e 'alarm 120; exec @ARGV' "$W/tm" ${ONLY:-$5} > "$W/mo.log" 2> /dev/null; mrc=$?
		if [ "$4" = "@hang" ]; then # a defect that must hang: the run is ended by the alarm (status 142), no other end counts
			if [ $mrc = 142 ]; then echo "ok   mutant $1: hangs (ended by the alarm)"; else echo "FAIL mutant $1: did not hang (status $mrc)"; rc=1; fi; return
		fi
		if grep -q "^FAIL $4" "$W/mo.log"; then echo "ok   mutant $1: red at '$4'"; else echo "FAIL mutant $1: '$4' stays green"; rc=1; fi
	}
	. "$D/dhb_mutants.sh"
fi
exit $rc
