#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Symbol gate on the shipped machsrv objects: register and check_in are never forwarded to the real launchd. Only proxy.o may use the
# bootstrap API (bootstrap_look_up, bootstrap_port); no object may fetch the bootstrap port or use xpc_*. Static: nothing is run.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
. "$HERE/../../../src/startup/mldr/macos/host/host_arch.sh"
OUT="${OUT:-$REPO/build-macos/tests}/machsrv_symgate"; SRC="${MACHSRV_DIR:-$REPO/src/startup/mldr/macos/machsrv}"
mkdir -p "$OUT"
undefined() { nm -u "$1" | awk '{print $NF}'; }
gate() { # OBJ_DIR: prints each violation; returns 1 if there is one
	local o="$1" f sym bad=0
	for f in xpc_dict xpc_lookup machsrv machsrv_main proxy; do
		for sym in $(undefined "$o/$f.o" | grep -E '^_(task_get_special_port|task_get_bootstrap_port|xpc_)' || true); do echo "$f.o references $sym"; bad=1; done
		for sym in $(undefined "$o/$f.o" | grep '^_bootstrap_' || true); do
			if [ "$f" = proxy ] && { [ "$sym" = _bootstrap_look_up ] || [ "$sym" = _bootstrap_port ]; }; then continue; fi
			echo "$f.o references $sym"; bad=1
		done
	done
	return "$bad"
}
build() { "$1/build.sh" "$1" "$2" > "$2.build" 2>&1; } # SRC OUTDIR
echo "== machsrv symbol gate"
build "$SRC" "$OUT/obj" || { echo "FAIL: build"; cat "$OUT/obj.build"; exit 2; }
gate "$OUT/obj" || { echo "FAIL: the gate"; exit 4; }
px="$(undefined "$OUT/obj/proxy.o")"; ms="$(undefined "$OUT/obj/machsrv.o")" # captured first: grep -q under pipefail reports a SIGPIPE
grep -qx _bootstrap_look_up <<< "$px" && grep -qx _bootstrap_port <<< "$px" || { echo "FAIL: proxy.o lacks its two bootstrap symbols, the gate would be vacuous"; exit 4; }
grep -qx _mach_port_type <<< "$ms" || { echo "FAIL: nm lists no _mach_port_type in machsrv.o, the gate would be vacuous"; exit 4; }
echo "  ok: no object but proxy.o references the bootstrap API, and proxy.o only bootstrap_look_up and bootstrap_port"
probe() { # NAME FILE SED_EXPR: the gate must fail against the scratch copy
	local d; d="$(mktemp -d "$OUT/mut_$1.XXXXXX")"; cp -R "$SRC/." "$d"
	sed -i '' -e "$3" "$d/$2"
	cmp -s "$SRC/$2" "$d/$2" && { echo "FAIL: probe $1 changed nothing"; exit 6; }
	build "$d" "$d/obj" || { echo "FAIL: probe $1 did not build"; exit 6; }
	gate "$d/obj" > "$d/gate.out" && { echo "FAIL: probe $1 was not caught"; exit 6; }
	echo "  ok: probe $1 caught ($(head -1 "$d/gate.out"))"
}
echo "== mutation probes (scratch copies, built only, never run)"
probe forward machsrv.c 's/^#include <errno.h>$/#include <errno.h>\n#include <servers\/bootstrap.h>\n#pragma clang diagnostic ignored "-Wdeprecated-declarations"/; s/purge(s);$/purge(s); (void)bootstrap_register(MACH_PORT_NULL, "x", MACH_PORT_NULL);/'
probe port machsrv.c 's/^#include <errno.h>$/#include <errno.h>\n#include <servers\/bootstrap.h>/; s/purge(s);$/purge(s); (void)*(volatile mach_port_t *)\&bootstrap_port;/'
probe special machsrv.c 's/purge(s);$/purge(s); { mach_port_t bp; task_get_special_port(mach_task_self(), TASK_BOOTSTRAP_PORT, \&bp); }/'
probe xpc machsrv.c 's/^#include <errno.h>$/#include <errno.h>\nextern void xpc_release(void *);/; s/purge(s);$/purge(s); xpc_release(0);/'
echo "machsrv_symgate OK"
