#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The provider runs with the Mac's own bootstrap port; machsrv's port reaches it as a registered port only (provider/dh_regport.h). Sourced by
# h0.sh, which has the helpers (check, bound, build, B, RUN); run by itself [--host ARCH] it builds what it needs and is the fast check for the mutants
# (tests/mutate_bootstrap.sh). A guest or driver is started through h0_boot_probe --clean / --set, so what dh-run inherits is known.
# The provider's port names at its start. Before the change (8422040aa8, machsrv as bootstrap): arm64 12, x86_64 16. Now arm64 12 again; x86_64 19, because
# under Rosetta any program gets 3 more names with the Mac's bootstrap port (a bare x86_64 program: 15 names with machsrv, 18 with the Mac's).
# The look-up of --host-check adds 3 more, so only a --test run has it.
BASE_PORTS_arm64=12 BASE_PORTS_x86_64=19

bootstrap_cases()
{
	local P="$B/h0_boot_probe" rc e ports want
	rd() { local k=$1; shift; bound 60 "$RUN/out-$k" "$@" 2> "$RUN/err-$k"; }
	rd bgu "$P" --clean "$B/dh-run" --provider "$B/dh-provider" -- "$P"
	check "bootstrap: a guest has machsrv as its bootstrap port and no registered port" "$(grep -c '^regs=0 host=0$' "$RUN/out-bgu")" 1
	rd bdr "$P" --clean "$B/dh-run" --test --driver "$P" -- --provider "$B/dh-provider" -- "$RUN/sleeper" 2
	check "bootstrap: a driver has machsrv as its bootstrap port and no registered port" "$(grep -c '^regs=0 host=0$' "$RUN/out-bdr")" 1
	# dh-run started as from a shell (the Mac's own bootstrap port in slot 0: a look-up on it reaches launchd), or with one foreign port: nothing
	# of it may reach the guest or the driver (it did before this change, too). The probe tries every registered port as a bootstrap port.
	local how w
	for how in boot set; do
		w=--set; [ $how = boot ] && w=--set-boot
		rd bg$how "$P" $w "$B/dh-run" --provider "$B/dh-provider" -- "$P"
		check "bootstrap: dh-run started with $how registered: the guest has no registered port and no way to the Mac's bootstrap" "$(grep -c '^regs=0 host=0$' "$RUN/out-bg$how")" 1
		rd bd$how "$P" $w "$B/dh-run" --test --driver "$P" -- --provider "$B/dh-provider" -- "$RUN/sleeper" 2
		check "bootstrap: dh-run started with $how registered: the driver has no registered port and no way to the Mac's bootstrap" "$(grep -c '^regs=0 host=0$' "$RUN/out-bd$how")" 1
	done
	bound 20 "$RUN/out-noreg" "$P" --clean "$B/dh-provider" 2> "$RUN/err-noreg"; rc=$?
	check "bootstrap: a provider without a registered port exits with 3" $rc 3
	check "bootstrap: and says why, and never checks in at launchd" "$(grep -c 'no registered service port' "$RUN/err-noreg")$(grep -c 'dh-provider: up' "$RUN/err-noreg")" 10
	for how in boot boot3 set; do
		w=--set; [ $how = boot ] && w=--set-boot; [ $how = boot3 ] && w=--set-boot3
		bound 20 "$RUN/out-inh$how" "$P" $w "$B/dh-provider" 2> "$RUN/err-inh$how"; rc=$?
		check "bootstrap: a provider whose registered port ($how) was only inherited, not the launcher's triple, exits with 3, refused before any check-in" "$rc:$(grep -c 'no registered service port' "$RUN/err-inh$how")$(grep -c 'check-in failed' "$RUN/err-inh$how")" 3:10
	done
	rd bho "$P" --clean "$B/dh-run" --test --provider "$B/dh-provider" -- "$RUN/sleeper" 1
	check "bootstrap: the provider reaches a Mac service that machsrv does not offer (look-up at the host's bootstrap)" "$(grep -c 'dh-provider: up .* host=1 ' "$RUN/err-bho")" 1
	check "bootstrap: and its registration is cleared after the check-in" "$(grep -c 'dh-provider: up .* registered=0 ' "$RUN/err-bho")" 1
	rd bbp "$P" --clean "$B/dh-run" --provider "$B/dh-provider" -- "$RUN/sleeper" 1
	ports=$(sed -n 's/^dh-provider: up .* ports=\([0-9]*\) .*/\1/p' "$RUN/err-bbp"); e=BASE_PORTS_$ARCH; want=${!e}
	check "bootstrap: the provider starts with the port baseline ($want names): every right of the registration is released" "$ports" "$want"
	# the provider's environment: a fixed PATH and a short list of names; a guest keeps the whole environment of dh-run
	local dups="" i home tmp; for i in $(seq 40); do dups="$dups +USER=v$i +HOME=/tmp/h$i"; done
	home=$(perl -e 'print((getpwuid($<))[7])'); tmp=$(getconf DARWIN_USER_TEMP_DIR)
	( cd /tmp && exec 7</etc/hosts && { echo x; sleep 3; } | rd benv "$P" --clean DYLD_LIBRARY_PATH=/nonexistent DYLD_INSERT_LIBRARIES=/usr/lib/libSystem.B.dylib DH_PROVIDER_SERVICE=x FOO=bar PATH=/tmp/evil:/usr/bin HOME=/tmp/h TMPDIR=/tmp/t USER=u $dups \
		"$B/dh-run" --provider "$B/h0_env_provider" -- /usr/bin/env )
	rm -f "$RUN/closed-ran"; ( "$B/dh-run" --provider "$B/dh-provider" -- /usr/bin/touch "$RUN/closed-ran" <&- >&- 2>&- ); rc=$?
	check "bootstrap: dh-run with descriptors 0, 1 and 2 closed still starts the provider and the guest" "$rc:$([ -e "$RUN/closed-ran" ] && echo ran)" 0:ran
	check "bootstrap: the provider gets a fixed PATH, HOME and TMPDIR of the user's account, and the caller's USER" "$(grep '^ENV \(PATH\|HOME\|USER\|TMPDIR\)=' "$RUN/out-benv" | sort | tr '\n' ' ')" "ENV HOME=$home ENV PATH=/usr/bin:/bin:/usr/sbin:/sbin ENV TMPDIR=$tmp ENV USER=u "
	check "bootstrap: and no name outside the short list: no DYLD variable, no DH_ name, nothing else of the caller's" "$(sed -n 's/^ENV \([^=]*\)=.*/\1/p' "$RUN/out-benv" | grep -vxE 'PATH|HOME|USER|LOGNAME|TMPDIR|LANG|LC_ALL|LC_CTYPE|__CF_USER_TEXT_ENCODING' | wc -l | tr -d ' ')" 0
	check "bootstrap: and every name once, though the caller passed 40 entries of two" "$(sed -n 's/^ENV \([^=]*\)=.*/\1/p' "$RUN/out-benv" | sort | uniq -d | wc -l | tr -d ' ')" 0
	check "bootstrap: the guest keeps the caller's whole environment" "$(grep -c '^FOO=bar$' "$RUN/out-benv")" 1
	check "bootstrap: the provider has no descriptor above 2 (the caller passed fd 7)" "$(grep -c '^FD ' "$RUN/out-benv")" 0
	check "bootstrap: and its working directory is / (the caller was in /tmp) and its stdin is /dev/null" "$(grep '^\(CWD\|STDIN\) ' "$RUN/out-benv" | tr '\n' ' ')" "CWD / STDIN eof "
	# No program of this run's bin folder (provider, fake providers) is left: dh-run ends its provider on every path. Other runs' are not ours.
	local left="" pids="" t
	for t in 1 2 3 4 5 6; do
		left=$(ps -axo pid=,command= | awk -v p="$B/" 'index($2, p) == 1 { print $1 " " $2 }'); [ -z "$left" ] && break; sleep 0.5
	done
	check "bootstrap: no provider of this run is left running afterwards" "$(echo $left)" ""
	pids=$(echo "$left" | awk '{ print $1 }'); [ -z "$left" ] || kill $pids 2> /dev/null
}

