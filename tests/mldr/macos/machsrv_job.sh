#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# machsrv and the launchd job calls of upstream liblaunch (MIG ids 402 to 404), tested through the in-tree libbootstrap.c and the
# stubs that mig makes from the in-tree job.defs, never the Mac's liblaunch. Each test runs for the host's architecture and, where Rosetta
# can run it, for x86_64, at -O2. Planted defects: each must be caught by the test that names it. Usage: machsrv_job.sh [ARCH...]
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/tests}/machsrv_job"; SRC="${MACHSRV_DIR:-$REPO/src/startup/mldr/macos/machsrv}"
LL="${LIBLAUNCH_DIR:-$REPO/src/launchd/liblaunch}"; LD_SRC="$REPO/src/launchd/src"
mkdir -p "$OUT"
. "$REPO/src/startup/mldr/macos/host/host_arch.sh"
# The architectures: the host's own, and x86_64 as well where Rosetta is installed (its presence is looked for, nothing x86_64 is run to
# find out). Those named as arguments are the ones that run; an architecture that is wanted and not run is printed as NOT RUN and the
# final line is not green (exit 3), unless JOB_PARTIAL_OK is set by a caller that tests something else.
WANT=("$HOST_ARCH")
case "$HOST_ARCH" in x86_64) ;; *) [ ! -e /Library/Apple/usr/libexec/oah/libRosettaRuntime ] || WANT+=(x86_64) ;; esac
ARCHS=("$@"); [ "${#ARCHS[@]}" -gt 0 ] || ARCHS=("${WANT[@]}")
NOTRUN=()
for w in "${WANT[@]}"; do case " ${ARCHS[*]} " in *" $w "*) ;; *) NOTRUN+=("$w") ;; esac; done
finish() { # WHAT: the last line
	if [ "${#NOTRUN[@]}" != 0 ] && [ -z "${JOB_PARTIAL_OK:-}" ]; then echo "NOT RUN: ${NOTRUN[*]}"; echo "$1 PARTIAL, NOT GREEN: ${NOTRUN[*]} did not run"; exit 3; fi
	echo "$1 OK"
}
bound() { perl -e 'alarm 60; exec @ARGV' -- "$@"; }
fail=0; check() { echo "FAIL: $*"; fail=1; }
# The client without its check is dangerous outside a decoy: it is built in a folder of its own that goes away on every way out
# (the end, a failed step, INT, TERM, HUP), never under $OUT, and it also refuses to start unless a decoy started it.
TMPS=()
cleanup() { [ "${#TMPS[@]}" = 0 ] || rm -rf "${TMPS[@]}"; }
trap cleanup EXIT; trap 'exit 130' INT; trap 'exit 143' TERM; trap 'exit 129' HUP

# gen ARCH: jobUser.c and job.h from the in-tree job.defs for that arch, in $OUT/ARCH
gen() {
	mkdir -p "$OUT/$1"
	(cd "$OUT/$1" && mig -arch "$1" -I"$LL" -I"$LD_SRC" -user jobUser.c -header job.h -server /dev/null -sheader /dev/null "$LL/job.defs")
}
# cc ARCH ARGS...: -O2, warnings are errors; the include paths of the launchd sources, without libdispatch's core.h
cc_() { local a="$1"; shift; clang -arch "$a" -O2 -Wall -Werror -fblocks -DDARLING_NO_LIBDISPATCH -I"$OUT/$a" -I"$LL" -I"$LD_SRC" "$@"; }

