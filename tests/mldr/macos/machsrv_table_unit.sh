#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# In-process test of machsrv's register, check_in and lookup table (ASan, UBSan), then mutation and deletion probes on a scratch
# copy of the sources; each must fail it. No child process is started.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
. "$HERE/../../../src/startup/mldr/macos/host/host_arch.sh"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/tests}/machsrv"; SRC="${MACHSRV_DIR:-$REPO/src/startup/mldr/macos/machsrv}"
FX="$HERE/probes/mach/fixtures"
mkdir -p "$OUT"
unit() { # SRC_DIR NAME: builds and runs the table test against that source dir; output in $OUT/NAME.out
	clang -arch "$HOST_ARCH" -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Werror -I"$1" "$HERE/machsrv_table_unit.c" \
		"$1/machsrv.c" "$1/xpc_lookup.c" "$1/xpc_dict.c" "$1/proxy.c" -o "$OUT/$2" || return 99
	perl -e 'alarm 60; exec @ARGV' "$OUT/$2" "$FX/register.hex" "$FX/check_in.hex" "$FX/look_up.hex" > "$OUT/$2.out" 2>&1
}
echo "== machsrv table"
unit "$SRC" table_unit || { echo "FAIL: table unit test"; cat "$OUT/table_unit.out"; exit 4; }
echo "  ok: $(grep -c '^ok' "$OUT/table_unit.out") checks"
probe() { # NAME FILE SED_EXPR: the table test must fail against the mutated source
	local d; d="$(mktemp -d "$OUT/mutt_$1.XXXXXX")"; cp -R "$SRC/." "$d"
	sed -i '' -e "$3" "$d/$2"
	cmp -s "$SRC/$2" "$d/$2" && { echo "FAIL: probe $1 changed nothing"; exit 6; }
	local rc=0; unit "$d" "mt_$1" || rc=$?
	[ "$rc" != 99 ] || { echo "FAIL: probe $1 did not build"; exit 6; }
	[ "$rc" != 0 ] || { echo "FAIL: probe $1 was not caught"; exit 6; }
	echo "  ok: probe $1 caught (rc=$rc $(grep -m1 'FAIL\|ERROR' "$OUT/mt_$1.out" | cut -c1-90))"
}
echo "== mutation and deletion probes (each must be caught)"
probe noregister machsrv.c 's/svc \&\& (m.h.msgh_id == XL_REGISTER_ID || /svc \&\& (/'
probe anyid machsrv.c 's/svc \&\& (m.h.msgh_id == XL_REGISTER_ID || m.h.msgh_id == XL_CHECK_IN_ID)/svc \&\& m.h.msgh_id != XL_LOOKUP_ID/'
probe nodup machsrv.c 's/else if (reg \&\& i >= 0) err = MACHSRV_NAME_IN_USE;/else if (0) err = MACHSRV_NAME_IN_USE;/'
probe cap machsrv.c 's/if (s->ntable == MACHSRV_NAMES || strlen(name) >= MACHSRV_NAME_LEN) return -1;/if (s->ntable > MACHSRV_NAMES || strlen(name) >= MACHSRV_NAME_LEN) return -1;/'
probe notype xpc_lookup.c 's/if (it.tag != XD_U64 || it.num != XL_TYPE_VALUE) return XL_TYPE;//'
probe checkedin machsrv.c 's/else if (s->table\[i\].kind == MS_CHECKED_IN) err = MACHSRV_ACTIVE;//'
probe nopurge machsrv.c 's/^\tpurge(s);$/\t(void)purge;/'
probe purgeonlookup machsrv.c '/enum xl_status st = xl_parse_service/,/long err/ s/purge(s);/(void)purge;/'
probe releaseunowned machsrv.c 's/if (s->table\[i\].owned) //'
probe noreleased machsrv.c 's/if (s->table\[i\].owned) mach_port_deallocate(mach_task_self(), s->table\[i\].port);//'
echo "machsrv_table_unit OK"
