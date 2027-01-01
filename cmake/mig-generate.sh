#!/bin/sh
# Runs MIG in a directory of its own and moves the files that changed to the output directory (see mig.cmake).
# usage: mig-generate.sh TMP_DIR OUT_DIR USER HEADER SERVER SERVER_HEADER XTRACE MIG [MIG_ARGS...]
#
# Make runs a custom command once for each target that needs its outputs, and with -j at the same time: the lock keeps
# one run from removing the files of another.
set -e
tmp=$1 out=$2 user=$3 header=$4 server=$5 sheader=$6 xtrace=$7
shift 7
mkdir -p "$tmp" "$out"
exec 9> "$tmp/lock"
flock 9
# a file MIG did not write this time would otherwise be taken from an earlier run
rm -f "$tmp/$user" "$tmp/$header" "$tmp/$server" "$tmp/$sheader" "$tmp/$xtrace"
mig=$1
shift
"$mig" -user "$tmp/$user" -header "$tmp/$header" -server "$tmp/$server" -sheader "$tmp/$sheader" -xtracemig "$tmp/$xtrace" "$@"
# MIG writes no xtrace file for some definitions: an empty one stands in, so that the output exists and the command does
# not run on every build
touch "$tmp/$xtrace"
# A target that finds the user source up to date does not run this script, so it does not wait for the lock: that file comes
# last, and a rename never shows a file that is half written
for name in "$header" "$server" "$sheader" "$xtrace" "$user"; do
	cmp -s "$tmp/$name" "$out/$name" || mv -f "$tmp/$name" "$out/$name"
done