echo "== refusal: a client that cannot tell its bootstrap port is machsrv's sends nothing but a look-up"
for A in "${ARCHS[@]}"; do gen "$A"; done
# the client is built first and refusal is tested before any call is made: a client that is not sure of its bootstrap port must send
# nothing but a look-up. Its source may be mutated, so it is a function of the source dir.
client() { # ARCH NAME DIR: the client and the test server built from DIR's sources (the client's is DIR/machsrv_job_client.c)
	cc_ "$1" -DDARLING_HOST_XNU "$3/machsrv_job_client.c" "$OUT/$1/jobUser.o" "$LL/libbootstrap.c" -o "$OUT/$1/$2" || return 99
}
for A in "${ARCHS[@]}"; do
	cc_ "$A" -c "$OUT/$A/jobUser.c" -o "$OUT/$A/jobUser.o"
	cc_ "$A" -I"$SRC" "$SRC/test/job_service.c" "$SRC/machsrv.c" "$SRC/xpc_lookup.c" "$SRC/xpc_dict.c" "$SRC/proxy.c" -o "$OUT/$A/job_service"
	client "$A" job_client "$HERE"
	# sent() LOG: the job ids a server was asked (its log shows them as ignored or as served), or nothing
	sent() { grep -Eo '(ignored id=|job id=)[0-9a-f]+' "$1" | sed 's/.*=//' | sort -u | tr '\n' ' '; }
	refusal() { # NAME CLIENT SERVER_ARGS...: the client under a server that is not ours; it must exit 77 and send no 401, 402 or 403
		local n="$1" c="$2"; shift 2
		local rc=0; bound arch -"$A" "$OUT/$A/job_service" "$@" "$OUT/$A/$n.log" "$c" > "$OUT/$A/$n.out" 2>&1 || rc=$?
		grep -Eq '(ignored id=|job id=)(191|192|193)$' "$OUT/$A/$n.log" && return 1
		grep -q '^refused' "$OUT/$A/$n.out" && [ "$(grep -c . "$OUT/$A/$n.out")" = 1 ]
	}
	# 1. no nonce and the real bootstrap port: nothing is sent at all
	rc=0; (unset MACHSRV_JOB_NONCE; bound arch -"$A" "$OUT/$A/job_client" > "$OUT/$A/nonce.out" 2>&1) || rc=$?
	[ "$rc" = 77 ] && grep -qx 'refused: no nonce' "$OUT/$A/nonce.out" || check "$A: a client without a nonce ran (rc $rc)"
	# 2. a nonce, the real launchd as bootstrap port: it is asked one look-up (404), does not know the name, and the client refuses
	rc=0; MACHSRV_JOB_NONCE=0000 bound arch -"$A" "$OUT/$A/job_client" > "$OUT/$A/real.out" 2>&1 || rc=$?
	[ "$rc" = 77 ] && grep -q '^refused: the bootstrap port does not know the sentinel' "$OUT/$A/real.out" || check "$A: the client did not refuse the real launchd (rc $rc): $(cat "$OUT/$A/real.out")"
	# 3. a machsrv without the sentinel
	refusal decoy "$OUT/$A/job_client" --decoy || check "$A: the client did not refuse a decoy, or it sent a 401, 402 or 403 to it: $(sent "$OUT/$A/decoy.log")"
	# the same client with the check removed must be caught by 3 (it is only ever run under the decoy, from a folder that is removed)
	d="$(mktemp -d "${TMPDIR:-/tmp}/machsrv_job_noguard.XXXXXX")"; TMPS+=("$d"); cp "$HERE/machsrv_job_client.c" "$d"
	sed -i '' -e 's/if (!is_machsrv()) return REFUSED;/(void)is_machsrv;/' "$d/machsrv_job_client.c"
	cmp -s "$HERE/machsrv_job_client.c" "$d/machsrv_job_client.c" && { echo "FAIL: probe noguard changed nothing"; exit 6; }
	cc_ "$A" -DDARLING_HOST_XNU "$d/machsrv_job_client.c" "$OUT/$A/jobUser.o" "$LL/libbootstrap.c" -o "$d/client" || { echo "FAIL: probe noguard did not build"; exit 6; }
	case "${JOB_INJECT:-}" in fail) false ;; sleep) sleep 60 & wait $! ;; esac # for machsrv_job_clean.sh: a failed step, an interrupt
	refusal noguard "$d/client" --decoy && { echo "FAIL: probe noguard was not caught"; exit 6; }
	sent_decoy="$(sent "$OUT/$A/noguard.log")"
	# its second barrier: under a machsrv that is not a decoy (a port of our own, never the real one) it sends nothing and refuses
	refusal noguard_nodecoy "$d/client" || check "$A: the client without its check ran, or sent ids, outside a decoy: $(sent "$OUT/$A/noguard_nodecoy.log")"
	grep -qx 'refused: the check was removed and this is not the decoy' "$OUT/$A/noguard_nodecoy.out" || check "$A: the second barrier did not stop it: $(cat "$OUT/$A/noguard_nodecoy.out")"
	rm -rf "$d"
	echo "  ok: $A: refused with no nonce, by the real launchd (one look-up), by a decoy machsrv; without the check the decoy is sent ids: $sent_decoy; outside a decoy it sends none"
