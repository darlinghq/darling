#!/bin/sh
# Launchers started together on a prefix that does not exist yet must all work (ctest -j does this).
# Usage: concurrent-first-start.sh path-of-darling
# Uses a prefix and a HOME of its own.
darling=$1
tmp=$(mktemp -d "${TMPDIR:-/tmp}/darling-first.XXXXXX") || exit 1
mkdir "$tmp/home"
export HOME="$tmp/home" DPREFIX="$tmp/prefix"
unset DARLING_PROFILE

result=0
for round in 1 2 3; do
	pids=
	for i in 1 2 3 4 5 6; do
		timeout -s KILL 120 "$darling" exec /usr/bin/true >"$tmp/$i.log" 2>&1 </dev/null &
		pids="$pids $!:$i"
	done
	for p in $pids; do
		if ! wait "${p%:*}"; then
			echo "FAIL: round $round, launcher ${p#*:}:"
			cat "$tmp/${p#*:}.log"
			result=1
		fi
	done
	"$darling" shutdown >/dev/null 2>&1
	"$darling" remove-workdir >/dev/null 2>&1
	rm -rf "$DPREFIX"
	[ $result = 0 ] || break
done
rm -rf "$tmp"
exit $result