if [ "${BASH_SOURCE[0]}" = "$0" ]; then
	set -uo pipefail
	D="$(cd "$(dirname "$0")/.." && pwd)"; REPO="$(cd "$D/../../.." && pwd)"; MS="$REPO/src/startup/mldr/macos/machsrv"; . "$REPO/src/startup/mldr/macos/host/host_arch.sh"
	ARCH=$HOST_ARCH; [ "${1:-}" = --host ] && ARCH=$2
	RUN="${BOOT_RUN:-$REPO/build-macos/darlinghost/boot-$(date +%Y%m%d-%H%M%S)-$$-$ARCH}"; mkdir -p "$RUN/bin"; B="$RUN/bin"; n=0; bad=0
	check() { n=$((n + 1)); if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: got $2, want $3"; bad=$((bad + 1)); fi; }
	bound() { local s=$1 out=$2; shift 2; perl -e 'alarm shift; exec @ARGV' "$s" "$@" > "$out"; }
	"$D/tools/build_host.sh" "$ARCH" "$B" > "$RUN/build-host.log" 2>&1 || { echo "FAIL build host"; exit 1; }
	clang -arch "$ARCH" -O1 -g -Wall -Wextra -Werror -Wno-unused-parameter -I"$D/provider" "$D/tests/h0_boot_probe.c" -o "$B/h0_boot_probe" > "$RUN/build-probe.log" 2>&1 || { echo "FAIL build probe"; exit 1; }
	clang -arch "$ARCH" -O1 -g -Wall -Wextra -Werror "$D/tests/h0_env_provider.c" -o "$B/h0_env_provider" > "$RUN/build-env.log" 2>&1 || { echo "FAIL build env provider"; exit 1; }
	ln -s /bin/sleep "$RUN/sleeper"
	bootstrap_cases
	echo "== $n cases, $bad failed"; [ $bad -eq 0 ]
fi