done
if [ "${JOB_ONLY:-}" = refusal ]; then [ "$fail" = 0 ] || exit 1; finish "machsrv_job (refusal only)"; exit 0; fi
echo "== the job calls in one process: no usable reply right, no change; sizes, descriptors and the layout of the replies"
# mutate DIR FILE EXPR: a scratch copy of the machsrv sources with one change; EXPR is a perl substitution (s/// with the /s flag)
mutate() {
	rm -rf "$1"; mkdir -p "$1"; cp -R "$SRC/." "$1"
	perl -0pi -e "$3" "$1/$2"
	cmp -s "$SRC/$2" "$1/$2" && { echo "FAIL: the change to $2 did nothing: $3"; exit 6; }
	return 0
}
unit() { # ARCH NAME DIR: the in-process test built against DIR's machsrv sources, run; its output is $OUT/ARCH/NAME.out
	cc_ "$1" -I"$3" "$HERE/machsrv_job_unit.c" "$3/machsrv.c" "$3/xpc_lookup.c" "$3/xpc_dict.c" "$3/proxy.c" -o "$OUT/$1/$2" || return 99
	local fx="$HERE/probes/mach/fixtures"
	bound arch -"$1" "$OUT/$1/$2" "$fx/register.hex" "$fx/check_in.hex" "$fx/look_up.hex" > "$OUT/$1/$2.out" 2>&1
}
for A in "${ARCHS[@]}"; do
	unit "$A" job_unit "$SRC" || { check "$A: the in-process rows"; head -20 "$OUT/$A/job_unit.out"; }
	echo "  ok: $A: $(wc -l < "$OUT/$A/job_unit.out") line of output, no FAIL: $(head -1 "$OUT/$A/job_unit.out")"
	uprobe() { # NAME FILE PERL: the rows must name a FAIL against that change; a build that fails is a FAIL, and no old output is read
		local rc=0
		mutate "$OUT/$A/mut_$1" "$2" "$3"
		rm -f "$OUT/$A/m_$1" "$OUT/$A/m_$1.out"
		unit "$A" "m_$1" "$OUT/$A/mut_$1" || rc=$?
		[ "$rc" != 99 ] || { echo "FAIL: probe $1 did not build"; exit 6; }
		[ "$rc" != 0 ] || { echo "FAIL: probe $1 was not caught"; exit 6; }
		grep -q '^FAIL ' "$OUT/$A/m_$1.out" || { echo "FAIL: probe $1 was not caught by a named row: $(head -2 "$OUT/$A/m_$1.out")"; exit 6; }
		echo "  ok: $A: probe $1 caught ($(grep -m1 '^FAIL ' "$OUT/$A/m_$1.out" | cut -c1-100))"
	}
	uprobe deadright machsrv.c 's/!MACH_PORT_VALID\(m->msgh_remote_port\) \|\|/!m->msgh_remote_port ||/'
	uprobe plainright machsrv.c 's/ \|\| MACH_MSGH_BITS_REMOTE\(m->msgh_bits\) != MACH_MSG_TYPE_PORT_SEND_ONCE//'
	uprobe norightcheck machsrv.c 's/\tif \(!MACH_PORT_VALID\(m->msgh_remote_port\)[^\n]*\n//'
	uprobe noright403 machsrv.c 's/\tif \((!MACH_PORT_VALID\(m->msgh_remote_port\)[^\n]*)\) return 0;/\tif (id != JOB_REGISTER2 && ($1)) return 0;/'
	uprobe noright402 machsrv.c 's/\tif \((!MACH_PORT_VALID\(m->msgh_remote_port\)[^\n]*)\) return 0;/\tif (id != JOB_CHECK_IN2 && ($1)) return 0;/'
	uprobe desctype machsrv.c 's/reg->port.type == MACH_MSG_PORT_DESCRIPTOR &&//'
	uprobe xpclook machsrv.c 's/if \(!MACH_PORT_VALID\(rp\)\) return 0; \/\/ none/if (!rp) return 0; \/\/ none/'
	uprobe xpcservice machsrv.c 's/if \(!MACH_PORT_VALID\(rp\)\) return 0;\n\tunsigned size/if (!rp) return 0;\n\tunsigned size/'
	uprobe long402 machsrv.c 's/m->msgh_size == sizeof\(struct jq_name\)/m->msgh_size >= sizeof(struct jq_name)/'
	uprobe long404 machsrv.c 's/m->msgh_size == sizeof\(struct jq_look\)/m->msgh_size >= sizeof(struct jq_look)/'
	uprobe long403 machsrv.c 's/m->msgh_size == sizeof \*reg/m->msgh_size >= sizeof *reg/'
	uprobe complex404 machsrv.c 's/sizeof\(struct jq_look\) && !complex/sizeof(struct jq_look)/'
	uprobe nonul machsrv.c 's/!memchr\(name, 0, MACHSRV_NAME_LEN\)/0/'
	uprobe fulltable machsrv.c 's/(s->ntable == MACHSRV_NAMES \|\| mach_port_allocate[^\n]*?)MACHSRV_NO_ROOM/$1MACHSRV_BAD_NAME/'
	uprobe nondr machsrv.c 's/\.ndr = NDR_record, \.code = code/.code = code/'
	uprobe nondr402 machsrv.c 's/\.ndr = NDR_record \};\n\tjob_send\(s, req, &r, instance/.ndr = { 0 } };\n\tjob_send(s, req, &r, instance/'
	uprobe instance machsrv.c 's/\tjob_send\(s, req, &r, instance/\tmemset(r.instance, 1, sizeof r.instance);\n\tjob_send(s, req, &r, instance/'
