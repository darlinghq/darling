#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Unit test of machsrv's lookup parser. Mutation probes relax each bound check in a scratch copy; each must fail the test.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/tests}/machsrv"; SRC="${MACHSRV_DIR:-$REPO/src/startup/mldr/macos/machsrv}"
mkdir -p "$OUT"
unit() { # SRC_DIR NAME: builds and runs the unit test against that parser source; output in $OUT/NAME.out
	clang -arch arm64 -O1 -Wall -Werror -I"$1" "$HERE/machsrv_unit.c" "$1/xpc_lookup.c" -o "$OUT/$2" || return 99
	perl -e 'alarm 20; exec @ARGV' "$OUT/$2" > "$OUT/$2.out" 2>&1
}
echo "== machsrv parser"
"$SRC/build.sh" "$SRC" "$OUT/obj"
unit "$SRC" unit || { echo "FAIL: unit test"; cat "$OUT/unit.out"; exit 4; }
echo "  ok: $(grep -c '^ok' "$OUT/unit.out") checks"
probe() { # NAME SED_EXPR: the unit test must fail against the mutated parser
	local d="$OUT/mut_$1"; rm -rf "$d"; cp -R "$SRC" "$d"
	sed -i '' -e "$2" "$d/xpc_lookup.c"
	cmp -s "$SRC/xpc_lookup.c" "$d/xpc_lookup.c" && { echo "FAIL: probe $1 changed nothing"; exit 6; }
	local rc=0; unit "$d" "m_$1" || rc=$?
	[ "$rc" != 99 ] || { echo "FAIL: probe $1 did not build"; exit 6; }
	[ "$rc" != 0 ] || { echo "FAIL: probe $1 was not caught"; exit 6; }
	echo "  ok: probe $1 caught ($(grep FAIL "$OUT/m_$1.out" | head -1))"
}
echo "== mutation and deletion probes (each must be caught)"
probe cap 's/if (sl - 1 > XL_NAME_MAX) return XL_NAME_TOO_LONG;//'
probe size28 's/if (size < 28) return XL_SHORT;//'
probe nd4 's/if (nd > MAX_DESC) return XL_DESCRIPTORS;//'
probe off24 's/if (off + 24 > size) return XL_DICT_TRUNCATED;//'
probe end 's/if (end > size || end < off + 20) return XL_DICT_LENGTH;//'
probe strbound 's/sl > end - off ||/sl > end - off + 4 ||/'
probe keyend 's/if (off + 4 > end) return XL_KEY;//'
probe nonul 's/b\[off + sl - 1\]/0/'
probe embedded 's/if (strlen((const char \*)b + off) != sl - 1) return XL_NAME_NUL;//'
probe complexbit 's/if (!(rd(b, 0) \& COMPLEX)) return XL_NOT_COMPLEX;//'
echo "machsrv_unit OK"
