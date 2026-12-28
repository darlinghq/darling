#!/bin/sh
# Runs MIG in a directory of its own and copies the files that changed to the output directory (see mig.cmake).
# usage: mig-generate.sh TMP_DIR OUT_DIR USER HEADER SERVER SERVER_HEADER XTRACE MIG [MIG_ARGS...]
#
# Make runs a custom command once for each target that needs its outputs, and with -j at the same time: the lock keeps
# one run from removing the files of another.
set -e
# macOS has no flock: run again with the lock held by lockf
if ! command -v flock > /dev/null 2>&1 && command -v lockf > /dev/null 2>&1 && [ -z "${MIG_GENERATE_LOCKED-}" ]; then
	mkdir -p "$1"
	MIG_GENERATE_LOCKED=1 exec lockf -k "$1/lock" sh "$0" "$@"
fi
tmp=$1 out=$2 user=$3 header=$4 server=$5 sheader=$6 xtrace=$7
shift 7
mkdir -p "$tmp" "$out"
if [ -z "${MIG_GENERATE_LOCKED-}" ]; then
	exec 9> "$tmp/lock"
	flock 9
fi
# a file MIG did not write this time would otherwise be copied again from an earlier run
rm -f "$tmp/$user" "$tmp/$header" "$tmp/$server" "$tmp/$sheader" "$tmp/$xtrace"
mig=$1
shift
"$mig" -user "$tmp/$user" -header "$tmp/$header" -server "$tmp/$server" -sheader "$tmp/$sheader" -xtracemig "$tmp/$xtrace" "$@"
# MIG writes no xtrace file for some definitions: an empty one stands in, so that the output exists and the command does
# not run on every build
touch "$tmp/$xtrace"
for name in "$user" "$header" "$server" "$sheader" "$xtrace"; do
	cmp -s "$tmp/$name" "$out/$name" || cp "$tmp/$name" "$out/$name"
done