done
if [ "${JOB_ONLY:-}" = unit ]; then [ "$fail" = 0 ] || exit 1; finish "machsrv_job (in-process rows only)"; exit 0; fi
echo "== the job calls, served by machsrv"
service() { # ARCH NAME DIR: the test server built from DIR's machsrv sources
	cc_ "$1" -I"$3" "$3/test/job_service.c" "$3/machsrv.c" "$3/xpc_lookup.c" "$3/xpc_dict.c" "$3/proxy.c" -o "$OUT/$1/$2" || return 99
}
calls() { # ARCH NAME SERVICE: the client under that server; the client's output is $OUT/ARCH/NAME.out and its exit status the result
	bound arch -"$1" "$OUT/$1/$3" "$OUT/$1/$2.log" "$OUT/$1/job_client" > "$OUT/$1/$2.out" 2>&1 && ! grep -q '^FAIL' "$OUT/$1/$2.out" && grep -q '^child_exit=0$' "$OUT/$1/$2.log"
}
for A in "${ARCHS[@]}"; do
	service "$A" job_service "$SRC"
	calls "$A" calls job_service || { check "$A: the job calls"; grep -v '^ok' "$OUT/$A/calls.out" | head -20; }
	echo "  ok: $A: $(grep -c '^ok' "$OUT/$A/calls.out") checks through the in-tree libbootstrap.c and stubs"
	probe() { # NAME FILE SED...: the client must fail against a server built with that change
		local n="$1" f="$2"; shift 2
		local d="$OUT/$A/mut_$n"; rm -rf "$d"; mkdir -p "$d"; cp -R "$SRC/." "$d"
		for e in "$@"; do sed -i '' -e "$e" "$d/$f"; done
		cmp -s "$SRC/$f" "$d/$f" && { echo "FAIL: probe $n changed nothing"; exit 6; }
		service "$A" "m_$n" "$d" || { echo "FAIL: probe $n did not build"; exit 6; }
		calls "$A" "m_$n" "m_$n" && { echo "FAIL: probe $n was not caught"; exit 6; }
		echo "  ok: $A: probe $n caught ($( (grep -m1 '^FAIL' "$OUT/$A/m_$n.out" || head -1 "$OUT/$A/m_$n.out") | cut -c1-90))"
	}
	pprobe() { # NAME PERL: like probe, with a perl substitution. These spare the sentinel names, so that the named rows catch them
		mutate "$OUT/$A/mut_$1" machsrv.c "$2"
		service "$A" "m_$1" "$OUT/$A/mut_$1" || { echo "FAIL: probe $1 did not build"; exit 6; }
		calls "$A" "m_$1" "m_$1" && { echo "FAIL: probe $1 was not caught"; exit 6; }
		grep -q '^FAIL' "$OUT/$A/m_$1.out" || { echo "FAIL: probe $1 was caught by the client's check, not by a named row: $(head -1 "$OUT/$A/m_$1.out")"; exit 6; }
		echo "  ok: $A: probe $1 caught ($(grep -m1 '^FAIL' "$OUT/$A/m_$1.out" | cut -c1-90))"
	}
	pprobe nolookup 's/\ti = find\(s, name\);/\tif (id == JOB_LOOK_UP2 && strncmp(name, "machsrv.test.", 13)) { job_error(s, m, MACHSRV_BAD_NAME); return 1; }\n\ti = find(s, name);/'
	pprobe replyid404 's/h->msgh_id = req->msgh_id \+ 100;/h->msgh_id = req->msgh_id + 100 + (req->msgh_id == 404 && strncmp(((struct jq_look *)req)->name, "machsrv.test.", 13) != 0);/'
	pprobe size404 's/instance \? sizeof r : sizeof r\.p/(instance || (req->msgh_id == 404 && strncmp(((struct jq_look *)req)->name, "machsrv.test.", 13))) ? sizeof r : sizeof r.p/'
	probe replyid402 machsrv.c 's/h->msgh_id = req->msgh_id + 100;/h->msgh_id = req->msgh_id + 100 + (req->msgh_id == 402);/'
	probe unknown402 machsrv.c 's/else if (i < 0 \&\& (flags \& JOB_STRICT_CHECKIN))/else if (i < 0)/'
	probe perpid machsrv.c 's/ || (flags \& JOB_PER_PID)//' 's/else if (flags \& JOB_PER_PID) {/else if (0) {/'
	probe badid machsrv.c 's/MIG_BAD_ARGUMENTS : MIG_BAD_ID)/MIG_BAD_ARGUMENTS : MIG_BAD_ARGUMENTS)/'
	probe nullbad machsrv.c 's/reg->port.type == MACH_MSG_PORT_DESCRIPTOR \&\&/reg->port.name \&\& reg->port.type == MACH_MSG_PORT_DESCRIPTOR \&\&/'
	probe notcleared machsrv.c 's/reg->port.name = MACH_PORT_NULL; job_error/job_error/'
done
echo "== the privileged look-up of libbootstrap.c"
for A in "${ARCHS[@]}"; do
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
finish machsrv_job
