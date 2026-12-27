#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Unit test of machsrv's bounded XPC dictionary reader (ASan, UBSan) and of the lookup parser using it. Each mutation probe edits a
# scratch copy of the reader and must fail a named case.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
. "$HERE/../../../src/startup/mldr/macos/host/host_arch.sh"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/tests}/machsrv"; SRC="${MACHSRV_DIR:-$REPO/src/startup/mldr/macos/machsrv}"
FX="$HERE/probes/mach/fixtures"
mkdir -p "$OUT"
unit() { # SRC_DIR NAME: builds and runs the dict test against that source dir; output in $OUT/NAME.out
	clang -arch "$HOST_ARCH" -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Werror -I"$1" "$HERE/machsrv_dict_unit.c" "$1/xpc_dict.c" -o "$OUT/$2" || return 99
	perl -e 'alarm 60; exec @ARGV' "$OUT/$2" "$FX/register.hex" "$FX/check_in.hex" "$FX/look_up.hex" > "$OUT/$2.out" 2>&1
}
echo "== machsrv xpc_dict"
unit "$SRC" dict_unit || { echo "FAIL: dict unit test"; cat "$OUT/dict_unit.out"; exit 4; }
echo "  ok: $(grep -c '^ok' "$OUT/dict_unit.out") checks"
uses_dict() { # SRC_DIR: xl_parse_lookup must be built on the reader (undefined xd_open and xd_next in its object)
	clang -arch "$HOST_ARCH" -O1 -Wall -Werror -I"$1" -c "$1/xpc_lookup.c" -o "$OUT/xl_nm.o" || return 99
	nm -u "$OUT/xl_nm.o" | grep -q '_xd_open$' && nm -u "$OUT/xl_nm.o" | grep -q '_xd_next$'
}
uses_dict "$SRC" || { echo "FAIL: xpc_lookup.c does not call xd_open and xd_next"; exit 4; }
probe() { # NAME FILE SED_EXPR: the dict test must fail against the mutated reader
	local d; d="$(mktemp -d "$OUT/mutd_$1.XXXXXX")"; cp -R "$SRC/." "$d"
	sed -i '' -e "$3" "$d/$2"
	cmp -s "$SRC/$2" "$d/$2" && { echo "FAIL: probe $1 changed nothing"; exit 6; }
	local rc=0; unit "$d" "md_$1" || rc=$?
	[ "$rc" != 99 ] || { echo "FAIL: probe $1 did not build"; exit 6; }
	[ "$rc" != 0 ] || { echo "FAIL: probe $1 was not caught"; exit 6; }
	echo "  ok: probe $1 caught ($(grep -m1 'FAIL\|ERROR' "$OUT/md_$1.out" | cut -c1-90))"
}
echo "== mutation and deletion probes (each must be caught)"
probe end xpc_dict.c 's/if (end > size || end < off + 20) return XD_DICT_LENGTH;//'
probe slack xpc_dict.c 's/if (!d->left || off + 8 > end) return XD_END;/if (!d->left) return XD_END;/'
probe strbound xpc_dict.c 's/sl > end - off ||/sl > end - off + 4 ||/'
probe countcap xpc_dict.c 's/if (count > XD_MAX_KEYS) return XD_COUNT;//'
probe valuebound xpc_dict.c 's/if (vlen > end - off) return XD_DICT_LENGTH;//'
od="$(mktemp -d "$OUT/mutd_ownparser.XXXXXX")"; cp -R "$SRC/." "$od"
sed -i '' -e 's/xd_open(/own_open(/; s/xd_next(/own_next(/g; /#include "xpc_dict.h"/a\
enum xd_status own_open(struct xd *, const void *, unsigned); enum xd_status own_next(struct xd *, struct xd_item *);
' "$od/xpc_lookup.c"
rc=0; uses_dict "$od" || rc=$?
[ "$rc" != 0 ] && [ "$rc" != 99 ] || { echo "FAIL: deletion probe ownparser: rc=$rc"; exit 6; }
echo "  ok: probe ownparser caught (xpc_lookup.c without xd_open/xd_next fails the nm gate)"
echo "machsrv_dict_unit OK"
