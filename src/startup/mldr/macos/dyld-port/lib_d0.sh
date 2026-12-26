#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Sourced by libc.sh and corpus.sh: build and run helpers for programs run against our libSystem and the host's. The sourcing script
# sets HERE, T (launcher and dyld), D (its work dir with ls/, root/, ref/, work/), LS (libsystem dir), MUSL, R (the root) and, for mutate, MUT_CHECK.
limit() { perl -e 'alarm 30; exec @ARGV' -- "$@"; }
sign() { codesign -s - -f "$@" 2> /dev/null; }
RES="$(clang -print-resource-dir)/include"
guest() { # out source [extra clang flags]: no platform header or library is read
	local out="$1" src="$2"; shift 2
	clang -arch arm64 -O1 -Wall -Wno-unused-value -Wno-format-truncation -nostdinc -isystem "${INC:-$LS/libc/include}" -isystem "$RES" -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains \
		-L"$LS" -lSystem "$@" "$src" -o "$out"
	sign "$out"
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
	(cd "$D/work" && limit env -i LIBC_T=abc LIBC_E= ${XENV[@]+"${XENV[@]}"} "$D/ref/$prog" "$@" < /dev/null > "$D/ref.out" 2> "$D/ref.err") || rc=$?
	echo "$rc" > "$D/ref.rc"
}
XENV=()
die() { echo "FAIL: $*"; exit 1; }
same() { # root label prog args...: ours and the host reference agree on stdout, stderr and exit status
	local root="$1" label="$2" prog="$3"; shift 3
	run_ours "$root" "$prog" "$@"; run_ref "$prog" "$@"
	for k in out err rc; do
		cmp -s "$D/ours.$k" "$D/ref.$k" || { echo "FAIL: $label differs on $k"; diff "$D/ref.$k" "$D/ours.$k" | head -10; return 1; }
	done
}
# the programs' own sizes: a 'missing' result would also compare equal, so each run must have produced output
nonempty() { [ -s "$D/ours.out" ] || [ -s "$D/ours.err" ] || die "$1 produced no output at all"; }


mutate() { # name where file sed-expression: where is ours (this repo's libsystem dir) or musl (the fetched tree)
	local name="$1" where="$2" file="$3" expr="$4" M="$D/mut/$RUN/$1"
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
	MUSL="$mus" MUSL_UNPINNED=1 "$src/build.sh" "$src" "$M/out" > "$M/build.log" 2>&1 || { echo "FAIL: mutation $name does not build (a probe error, not a catch)"; tail -5 "$M/build.log"; exit 1; }
	cp "$M/out/libSystem.B.dylib" "$M/root/usr/lib/"
	cp -R "$R/app/." "$M/root/app/"
	case "$file" in libc/include/*) declare -F rebuild_guests > /dev/null && rebuild_guests "$M/root/app" "$src/libc/include" ;; esac # a header mutation needs guests built with it
	local mr; mr="$(cd "$M/root" && pwd -P)"
	if $MUT_CHECK "$mr" > "$M.log" 2>&1; then echo "FAIL: mutation '$name' survived the suite"; exit 1; fi
	echo "ok: mutation '$name' is caught ($(head -1 "$M.log" | cut -c1-90))"
}
