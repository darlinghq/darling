#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# machsrv and the launchd job calls of upstream liblaunch (MIG ids 402 to 404), tested through the in-tree libbootstrap.c and the
# stubs that mig makes from the in-tree job.defs, never the Mac's liblaunch. Each test runs for the host's arm64 and, under Rosetta,
# for x86_64, at -O2. Planted defects: each must be caught by the test that names it. Usage: machsrv_job.sh [ARCH...]
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/tests}/machsrv_job"; SRC="${MACHSRV_DIR:-$REPO/src/startup/mldr/macos/machsrv}"
LL="${LIBLAUNCH_DIR:-$REPO/src/launchd/liblaunch}"; LD_SRC="$REPO/src/launchd/src"
mkdir -p "$OUT"
ARCHS=("$@"); [ "${#ARCHS[@]}" -gt 0 ] || ARCHS=(arm64 x86_64)
bound() { perl -e 'alarm 60; exec @ARGV' -- "$@"; }
fail=0; check() { echo "FAIL: $*"; fail=1; }

# gen ARCH: jobUser.c and job.h from the in-tree job.defs for that arch, in $OUT/ARCH
gen() {
	mkdir -p "$OUT/$1"
	(cd "$OUT/$1" && mig -arch "$1" -I"$LL" -I"$LD_SRC" -user jobUser.c -header job.h -server /dev/null -sheader /dev/null "$LL/job.defs")
}
# cc ARCH ARGS...: -O2, warnings are errors; the include paths of the launchd sources, without libdispatch's core.h
cc_() { local a="$1"; shift; clang -arch "$a" -O2 -Wall -Werror -fblocks -DDARLING_NO_LIBDISPATCH -I"$OUT/$a" -I"$LL" -I"$LD_SRC" "$@"; }

echo "== the privileged look-up of libbootstrap.c"
for A in "${ARCHS[@]}"; do
	gen "$A"
	uid() { # NAME MODE DEFINE LIBBOOTSTRAP_DIR: builds the stand-in test against that libbootstrap.c
		# the generated stub of look_up2 is renamed, so that the stand-in's is the one libbootstrap.c calls
		cc_ "$A" -Dvproc_mig_look_up2=generated_look_up2 -c "$OUT/$A/jobUser.c" -o "$OUT/$A/jobUser_r.o" || return 99
		cc_ "$A" $3 -I"$4" "$OUT/$A/jobUser_r.o" "$HERE/machsrv_job_uid.c" "$4/libbootstrap.c" -o "$OUT/$A/$1" || return 99
		bound arch -"$A" "$OUT/$A/$1" "$2" > "$OUT/$A/$1.out" 2>&1
	}
	uid uid_host host -DDARLING_HOST_XNU "$LL" || { check "$A: uid test, host build"; cat "$OUT/$A/uid_host.out"; }
	uid uid_plain plain "" "$LL" || { check "$A: uid test, plain build"; cat "$OUT/$A/uid_plain.out"; }
	echo "  ok: $A: $(grep -c '^ok' "$OUT/$A/uid_host.out") checks in the host build, $(grep -c '^ok' "$OUT/$A/uid_plain.out") in the plain build"
	probe_uid() { # NAME SED: the host build of a changed libbootstrap.c must fail the uid test
		local d="$OUT/$A/mut_$1"; rm -rf "$d"; mkdir -p "$d"; cp "$LL"/*.h "$LL/libbootstrap.c" "$d"
		sed -i '' -e "$2" "$d/libbootstrap.c"
		cmp -s "$LL/libbootstrap.c" "$d/libbootstrap.c" && { echo "FAIL: probe $1 changed nothing"; exit 6; }
		uid "m_$1" host -DDARLING_HOST_XNU "$d" && { echo "FAIL: probe $1 was not caught"; exit 6; }
		echo "  ok: $A: probe $1 caught ($(grep -m1 FAIL "$OUT/$A/m_$1.out" | cut -c1-80))"
	}
	probe_uid noarm '/^#if defined(DARLING_HOST_XNU)$/,/^#endif$/d'
	probe_uid anyuid 's/if (server_euid == geteuid()) {/if (1) {/'
done
# the arm must vanish from a build without the macro: the preprocessed text is that of the file before the arm (the base of this
# series) up to blank lines and line markers, and with the macro it is not
pp() { clang -E -P "${@:2}" -fblocks -DDARLING_NO_LIBDISPATCH -I"$OUT/${ARCHS[0]}" -I"$LL" -I"$LD_SRC" "$1" | grep -v '^$'; }
if git -C "$REPO" show "${BASE_REV:-d8f9a26959}:src/launchd/liblaunch/libbootstrap.c" > "$OUT/libbootstrap_before.c" 2> /dev/null; then
	diff <(pp "$OUT/libbootstrap_before.c") <(pp "$LL/libbootstrap.c") > /dev/null && echo "  ok: without DARLING_HOST_XNU the preprocessed libbootstrap.c is unchanged" || check "the preprocessed libbootstrap.c differs without the macro"
	diff <(pp "$OUT/libbootstrap_before.c") <(pp "$LL/libbootstrap.c" -DDARLING_HOST_XNU) > /dev/null && check "the macro changes nothing"
else echo "  skipped: the base revision is not in this repository (set BASE_REV)"; fi
[ "$fail" = 0 ] || exit 1
echo "machsrv_job OK"
