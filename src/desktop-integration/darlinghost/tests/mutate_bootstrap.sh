#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Red proofs for the host bootstrap: each probe plants one defect in a scratch copy (outside the worktree; the copy has its own machsrv) and
# h0_bootstrap.sh must then print a FAIL line. Usage: mutate_bootstrap.sh [--host ARCH] [NAME...]. Ends 1 if a defect stayed green.
set -uo pipefail
D="$(cd "$(dirname "$0")/.." && pwd)"; REPO="$(cd "$D/../../.." && pwd)"; ARCHARG=(); [ "${1:-}" = --host ] && { ARCHARG=(--host "$2"); shift 2; }
bad=0
T="${TMPDIR:-/tmp}"
# mut NAME FILE-under-src SED-EXPR CASE-REGEX [FILE2 SED-EXPR2]: the expression must change the file, and the case whose FAIL line matches CASE-REGEX must go red
mut() {
	local name=$1 file=$2 expr=$3 want=$4 file2=${5:-} expr2=${6:-} S
	SEEN+="$name "; [ -z "${ONLY:-}" ] || case " $ONLY " in *" $name "*) ;; *) return ;; esac
	S=$(mktemp -d "$T/mutbs.XXXXXX") || exit 2; ran=$((ran + 1))
	mkdir -p "$S/src/startup/mldr/macos" "$S/src/desktop-integration" "$S/build-macos"
	cp -R "$REPO/src/startup/mldr/macos/machsrv" "$REPO/src/startup/mldr/macos/host" "$S/src/startup/mldr/macos/"
	cp -R "$D" "$S/src/desktop-integration/darlinghost"
	sed -i '' -e "$expr" "$S/src/$file"
	[ -z "$file2" ] || sed -i '' -e "$expr2" "$S/src/$file2" # a second change in another file, where one defect is covered by another mechanism
	if cmp -s "$S/src/$file" "$REPO/src/$file"; then echo "BROKEN $name: the expression changed nothing"; bad=$((bad + 1)); rm -rf "$S"; return; fi
	local out; out=$("$S/src/desktop-integration/darlinghost/tests/h0_bootstrap.sh" ${ARCHARG[@]+"${ARCHARG[@]}"} 2>&1)
	if grep -q '^FAIL build' <<<"$out"; then echo "BROKEN $name: the mutant does not build"; bad=$((bad + 1))
	elif grep -qE "^FAIL bootstrap: .*($want)" <<<"$out"; then echo "red   $name: $(grep -c '^FAIL bootstrap' <<<"$out") cases, the expected one among them"; else echo "GREEN $name (no FAIL line matching $want)"; bad=$((bad + 1)); fi
	rm -rf "$S"
}
ONLY="$*"; ran=0; SEEN=" "
# the unchanged tree first: a broken or overloaded machine must not make every defect look caught
if [ -z "$ONLY" ]; then
	out=$("$D/tests/h0_bootstrap.sh" ${ARCHARG[@]+"${ARCHARG[@]}"} 2>&1); if grep -q '^FAIL' <<<"$out" || ! grep -q ' 0 failed' <<<"$out"; then echo "the unchanged tree is not green:"; grep '^FAIL\|cases' <<<"$out"; exit 1; fi
