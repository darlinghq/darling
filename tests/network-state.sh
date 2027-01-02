#!/bin/sh
# Network state a guest program can read: route socket lookups (RTM_GET, RTM_GET_SILENT), NET_RT_IFLIST with IPv6,
# the SIOCGIF* path properties, NECP client descriptors, EVFILT_SOCK, SO_NREAD/SO_NWRITE and the com.apple.netsrc
# control. Builds darling-xnu's darling/tests programs for x86_64 and i386 and runs each in the guest.
# Needs DARLING_SKILLS (a darling-skills checkout) and a running Darling.
set -u

here=$(cd "$(dirname "$0")" && pwd)
src="$here/../src/external/xnu/darling/tests"
work=$(mktemp -d)
gw="/Volumes/SystemRoot$work"
failures=0

pass() { echo "PASS: $1"; }
fail() { echo "FAIL: $1"; failures=$((failures + 1)); }

for test in route-socket-get getifaddrs-ipv6 ifreq-path-properties necp-client kevent-sock so-nread netsrc-control; do
	for arch in x86_64 i386; do
		name="$test-$arch"
		if ! "$DARLING_SKILLS/darling-guest-testing/scripts/guest-cc.sh" -a "$arch" -o "$work/$name" "$src/$test.c" \
			>"$work/$name.build" 2>&1; then
			fail "$name does not build: $(tr '\n' '|' <"$work/$name.build")"
			continue
		fi
		timeout -s KILL 120 darling shell /bin/sh -c \
			"'$gw/$name' >'$gw/$name.out' 2>&1; echo \$? >'$gw/$name.rc'" </dev/null >/dev/null 2>&1
		if [ "$(cat "$work/$name.rc" 2>/dev/null)" = 0 ]; then
			pass "$name"
		else
			fail "$name: $(grep -v '^PASS' "$work/$name.out" 2>/dev/null | tr '\n' '|')"
		fi
	done
done

rm -rf "$work"
[ "$failures" = 0 ]
