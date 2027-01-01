#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Unit test of launcher/launchd_env.h: the header alone must compile as C and as C++ with no system header, then the table of
# entries runs as C and as C++ for the host arch. Planted defects are applied to a scratch copy of the header; each must be
# caught by a FAIL line of the test (the time limit or a crash is not a catch). x86_64 is compiled, not run, on an arm64 host.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
. "$HERE/../../../src/startup/mldr/macos/host/host_arch.sh"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/tests}/launchd_env"; SRC="$REPO/src/startup/mldr/macos/launcher"
rm -rf "$OUT"; mkdir -p "$OUT"
WARN=(-Wall -Wextra -Werror)
echo "== the header alone, freestanding, as C and as C++"
printf '#include "launchd_env.h"\nint launchd_env_use(const char *e) { return launchd_env_entry_is_scrubbed(&e); }\n' > "$OUT/alone.c"
for lang in c c++; do
	clang -x $lang -arch "$HOST_ARCH" -O2 -ffreestanding -nostdinc "${WARN[@]}" -I"$SRC" -c "$OUT/alone.c" -o "$OUT/alone.$lang.o" || { echo "FAIL: alone as $lang"; exit 4; }
	case "$HOST_ARCH" in
	x86_64) ;;
	*) clang -x $lang -arch x86_64 -O2 -ffreestanding -nostdinc "${WARN[@]}" -I"$SRC" -c "$OUT/alone.c" -o "$OUT/alone.$lang.x86_64.o" || { echo "FAIL: alone as $lang, x86_64"; exit 4; } ;;
	esac
done
echo "  ok: compiles as C and C++ (x86_64 compiled, not run)"
run() { # INCLUDE_DIR NAME LANG: builds and runs the table; output in $OUT/NAME.out
	clang -x "$3" -arch "$HOST_ARCH" -O2 "${WARN[@]}" -I"$1" "$HERE/launchd_env_unit.c" -o "$OUT/$2" || return 99
	local rc=0
	perl -e 'alarm 30; exec @ARGV' "$OUT/$2" > "$OUT/$2.out" 2>&1 || rc=$?
	return $rc
}
for lang in c c++; do
	run "$SRC" "good_$lang" $lang || { echo "FAIL: table as $lang"; cat "$OUT/good_$lang.out"; exit 4; }
	echo "  ok: $lang: $(grep -c '^ok' "$OUT/good_$lang.out") rows"
done
probe() { # NAME SED_EXPR: the table must fail against the header with this planted defect
	local d="$OUT/mut_$1"; rm -rf "$d"; mkdir -p "$d"; cp "$SRC"/launchd_env.h "$d/"
	sed -i '' -e "$2" "$d/launchd_env.h"
	cmp -s "$SRC/launchd_env.h" "$d/launchd_env.h" && { echo "FAIL: probe $1 changed nothing"; exit 6; }
	local rc=0; run "$d" "m_$1" c || rc=$?
	[ "$rc" != 99 ] || { echo "FAIL: probe $1 did not build"; exit 6; }
	[ "$rc" != 0 ] || { echo "FAIL: probe $1 was not caught"; exit 6; }
	grep -q '^FAIL: line' "$OUT/m_$1.out" || { echo "FAIL: probe $1 ended without a FAIL line (exit $rc)"; exit 6; }
	echo "  ok: probe $1 caught ($(grep -m1 '^FAIL: line' "$OUT/m_$1.out"))"
}
echo "== planted defects (each must be caught)"
probe firstprefixonly 's/^\twhile (e\[0\]/\tif (e[0]/'
probe byprefix 's/return \*e == .=.;/return 1;/'
probe nosocket 's/launchd_env_name_is(e, LAUNCHD_ENV_SOCKET)/0/'
probe nofd 's/launchd_env_name_is(e, LAUNCHD_ENV_FD)/0/'
probe nosystem 's/launchd_env_name_is(e, LAUNCHD_ENV_USE_SYSTEM)/0/'
probe nosudo 's/launchd_env_name_is(e, LAUNCHD_ENV_SUDO)/0/'
echo "launchd_env_unit OK"