fi
DR=desktop-integration/darlinghost/provider/dh_run.c PV=desktop-integration/darlinghost/provider/dh_provider.c RP=desktop-integration/darlinghost/provider/dh_regport.h
mut run-keeps-triple-after-spawn "$DR" 's/^\tif (as_provider \&\& dh_regport_clear()) return rc ? -1 : -2;.*$//' 'guest|driver'
# Not a probe: dh-run's first emptying at its start. The provider's triple replaces the whole set and is emptied after the spawn, before any guest or driver,
# so removing the first one changes nothing anybody can see; it stays as the defence should a spawn ever come before the provider's.
mut driver-gets-host-bootstrap "$DR" 's/spawn_grp(dv, &dpid, 1, 0, NULL, NULL)/spawn_grp(dv, \&dpid, 1, 1, NULL, NULL)/' 'driver'
mut guest-gets-host-bootstrap startup/mldr/macos/machsrv/machsrv.c 's/posix_spawnattr_setspecialport_np(&at, s->service, TASK_BOOTSTRAP_PORT)/posix_spawnattr_setspecialport_np(\&at, bootstrap_port + 0 * s->service, TASK_BOOTSTRAP_PORT)/' 'guest'
mut provider-keeps-bs-right "$PV" 's/^\tmach_port_deallocate(mach_task_self(), bs);$//' 'port baseline'
mut provider-keeps-registration "$RP" 's/if (ok \&\& dh_regport_clear())/if (ok \&\& 0)/' 'registration is cleared'
mut provider-takes-inherited-port "$RP" 's/ok = n == 3 \&\& MACH_PORT_VALID(a\[0\]) \&\& a\[0\] == a\[1\] \&\& a\[0\] == a\[2\] \&\& a\[0\] != bootstrap_port;/ok = n >= 1 \&\& MACH_PORT_VALID(a[0]);/' 'only inherited'
mut provider-keeps-extra-rights "$RP" 's/for (mach_msg_type_number_t i = ok ? 1 : 0; i < n; i++) if (MACH_PORT_VALID(a\[i\])) mach_port_deallocate(mach_task_self(), a\[i\]);/;/' 'port baseline'
mut provider-gets-caller-env "$DR" 's/char \*\*penv = as_provider ? provider_env(home, tmp) : environ;/char **penv = as_provider ? (provider_env_free(provider_env(home, tmp)), environ) : environ;/;s/provider_env_free(penv);//' 'no name outside|fixed PATH'
mut provider-path-not-fixed "$DR" 's|PATH=/usr/bin:/bin:/usr/sbin:/sbin|PATH=/tmp/evil:/usr/bin|' 'fixed PATH'
mut provider-env-allows-dyld "$DR" 's/"__CF_USER_TEXT_ENCODING", 0/"__CF_USER_TEXT_ENCODING", "DYLD_LIBRARY_PATH", 0/;s/sizeof provider_env_names \/ sizeof \*provider_env_names + 1/16/' 'no name outside'
mut provider-takes-mac-bootstrap "$RP" 's/ \&\& a\[0\] != bootstrap_port;/;/' 'only inherited'
mut provider-inherits-descriptors "$DR" 's/ | POSIX_SPAWN_CLOEXEC_DEFAULT//' 'no descriptor'
mut provider-keeps-caller-cwd "$DR" 's/ || posix_spawn_file_actions_addchdir_np(&fa, "\/")//' 'working directory'
mut provider-home-from-caller "$DR" 's/val = home; \/\/ not the caller/val = getenv("HOME") + 0 * (long)(home != 0); \/\/ not the caller/' 'fixed PATH, HOME'
mut provider-caller-tmpdir "$DR" 's/else if (!strcmp(\*n, "TMPDIR")) val = tmp;/else if (!strcmp(*n, "TMPDIR")) val = getenv("TMPDIR") + 0 * (long)(tmp != 0);/' 'fixed PATH, HOME'
mut provider-stdin-inherited "$DR" 's/ || posix_spawn_file_actions_addopen(&fa, 0, "\/dev\/null", O_RDONLY, 0)//' 'stdin is'
mut provider-env-duplicates "$DR" 's/>= 0) k++;/>= 0) { k++; if (!strcmp(*n, "USER")) v[k++] = "USER=dup"; }/;s/sizeof provider_env_names \/ sizeof \*provider_env_names + 1/16/' 'every name once'
mut run-closed-stdout "$DR" 's/^\tfor (int fd = 0; fd < 3; fd++) if (fcntl.*$//' 'closed'
# Not reachable by a test: a failing mach_ports_register(NULL, 0). The mutant above (the clearing skipped) is what a failed clearing would look like.
mut leftover-process-in-bin "desktop-integration/darlinghost/tests/h0_bootstrap.sh" 's|^\tlocal left="" pids="" t$|\tln -s /bin/sleep "$B/leftover"; "$(cd "$B" \&\& pwd -P)/leftover" 60 \& disown; local left="" pids="" t|' 'no provider of this run' # proves that the last case sees a program of the run's bin folder (and ends it)
NOWATCH='s/ dispatch_resume(launcher_src); }$/ }/' # the launcher's death is not noticed: the provider's own end is then left to dh-run alone
mut provider-never-ended "$DR" 's/^\tif (p <= 0) return;$/\treturn;/' 'no provider of this run' "$PV" "$NOWATCH" # dh-run never ends its provider
mut provider-no-own-group "$DR" 's/posix_spawnattr_setflags(&at, POSIX_SPAWN_SETPGROUP | POSIX_SPAWN_CLOEXEC_DEFAULT)/posix_spawnattr_setflags(\&at, POSIX_SPAWN_CLOEXEC_DEFAULT)/' 'no provider of this run' "$PV" "$NOWATCH" # the group kill finds nothing
mut launcher-not-watched "$PV" 's/ dispatch_resume(launcher_src); }$/ }/' 'ends within 2 s' # nobody listens for the launcher's death
mut launcher-gone-ends-at-once "$PV" 's/^\tif (!nconns()) { fprintf(stderr, "dh-provider: no connection left/\tif (1) { fprintf(stderr, "dh-provider: no connection left/' 'stays|answers the guest' # a connected guest loses its provider
mut launcher-gone-takes-connects "$PV" 's/^\tif (launcher_gone) { refuse(h, DH_E_PROVIDER_GONE); return; }.*$//' 'PROVIDER_GONE' # a new connection after the launcher died
mut launcher-gone-never-ends "$PV" 's/^\tif (launcher_gone \&\& !nconns()) {.*$//' 'after the guest' # the provider waits for ever after the last guest
mut parent-1-not-gone "$PV" 's/^\tif (parent > 1) launcher_src = /\tlauncher_src = /' 'starter exited|ends by itself within 3 s' # a starter that is gone before main, so the parent is launchd
mut provider-no-sigpipe-handler "$PV" 's/sigaction(SIGPIPE, \&pa, 0); } \/\/ before the first output/sigaction(SIGUSR2, \&pa, 0); } \/\/ before the first output/' 'still answers PING' # a dead stderr reader ends the provider
mut run-ignores-sigpipe "$DR" 's/\.sa_handler = on_sigpipe, \.sa_flags = SA_RESTART/.sa_handler = (on_sigpipe(0), SIG_IGN), .sa_flags = SA_RESTART/' 'default SIGPIPE' # every program dh-run starts would inherit it
mut provider-client-port-kobject "$PV" 's/if (!dh_bell_target_ok(client)) { refuse(h, DH_E_INVAL); return; }//' 'as the client port' # the provider would send DISCONNECTED to a kernel object and die
mut run-no-sigpipe-handler "$DR" 's/sigaction(SIGPIPE, \&pa, 0); }$/sigaction(SIGUSR2, \&pa, 0); }/' 'reader of dh-run' # a dead reader of stderr would end dh-run before its teardown
mut provider-client-not-send-dropped "$PV" 's/disposition == MACH_MSG_TYPE_PORT_SEND_ONCE) { refuse(h, DH_E_INVAL); return; }/disposition == MACH_MSG_TYPE_PORT_SEND_ONCE) return;/' 'as client, send' # the client is left with the notice of a dropped reply right
for o in $ONLY; do [[ "$SEEN" == *" $o "* ]] || { echo "BROKEN $o: no probe of this name"; bad=$((bad + 1)); }; done
[ "$ran" -gt 0 ] || { echo "BROKEN: no probe ran"; bad=$((bad + 1)); }
echo "== $ran probes, $bad not red"; [ $bad -eq 0 ]
