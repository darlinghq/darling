#!/bin/sh
# Sum up a ctest run and compare its failures with a list of known ones.
#
# Usage: ctest-summary.sh known-list ctest-output-file
#        ctest-summary.sh known-list -- [ctest arguments]   (runs ctest here)
#
# The known list has one test name per line, or is a Markdown table with the
# names in its first column; empty lines and lines starting with # are ignored.
# Use /dev/null for an empty list.
#
# Exit status: 0 no failures but known ones, 1 new failures, 2 usage error or
# a ctest run that did not finish.
usage() {
	echo "usage: $0 known-list (ctest-output-file | -- [ctest arguments])" >&2
	exit 2
}

[ $# -ge 2 ] || usage
known=$1
shift
[ -r "$known" ] || { echo "$0: cannot read $known" >&2; exit 2; }

if [ "$1" = -- ]; then
	shift
	log=$(mktemp) || exit 2
	trap 'rm -f "$log"' EXIT
	trap 'exit 2' HUP INT TERM
	ctest "$@" </dev/null >"$log" 2>&1
else
	log=$1
	[ $# -eq 1 ] && [ -r "$log" ] || usage
fi

awk '
# the known list
FILENAME == ARGV[1] {
	line = $0
	if (line ~ /^[ \t]*\|[ \t:|-]*$/) { if (header != "") delete known[header]; next }
	if (line ~ /^[ \t]*\|/) {
		split(line, cell, "|")
		name = cell[2]
		gsub(/^[ \t`]+|[ \t`]+$/, "", name)
		header = name
	} else {
		if (table_seen || line ~ /^[ \t]*(#|$)/) next
		name = line
		gsub(/^[ \t]+|[ \t]+$/, "", name)
		header = ""
	}
	# prose and names of groups of tests are not test names
	if (name != "" && name !~ /[ \t]/) known[name] = 1
	next
}
# "  3/10 Test  #3: name .....   Passed    0.01 sec"
/Test +#[0-9]+: / && / Passed +[0-9.]+ sec/ {
	name = $0
	sub(/.*Test +#[0-9]+: /, "", name)
	sub(/ .*/, "", name)
	passed[name] = 1
}
# ctest 4 leaves the failure count out when nothing failed
/tests passed(, [0-9]+ tests? failed)? out of [0-9]+/ { summary = $0; finished = 1 }
/^The following tests FAILED:/ { in_list = 1; next }
# "	  4 - name (Failed)", with the labels of newer ctest after it
in_list && /^[ \t]+[0-9]+ - / {
	name = $0
	sub(/^[ \t]+[0-9]+ - /, "", name)
	reason = name
	sub(/ .*/, "", name)
	sub(/^[^ ]+ +/, "", reason)
	failed[++count] = name
	why[name] = reason
}
END {
	if (!finished) { print "ctest did not finish (no summary line)"; exit 2 }
	print summary
	new = 0
	for (i = 1; i <= count; i++)
		if (!(failed[i] in known)) { print "NEW FAILURE: " failed[i] " " why[failed[i]]; new++ }
	for (i = 1; i <= count; i++)
		if (failed[i] in known) print "known failure: " failed[i] " " why[failed[i]]
	for (name in known)
		if (name in passed) print "passes now, remove from the list: " name
	exit new ? 1 : 0
}
' "$known" "$log"
