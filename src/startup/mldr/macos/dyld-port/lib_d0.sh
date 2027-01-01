#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Sourced by libc.sh and corpus.sh: build and run helpers for programs run against our libSystem and the host's. The sourcing script
# sets HERE, T (launcher and dyld), D (its work dir with ls/, root/, ref/, work/), LS (libsystem dir), MUSL, R (the root) and, for mutate, MUT_CHECK.
limit() { perl -e 'alarm 30; exec @ARGV' -- "$@"; }
ref_limit() { perl -e 'alarm 300; exec @ARGV' -- "$@"; } # the host parses a long TZ on every call: a minute on a loaded Mac
sign() { codesign -s - -f "$@" 2> /dev/null; }
RES="$(clang -print-resource-dir)/include"
. "$LS/libc/darling_dir.sh"
guest() { # out source [extra clang flags]: no platform header or library is read
	local out="$1" src="$2"; shift 2
	clang -arch arm64 -O1 -Wall -Wno-unused-value -Wno-format-truncation -nostdinc -isystem "${INC:-$LS/libc/include}" -isystem "$RES" -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -L"$LS" -lSystem "$@" "$src" -o "$out" # arch-lint: guest
	sign "$out"
}
ref_build() { # out source: the same probe against the platform's own libSystem, the reference
	# the reference runs the same arm64 probe natively, so it takes the guest arch, not $HOST_ARCH
	clang -arch arm64 -O1 -Wall -Wno-unused-value -Wno-format-truncation "$2" -o "$1"; sign "$1" # arch-lint: guest
}
# --- run helpers: a fixed environment and directory, so the two builds see the same world
rc=0
run_ours() { # root prog args...
	local root="$1" prog="$2"; shift 2; rc=0
	(cd "$D/work" && limit env -i LIBC_T=abc LIBC_E= ${XENV[@]+"${XENV[@]}"} "$T/launch" --root "$root" "$T/dyld" "$root/app/$prog" "$@" < /dev/null > "$D/ours.out" 2> "$D/ours.err") || rc=$?
	echo "$rc" > "$D/ours.rc"
	ours_hung "$prog $*" || : # recorded; the caller still compares
}
# our guest killed by its alarm says nothing about a mutation, unless it is meant to hang (MAY_HANG=1)
ours_hung() { # label
	[ "$rc" = 142 ] && [ -z "${MAY_HANG:-}" ] || return 0
	: > "$REFC/bad"; echo "TEST ERROR: our guest for $1 ran into its alarm"; return 1
}
# A host reference runs once per script run and every mutation is compared with that output. A case whose files or clock
# differ between runs sets FRESH=1. A reference that is killed or times out, prints nothing where output is expected
# (QUIET=1 says it may), or is not repeated by a second run is a TEST ERROR: no verdict, never a caught mutation.
REFC="$D/refc/$(date +%Y%m%d-%H%M%S)-$$"; mkdir -p "$REFC"
REFK=
ref_get() { # key runner args...: ref.{out,err,rc} from this run's cache, else from the runner
	local key="$1" k; shift
	REFK="$REFC/$(printf '%s' "$key" | shasum | cut -d' ' -f1)"
	if [ -z "${FRESH:-}" ] && [ -e "$REFK.rc" ]; then
		for k in out err rc; do cp "$REFK.$k" "$D/ref.$k"; done
	else
		"$@"; rm -f "$REFK.ok"
		for k in out err rc; do cp "$D/ref.$k" "$REFK.$k"; done
	fi
}
ref_failed() { : > "$REFC/bad"; echo "TEST ERROR: the host reference for $1 failed ($2)"; return 1; }
ref_ran() { # label: 126 and up is a host program that could not run or was killed
	[ "$(cat "$D/ref.rc")" -lt 126 ] || { ref_failed "$1" "rc $(cat "$D/ref.rc")"; return 1; }
}
verdict() { # label runner args...: compares ours.* with ref.*; the runner repeats the reference
	local label="$1" k diff= oc; shift
	ref_ran "$label" || return 1
	[ -s "$D/ref.out" ] || [ -s "$D/ref.err" ] || [ -n "${QUIET:-}" ] || { ref_failed "$label" "no output"; return 1; }
	rc="$(cat "$D/ours.rc")"; ours_hung "$label" || return 1
	for k in out err rc; do
		[ "$k" = out ] && [ -n "${SKIP_OUT:-}" ] && continue
		cmp -s "$D/ours.$k" "$D/ref.$k" || { diff=$k; break; }
	done
	[ -n "$diff" ] || { : > "$REFK.ok"; return 0; } # ours equalled this output, so the host gave it in full
	if [ ! -e "$REFK.ok" ]; then
		for k in out err rc; do cp "$D/ref.$k" "$D/ref1.$k"; done
		"$@"
		for k in out err rc; do
			[ "$k" = out ] && [ -n "${SKIP_OUT:-}" ] && continue
			cmp -s "$D/ref1.$k" "$D/ref.$k" || { ref_failed "$label" "two runs differ"; return 1; }
		done
	fi
	oc="$(cat "$D/ours.rc")"
	echo "FAIL: $label differs on $diff (ours rc $oc)"; diff "$D/ref.$diff" "$D/ours.$diff" | head -10
	return 1
}
ref_exec() { # prog args...
	local prog="$1" r=0; shift
	(cd "$D/work" && ref_limit env -i LIBC_T=abc LIBC_E= ${XENV[@]+"${XENV[@]}"} "${REFDIR:-$D/ref}/$prog" "$@" < /dev/null > "$D/ref.out" 2> "$D/ref.err") || r=$?
	echo "$r" > "$D/ref.rc"
}
run_ref() { # prog args...
	ref_get "run_ref ${REFDIR-} ${XENV[*]-} :: $(printf '%q ' "$@")" ref_exec "$@"
}
XENV=()
die() { echo "FAIL: $*"; exit 1; }
same() { # root label prog args...: ours and the host reference agree on stdout, stderr and exit status
	local root="$1" label="$2" prog="$3"; shift 3
	run_ours "$root" "$prog" "$@"; run_ref "$prog" "$@"
	ref_ran "$label" || return 1
	# a probe that reports FAIL (or the self-checking ones exiting nonzero) on either side is a broken probe or host, not a match
	if grep -q '^FAIL' "$D/ref.out" "$D/ref.err"; then echo "FAIL: $label: the host run itself reports FAIL (harness error)"; grep -h '^FAIL' "$D/ref.out" "$D/ref.err" | head -5; : > "$REFC/bad"; return 1; fi
	if grep -q '^FAIL' "$D/ours.out" "$D/ours.err"; then echo "FAIL: $label: our run reports FAIL"; grep -h '^FAIL' "$D/ours.out" "$D/ours.err" | head -5; return 1; fi
	case "$prog" in malloc_stress|strerr_probe) [ "$(cat "$D/ref.rc")" = 0 ] || { echo "FAIL: $label: the host run exits $(cat "$D/ref.rc") (harness error)"; : > "$REFC/bad"; return 1; }
		[ "$(cat "$D/ours.rc")" = 0 ] || { echo "FAIL: $label: our run exits $(cat "$D/ours.rc")"; return 1; } ;; esac
	verdict "$label" ref_exec "$prog" "$@"
}
# the programs' own sizes: a 'missing' result would also compare equal, so each run must have produced output
nonempty() { [ -s "$D/ours.out" ] || [ -s "$D/ours.err" ] || { echo "FAIL: $1 produced no output at all"; return 1; }; }

