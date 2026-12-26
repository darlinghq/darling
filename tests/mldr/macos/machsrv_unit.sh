#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Unit test of machsrv's lookup parser. Mutation probes relax each bound check in a scratch copy; each must fail the test.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
. "$HERE/../../../src/startup/mldr/macos/host/host_arch.sh"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/tests}/machsrv"; SRC="${MACHSRV_DIR:-$REPO/src/startup/mldr/macos/machsrv}"
mkdir -p "$OUT"
unit() { # SRC_DIR NAME: builds and runs the unit test against that parser source; output in $OUT/NAME.out
	clang -arch "$HOST_ARCH" -O1 -Wall -Werror -I"$1" "$HERE/machsrv_unit.c" "$1/xpc_lookup.c" "$1/xpc_dict.c" -o "$OUT/$2" || return 99
	perl -e 'alarm 20; exec @ARGV' "$OUT/$2" > "$OUT/$2.out" 2>&1
}
echo "== machsrv parser"
"$SRC/build.sh" "$SRC" "$OUT/obj"
unit "$SRC" unit || { echo "FAIL: unit test"; cat "$OUT/unit.out"; exit 4; }
echo "  ok: $(grep -c '^ok' "$OUT/unit.out") checks"
probe() { # NAME FILE SED_EXPR: the unit test must fail against the mutated parser source FILE
	local d="$OUT/mut_$1"; rm -rf "$d"; cp -R "$SRC" "$d"
	sed -i '' -e "$3" "$d/$2"
	cmp -s "$SRC/$2" "$d/$2" && { echo "FAIL: probe $1 changed nothing"; exit 6; }
	local rc=0; unit "$d" "m_$1" || rc=$?
	[ "$rc" != 99 ] || { echo "FAIL: probe $1 did not build"; exit 6; }
	[ "$rc" != 0 ] || { echo "FAIL: probe $1 was not caught"; exit 6; }
	echo "  ok: probe $1 caught ($(grep FAIL "$OUT/m_$1.out" | head -1))"
}
echo "== mutation and deletion probes (each must be caught)"
probe cap xpc_lookup.c 's/if (it.slen > XL_NAME_MAX) return XL_NAME_TOO_LONG;//'
probe size28 xpc_dict.c 's/if (size < 28) return XD_SHORT;//'
probe nd4 xpc_dict.c 's/if (nd > XD_MAX_DESC) return XD_DESCRIPTORS;//'
probe off24 xpc_dict.c 's/if (off + 24 > size) return XD_DICT_TRUNCATED;//'
probe end xpc_dict.c 's/if (end > size || end < off + 20) return XD_DICT_LENGTH;//'
probe strbound xpc_dict.c 's/sl > end - off ||/sl > end - off + 4 ||/'
probe keyend xpc_dict.c 's/if (off + 4 > end) return XD_KEY;//'
probe nonul xpc_dict.c 's/b\[off + sl - 1\]/0/'
probe embedded xpc_lookup.c 's/if (strlen(it.str) != it.slen) return XL_NAME_NUL;//'
probe complexbit xpc_dict.c 's/if (!(rd(b, 0) \& COMPLEX)) return XD_NOT_COMPLEX;//'
echo "machsrv_unit OK"
