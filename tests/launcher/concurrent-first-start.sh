#!/bin/sh
# Launchers started together on a prefix that does not exist yet must all work (ctest -j does this).
# Usage: concurrent-first-start.sh path-of-darling
# Uses a prefix and a HOME of its own.
darling=$1
if [ -z "$darling" ] || [ ! -x "$darling" ]; then
	echo "FAIL: darling executable not found: $darling"
	exit 1
fi

status=$(unset DARLING_PROFILE; "$darling" status 2>&1) || {
	echo "FAIL: $darling status failed:"
	printf '%s\n' "$status"
	exit 1
}

install_prefix=
mode_line=
host_line=
while IFS= read -r line; do
	case "$line" in
		'darling '*' installed in '*)
			install_prefix=${line#* installed in }
			;;
		'mode: '*)
			mode_line=$line
			;;
		'host: '*)
			host_line=$line
			;;
	esac
done <<EOF
$status
EOF

case "$mode_line" in
	*', started privileged-not-root'*)
		echo "SKIP: $darling has privileges other than root ($mode_line)"
		exit 77
		;;
	'mode: none ('*)
		echo "SKIP: $darling is not setuid root and no unprivileged mode is set ($mode_line)"
		exit 77
		;;
	'mode: rootless ('*)
		case "$host_line" in
			*'user namespaces not allowed'*)
				echo "SKIP: DARLING_ROOTLESS is set, but this host disallows unprivileged user namespaces ($host_line)"
				exit 77
				;;
		esac
		;;
	'mode: root ('*|'mode: nonroot ('*)
		;;
	*)
		echo "FAIL: unexpected mode line from $darling status: $mode_line"
		exit 1
		;;
esac

case "$install_prefix" in
	'an unknown directory')
		echo "SKIP: could not determine Darling install prefix from $darling status"
		exit 77
		;;
	/*)
		;;
	*)
		echo "FAIL: unexpected install prefix from $darling status: $install_prefix"
		exit 1
		;;
esac

if [ ! -x "$install_prefix/bin/darlingserver" ] ||
   [ ! -x "$install_prefix/libexec/darling/usr/libexec/darling/mldr" ] ||
   [ ! -x "$install_prefix/libexec/darling/usr/bin/true" ]; then
	echo "SKIP: installed Darling system not found under $install_prefix"
	exit 77
fi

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