mutate() { # name where file sed-expression expected-text: where is ours (this repo's libsystem dir), musl or darling (the fetched trees);
	# the suite must fail with the expected text, so another row failing (a loaded machine) catches nothing
	local name="$1" where="$2" file="$3" expr="$4" want="${5:?mutate needs the expected text}" M="$D/mut/$RUN/$1"
	mkdir -p "$M/root/usr/lib" "$M/root/app"
	local src="$M/src" mus="$MUSL" dl
	dl="$(darling_dir "$MUSL" "$REPO")"
	mkdir -p "$src"; cp -R "$LS/." "$src/"
	if [ "$where" = musl ]; then
		mus="$M/musl"; mkdir -p "$mus"; cp -R "$MUSL/src" "$MUSL/include" "$MUSL/arch" "$MUSL/tools" "$mus/"
		cp "$mus/$file" "$mus/$file.orig"; sed -i '' -e "$expr" "$mus/$file"
		cmp -s "$mus/$file" "$mus/$file.orig" && { echo "FAIL: mutation $name changed nothing"; exit 1; }
	elif [ "$where" = darling ]; then # the fetched tree stays pristine (its pin is checked): the mutant build edits its own copy
		sed -e "$expr" "$dl/$file" | cmp -s - "$dl/$file" && { echo "FAIL: mutation $name changed nothing"; exit 1; }
		printf '%s\n' "$expr" > "$src/libc/mutate.sed"
		sed -i '' -e '/darling-patches.*; done$/a\
sed -i "" -f "$HERE/mutate.sed" "$T/'"$file"'"
' "$src/libc/build_libc.sh"
		grep -q mutate.sed "$src/libc/build_libc.sh" || { echo "FAIL: mutation $name: build_libc.sh has no place for it"; exit 1; }
	else
		cp "$src/$file" "$src/$file.orig"; sed -i '' -e "$expr" "$src/$file"
		cmp -s "$src/$file" "$src/$file.orig" && { echo "FAIL: mutation $name changed nothing"; exit 1; }
	fi
	rm -f "$src/$file.orig" 2> /dev/null || true # a copy this function made
	DARLING_LIBC="$dl" MUSL="$mus" MUSL_UNPINNED=1 "$src/build.sh" "$src" "$M/out" > "$M/build.log" 2>&1 || { echo "FAIL: mutation $name does not build (a probe error, not a catch)"; tail -5 "$M/build.log"; exit 1; }
	cp "$M/out/libSystem.B.dylib" "$M/root/usr/lib/"
	cp -R "$R/app/." "$M/root/app/"
	case "$file" in libc/include/*) declare -F rebuild_guests > /dev/null && rebuild_guests "$M/root/app" "$src/libc/include" ;; esac # a header mutation needs guests built with it
	local mr; mr="$(cd "$M/root" && pwd -P)"
	local caught=1
	rm -f "$REFC/bad"
	if $MUT_CHECK "$mr" > "$M.log" 2>&1; then caught=0; fi
	[ ! -e "$REFC/bad" ] || { echo "FAIL: mutation '$name' has no verdict: $(grep -m1 -e '^TEST ERROR' -e 'harness error' "$M.log")"; exit 1; }
	[ "$caught" = 1 ] || { echo "FAIL: mutation '$name' survived the suite"; exit 1; }
	grep -qF -- "$want" "$M.log" || { echo "FAIL: mutation '$name' failed for another reason than '$want':"; head -20 "$M.log"; exit 1; }
	rm -rf -- "$M/src" "$M/musl" "$M/out" "$M/root" # a run's trees are about 0.4 GB; the logs stay
	echo "ok: mutation '$name' is caught ($(head -1 "$M.log" | cut -c1-200))"
}
