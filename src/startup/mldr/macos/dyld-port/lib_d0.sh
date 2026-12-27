#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Sourced by libc.sh and corpus.sh: build and run helpers for programs run against our libSystem and the host's. The sourcing script
# sets HERE, T (launcher and dyld), D (its work dir with ls/, root/, ref/, work/), LS (libsystem dir), MUSL, R (the root) and, for mutate, MUT_CHECK.
limit() { perl -e 'alarm 30; exec @ARGV' -- "$@"; }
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
}
run_ref() { # prog args...
	local prog="$1"; shift; rc=0
	(cd "$D/work" && limit env -i LIBC_T=abc LIBC_E= ${XENV[@]+"${XENV[@]}"} "${REFDIR:-$D/ref}/$prog" "$@" < /dev/null > "$D/ref.out" 2> "$D/ref.err") || rc=$?
	echo "$rc" > "$D/ref.rc"
}
# a host reference that dies or reports FAIL says nothing about a mutation: no verdict, never a caught one
REFC="$D/refc/$(date +%Y%m%d-%H%M%S)-$$"; mkdir -p "$REFC"
ref_failed() { : > "$REFC/bad"; echo "TEST ERROR: the host reference for $1 failed ($2)"; return 1; }
XENV=()
die() { echo "FAIL: $*"; exit 1; }
same() { # root label prog args...: ours and the host reference agree on stdout, stderr and exit status
	local root="$1" label="$2" prog="$3"; shift 3
	run_ours "$root" "$prog" "$@"; run_ref "$prog" "$@"
	[ "$(cat "$D/ref.rc")" -lt 126 ] || { ref_failed "$label" "rc $(cat "$D/ref.rc")"; return 1; }
	# a probe that reports FAIL (or the self-checking ones exiting nonzero) on either side is a broken probe or host, not a match
	if grep -q '^FAIL' "$D/ref.out" "$D/ref.err"; then echo "FAIL: $label: the host run itself reports FAIL (harness error)"; grep -h '^FAIL' "$D/ref.out" "$D/ref.err" | head -5; : > "$REFC/bad"; return 1; fi
	if grep -q '^FAIL' "$D/ours.out" "$D/ours.err"; then echo "FAIL: $label: our run reports FAIL"; grep -h '^FAIL' "$D/ours.out" "$D/ours.err" | head -5; return 1; fi
	case "$prog" in malloc_stress|strerr_probe) [ "$(cat "$D/ref.rc")" = 0 ] || { echo "FAIL: $label: the host run exits $(cat "$D/ref.rc") (harness error)"; : > "$REFC/bad"; return 1; }
		[ "$(cat "$D/ours.rc")" = 0 ] || { echo "FAIL: $label: our run exits $(cat "$D/ours.rc")"; return 1; } ;; esac
	for k in out err rc; do
		cmp -s "$D/ours.$k" "$D/ref.$k" || { echo "FAIL: $label differs on $k"; diff "$D/ref.$k" "$D/ours.$k" | head -10; return 1; }
	done
}
# the programs' own sizes: a 'missing' result would also compare equal, so each run must have produced output
nonempty() { [ -s "$D/ours.out" ] || [ -s "$D/ours.err" ] || die "$1 produced no output at all"; }

mutate() { # name where file sed-expression expected-text: where is ours (this repo's libsystem dir) or musl (the fetched tree);
	# the suite must fail with the expected text, so another row failing (a loaded machine) catches nothing
	local name="$1" where="$2" file="$3" expr="$4" want="${5:?mutate needs the expected text}" M="$D/mut/$RUN/$1"
	mkdir -p "$M/root/usr/lib" "$M/root/app"
	local src="$M/src" mus="$MUSL"
	mkdir -p "$src"; cp -R "$LS/." "$src/"
	if [ "$where" = musl ]; then
		mus="$M/musl"; mkdir -p "$mus"; cp -R "$MUSL/src" "$MUSL/include" "$MUSL/arch" "$MUSL/tools" "$mus/"
		cp "$mus/$file" "$mus/$file.orig"; sed -i '' -e "$expr" "$mus/$file"
		cmp -s "$mus/$file" "$mus/$file.orig" && { echo "FAIL: mutation $name changed nothing"; exit 1; }
	else
		cp "$src/$file" "$src/$file.orig"; sed -i '' -e "$expr" "$src/$file"
		cmp -s "$src/$file" "$src/$file.orig" && { echo "FAIL: mutation $name changed nothing"; exit 1; }
	fi
	rm -f "$src/$file.orig" 2> /dev/null || true # a copy this function made
	DARLING_LIBC="$(darling_dir "$MUSL" "$REPO")" MUSL="$mus" MUSL_UNPINNED=1 "$src/build.sh" "$src" "$M/out" > "$M/build.log" 2>&1 || { echo "FAIL: mutation $name does not build (a probe error, not a catch)"; tail -5 "$M/build.log"; exit 1; }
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
	echo "ok: mutation '$name' is caught ($(head -1 "$M.log" | cut -c1-90))"
}
