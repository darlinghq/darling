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
	# dh-run ended with KILL (or a crash): its provider ends by itself. Without a connection at once; with one, when the guest has gone, and no
	# new CONNECT is taken meanwhile. The provider of THIS dh-run is the child of its pid; gone = no such process.
	local rp pp gp i st
	gone() { for i in $(seq 40); do kill -0 "$1" 2> /dev/null || return 0; sleep 0.05; done; return 1; }
	kid() { ps -axo pid=,ppid=,command= | awk -v pp="$1" -v w="$2" '$2 == pp && index($3, w) { print $1; exit }'; }
	up() { for i in $(seq 100); do grep -q 'dh-provider: up' "$1" 2> /dev/null && return 0; sleep 0.1; done; return 1; }
	local pd; pd=$(cd "$B" && pwd -P)
	"$B/dh-run" --provider "$B/dh-provider" -- /bin/sleep 30 > /dev/null 2> "$RUN/err-kill1" & rp=$!
	up "$RUN/err-kill1"; pp=$(kid $rp "$pd/dh-provider"); gp=$(kid $rp /bin/sleep); kill -9 $rp; wait $rp 2> /dev/null
	check "bootstrap: dh-run killed, no guest connected: the provider ends within 2 s" "$([ -n "$pp" ] && gone $pp && echo gone)" gone
	check "bootstrap: and says why" "$(grep -c 'dh-provider: the launcher (our parent process) is gone' "$RUN/err-kill1")" 1
	[ -z "$gp" ] || kill $gp 2> /dev/null
	rm -f "$RUN/kill-ready" "$RUN/kill-go" "$RUN/kill-out"
	"$B/dh-run" --provider "$B/dh-provider" -- "$B/h0_boot_client" hold "$RUN/kill-ready" "$RUN/kill-go" "$RUN/kill-out" > /dev/null 2> "$RUN/err-kill2" & rp=$!
	for i in $(seq 100); do [ -e "$RUN/kill-ready" ] && break; sleep 0.1; done
	pp=$(kid $rp "$pd/dh-provider"); gp=$(kid $rp h0_boot_client); kill -9 $rp; wait $rp 2> /dev/null; sleep 0.5
	check "bootstrap: dh-run killed while a guest is connected: the provider stays" "$(kill -0 "$pp" 2> /dev/null && echo alive)" alive
	touch "$RUN/kill-go"; for i in $(seq 100); do [ -s "$RUN/kill-out" ] && break; sleep 0.1; done
	check "bootstrap: and answers the guest's PING, but a new CONNECT gets DH_E_PROVIDER_GONE (-11)" "$(sed 's/ pv=.*//' "$RUN/kill-out" 2> /dev/null)" "ping=0 connect=-11"
	check "bootstrap: the provider ends within 2 s after the guest's end" "$([ -n "$pp" ] && gone $pp && echo gone)" gone
	[ -z "$gp" ] || kill $gp 2> /dev/null; [ -z "$pp" ] || kill $pp 2> /dev/null
	check "bootstrap: a guest of dh-run starts with the default SIGPIPE (dh-run and the provider use a handler, never SIG_IGN)" "$(grep -c 'sigpipe=default' "$RUN/kill-out")" 1
	# stderr is a pipe whose reader dies together with dh-run: the provider's "launcher is gone" line must not end it while a guest is connected
	local rdp; rm -f "$RUN/pipe-ready" "$RUN/pipe-go" "$RUN/pipe-out" "$RUN/pipe-reader"
	perl -e 'pipe(R, W); $p = fork; if (!$p) { close W; open STDIN, "<&R"; exec "/bin/sleep", "60" } close R; open(F, ">", shift); print F "$p\n"; close F; open STDERR, ">&W"; close W; exec @ARGV' "$RUN/pipe-reader" \
		"$B/dh-run" --provider "$B/dh-provider" -- "$B/h0_boot_client" hold "$RUN/pipe-ready" "$RUN/pipe-go" "$RUN/pipe-out" > /dev/null & rp=$!
	for i in $(seq 100); do [ -e "$RUN/pipe-ready" ] && break; sleep 0.1; done
	rdp=$(cat "$RUN/pipe-reader" 2> /dev/null); pp=$(kid $rp "$pd/dh-provider"); gp=$(kid $rp h0_boot_client)
	[ -z "$rdp" ] || kill -9 $rdp; kill -9 $rp; wait $rp 2> /dev/null; sleep 0.5
	touch "$RUN/pipe-go"; for i in $(seq 100); do [ -s "$RUN/pipe-out" ] && break; sleep 0.1; done
	check "bootstrap: dh-run and the reader of its stderr pipe killed, a guest connected: the provider still answers PING" "$(sed 's/ pv=.*//' "$RUN/pipe-out" 2> /dev/null)" "ping=0 connect=-11"
	check "bootstrap: and ends within 2 s after the guest's end" "$([ -n "$pp" ] && gone $pp && echo gone)" gone
	[ -z "$gp" ] || kill $gp 2> /dev/null; [ -z "$pp" ] || kill $pp 2> /dev/null
	# dh-run loses its own SIGPIPE handler: its stderr is a pipe whose reader died, then the provider is killed, and the line "provider exited" would kill dh-run
	# with SIGPIPE (141) before its cleanup; with the handler it returns 6 and the guest is gone
	rm -f "$RUN/dr-ready" "$RUN/dr-go" "$RUN/dr-out" "$RUN/dr-reader"
	perl -e 'pipe(R, W); $p = fork; if (!$p) { close W; open STDIN, "<&R"; exec "/bin/sleep", "60" } close R; open(F, ">", shift); print F "$p\n"; close F; open STDERR, ">&W"; close W; exec @ARGV' "$RUN/dr-reader" \
		"$B/dh-run" --provider "$B/dh-provider" -- "$B/h0_boot_client" hold "$RUN/dr-ready" "$RUN/dr-go" "$RUN/dr-out" > /dev/null & rp=$!
	for i in $(seq 100); do [ -e "$RUN/dr-ready" ] && [ -s "$RUN/dr-reader" ] && break; sleep 0.1; done
	pp=$(kid $rp "$pd/dh-provider"); gp=$(kid $rp h0_boot_client)
	kill -9 "$(cat "$RUN/dr-reader")" 2> /dev/null; sleep 0.3; [ -z "$pp" ] || kill -9 $pp; wait $rp; rc=$?
	check "bootstrap: the reader of dh-run's stderr dead, then the provider killed: dh-run ends with 6 and the guest is gone, not 141" "$rc:$([ -n "$gp" ] && gone $gp && echo gone)" 6:gone
	# a kernel object as the CONNECT's client port: a send to it kills the sender (EXC_GUARD), and the provider sends DISCONNECTED to that port. Refused with
	# DH_E_INVAL (-1); a PING and a plain CONNECT of the same guest go on working, so the provider lives
	local kk kname=(x "memory entry" semaphore "host port" clock)
	for kk in 1 2 3 4; do
		rm -f "$RUN/ko-out" "$RUN/ko-ready"
		bound 60 /dev/null "$B/dh-run" --provider "$B/dh-provider" -- "$B/h0_boot_client" kobj $kk "$RUN/ko-out" "$RUN/ko-ready" 2> "$RUN/err-ko$kk"; rc=$?
		check "bootstrap: a ${kname[$kk]} as the client port: CONNECT gets DH_E_INVAL, the provider answers a PING and a plain CONNECT" "$(cat "$RUN/ko-out" 2> /dev/null):dh-run=$rc" "kobj=-1 ping=0 again=0:dh-run=0"
	done
	# Send-once rights that the kernel gave the guest, sent to the provider: the reply right of the guest's own exception message (it is its own exception
	# handler), and the PREVIOUS right that a second mach_port_request_notification returns (dead name, send possible, no senders); each as reply port of a PING,
	# as reply port of a CONNECT and as a CONNECT's client port descriptor (the provider answers DH_E_INVAL, status=-1: it is not a send right). One process per way, a mark written with write(2) just before and just after the
	# send. Measured: the exception right as reply port gets the sender killed AT the send (mark "before" only, 137), as a descriptor the kernel
	# refuses it (MACH_SEND_INVALID_RIGHT, 0x1000000a, the provider never sees it); the control that skips only the send lives equally long; the other rights
	# reach the provider and are harmless (both marks). After each way a second program is answered by the provider of the same pid.
	cat > "$RUN/snd.sh" <<- 'EOF'
		C=$1; kind=$2; how=$3; mode=$4; mk=$5; ko=$6; res=$7
		pp() { ps -axo pid=,ppid=,command= | awk -v pp=$PPID '$2 == pp && index($3, "dh-provider") { print $1; exit }'; }
		p1=$(pp); "$C" snd "$kind" "$how" "$mk" "$mode"; rc=$?; p2=$(pp)
		"$C" kobj 0 "$ko" "$ko.ready"
		echo "$rc $([ -n "$p1" ] && [ "$p1" = "$p2" ] && echo same) $(tr '\n' , < "$mk") $(cat "$ko")" > "$res"
	EOF
	local kd hw md want sc
	for kd in exc dead poss nosend; do for hw in ping connect client; do for md in send nosend; do
		[ $md = nosend ] && [ $kd != exc ] && continue
		rm -f "$RUN/sn-mk" "$RUN/sn-ko" "$RUN/sn-ko.ready" "$RUN/sn-res"
		bound 60 /dev/null "$B/dh-run" --provider "$B/dh-provider" -- /bin/sh "$RUN/snd.sh" "$B/h0_boot_client" $kd $hw $md "$RUN/sn-mk" "$RUN/sn-ko" "$RUN/sn-res" 2> "$RUN/err-sn-$kd-$hw-$md"; rc=$?
		want="0 same before,after_kr=0, kobj=0 ping=0 again=0"
		[ $hw = client ] && want="0 same before,after_kr=0,status=-1, kobj=0 ping=0 again=0" # refused with DH_E_INVAL, not dropped
		if [ $kd = exc ] && [ $md = send ]; then want="137 same before, kobj=0 ping=0 again=0"; [ $hw = client ] && want="0 same before,after_kr=0x1000000a,status=none, kobj=0 ping=0 again=0"; fi
		[ $kd = exc ] && [ $md = nosend ] && [ $hw = client ] && want="0 same before,after_kr=0,status=none, kobj=0 ping=0 again=0"
		check "bootstrap: send-once right ($kd) as $hw, $md: '$want', the provider answers a second program, same pid" "$(cat "$RUN/sn-res" 2> /dev/null):dh-run=$rc" "$want:dh-run=0"
	done; done; done
	# dh-run gone before the check-in: a registered port that is dead
	"$P" --set-dead "$B/dh-provider" > /dev/null 2> "$RUN/err-kill3"; rc=$?
	check "bootstrap: a launcher that is dead before the provider's check-in: the provider ends with 3 at once" "$rc" 3
	# connects in a loop while dh-run is killed: every answer is OK or PROVIDER_GONE, in time, and OK never follows GONE
	rm -f "$RUN/kill-ready" "$RUN/loop-out"
	"$B/dh-run" --provider "$B/dh-provider" -- "$B/h0_boot_client" loop 200 "$RUN/loop-out" "$RUN/kill-ready" > /dev/null 2> "$RUN/err-kill4" & rp=$!
	for i in $(seq 100); do [ -e "$RUN/kill-ready" ] && break; sleep 0.1; done
	sleep 0.1; pp=$(kid $rp "$pd/dh-provider"); gp=$(kid $rp h0_boot_client); kill -9 $rp; wait $rp 2> /dev/null
	for i in $(seq 100); do [ -z "$gp" ] || kill -0 $gp 2> /dev/null || break; sleep 0.1; done
	check "bootstrap: 200 connects while dh-run is killed: 200 answers, each OK (0) or PROVIDER_GONE (-11), none later than 1 s" "$(wc -l < "$RUN/loop-out" | tr -d ' '):$(grep -cvE '^(0|-11)$' "$RUN/loop-out")" 200:0
	check "bootstrap: and both answers happened: at least one OK and at least one PROVIDER_GONE" "$(grep -c '^0$' "$RUN/loop-out" | awk '{ print ($1 > 0) }'):$(grep -c '^-11$' "$RUN/loop-out" | awk '{ print ($1 > 0) }')" 1:1
	check "bootstrap: and after the first PROVIDER_GONE never OK again" "$(awk '$1 == -11 { g = 1 } g && $1 == 0 { b++ } END { print b + 0 }' "$RUN/loop-out")" 0
	[ -z "$pp" ] || { gone $pp || kill $pp 2> /dev/null; }
	# Two guests of one dh-run (the direct guest starts them one after the other): one provider, the same pidversion, each its own connection; the first
	# ends, the second goes on working, then the direct guest ends and the provider ends with it (dh-run is a test host: known-issues.md).
	local R="$RUN/two"; rm -rf "$R"; mkdir "$R"
	cat > "$R/guest.sh" <<EOS
C="$B/h0_boot_client"; R="$R"
"\$C" hold "\$R/r1" "\$R/g1" "\$R/o1" & A=\$!
i=0; while [ ! -e "\$R/r1" ] && [ \$i -lt 100 ]; do sleep 0.1; i=\$((i + 1)); done
"\$C" hold "\$R/r2" "\$R/g2" "\$R/o2" & Bp=\$!
i=0; while [ ! -e "\$R/r2" ] && [ \$i -lt 100 ]; do sleep 0.1; i=\$((i + 1)); done
touch "\$R/g1"; wait \$A
touch "\$R/g2"; wait \$Bp
exit 0
EOS
	"$B/dh-run" --provider "$B/dh-provider" -- /bin/sh "$R/guest.sh" > /dev/null 2> "$RUN/err-two"; rc=$?
	check "bootstrap: a direct guest that starts two guests one after the other: dh-run ends with its status" "$rc" 0
	check "bootstrap: both connected to the same provider (the same pidversion) and the first's end did not touch the second: PING and a new CONNECT work" "$(cat "$R/o1" "$R/o2" 2> /dev/null | sed 's/ pv=.*//' | tr '\n' ' ')$(cat "$R/o1" "$R/o2" 2> /dev/null | sed 's/.* pv=//' | sort -u | wc -l | tr -d ' ')" "ping=0 connect=0 ping=0 connect=0 1"
	check "bootstrap: all four connections were closed when it went (the provider is reaped with dh-run: the last case shows nothing is left)" "$(grep -c 'dh-provider: teardown' "$RUN/err-two")" 4
	# A provider whose starter exited before its main (started suspended by the probe, machsrv still alive): its parent is launchd, it ends by itself.
	bound 60 "$RUN/out-orphan" "$B/h0_provider_test" "$B/dh-provider" "$RUN/orphan.log" orphan "$B/h0_boot_probe" 2> /dev/null
	check "bootstrap: a provider whose starter exited before its main checks in" "$(grep -c '^ok   orphan: a provider whose starter' "$RUN/out-orphan")" 1
	check "bootstrap: and ends by itself within 3 s (parent is launchd), though machsrv still lives" "$(grep -c '^ok   orphan: and ends by itself' "$RUN/out-orphan")" 1
	# stderr is a pipe that nobody reads and that is full: the provider's lines wait on a thread of their own (dh_log.h), so no guest waits for them.
	bound 90 "$RUN/out-pipe" "$B/h0_provider_test" "$B/dh-provider" "$RUN/pipe.log" pipe 2> /dev/null
	check "log: stderr full and unread: connects and PINGs are answered, 3000 driver messages and the count of unlogged ones (8 cases)" "$(grep -c '^ok   pipe: ' "$RUN/out-pipe")" 8
	bound 60 "$RUN/out-pipeend" "$B/h0_provider_test" "$B/dh-provider" "$RUN/pipeend.log" pipeend "$B/h0_boot_probe" 2> /dev/null
	check "log: a provider with no parent and a full stderr ends within 2 s" "$(grep -c '^ok   pipeend: ' "$RUN/out-pipeend")" 2
	bound 60 "$RUN/out-pipelast" "$B/h0_provider_test" "$B/dh-provider" "$RUN/pipelast.log" pipelast "$B/h0_boot_probe" 2> /dev/null
	check "log: the last line of a provider that ends by itself is written (the flush at the end)" "$(grep -c '^ok   pipelast: ' "$RUN/out-pipelast")" 1
	# dh-run's last line ("provider exited") comes after every process is reaped and only if stderr takes it at once: a full stderr must not hold dh-run.
	bound 60 "$RUN/out-once" "$B/dh-run" --provider "$B/h0_once_provider" -- "$RUN/sleeper" 20 2> "$RUN/err-once"; rc=$?
	check "dh-run: the provider ended right after its PING (before the guest starts): exit status 6" "$rc" 6
	check "dh-run: and the line says so" "$(grep -c 'dh-run: provider exited' "$RUN/err-once")" 1
	local F="$RUN/fullfifo" holder dr pp i; mkfifo "$F"
	perl -e 'use Fcntl; sysopen(F, $ARGV[0], O_RDWR) or exit 1; sleep 90' "$F" & holder=$!
	startb 60 "$RUN/out-full" "$B/dh-run" --provider "$B/dh-provider" -- "$RUN/sleeper" 40 2> "$F"; dp=$LASTB
	for i in $(seq 100); do dr=$(pgrep -f "^$B/dh-run --provider $B/dh-provider -- $RUN/sleeper 40" | head -1); pp=$(pgrep -P "${dr:-1}" -f "$B/dh-provider" | head -1); [ -n "$pp" ] && pgrep -f "^$RUN/sleeper 40" > /dev/null && break; sleep 0.1; done
	perl -e 'use Fcntl; sysopen(F, $ARGV[0], O_WRONLY | O_NONBLOCK) or exit 1; my $b = "x" x 4096; 1 while syswrite(F, $b)' "$F"
	kill -KILL "$pp"; endb $dp; rc=$?; kill "$holder" 2> /dev/null
	check "dh-run: the provider killed while stderr is full and unread: dh-run still ends, with status 6" "$rc" 6
	# No program of this run's bin folder (provider, fake providers) is left: dh-run ends its provider on every path. Other runs' are not ours.
	local left="" pids="" t
	for t in 1 2 3 4 5 6; do
		left=$(ps -axo pid=,command= | awk -v p="$(cd "$B" && pwd -P)/" 'index($2, p) == 1 { print $1 " " $2 }'); [ -z "$left" ] && break; sleep 0.5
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
	clang -arch "$ARCH" -O1 -g -Wall -Wextra -Werror -I"$D/provider" -I"$D/include" "$D/tests/h0_boot_client.c" "$D/provider/dh_bootstrap_raw.c" -o "$B/h0_boot_client" > "$RUN/build-client.log" 2>&1 || { echo "FAIL build boot client"; exit 1; }
	ln -s /bin/sleep "$RUN/sleeper"
	MS="$REPO/src/startup/mldr/macos/machsrv"
	clang -arch "$ARCH" -O1 -g -Wall -Wextra -Wno-unused-parameter -Werror -I"$D/include" -I"$D/provider" -I"$MS" "$D/tests/h0_provider_test.c" "$D/provider/dh_bootstrap_raw.c" "$MS/machsrv.c" "$MS/xpc_lookup.c" "$MS/xpc_dict.c" "$MS/proxy.c" -o "$B/h0_provider_test" > "$RUN/build-ptest.log" 2>&1 || { echo "FAIL build provider test"; exit 1; }
	bootstrap_cases
	echo "== $n cases, $bad failed"; [ $bad -eq 0 ]
fi
