#!/bin/sh
# launchctl must not reconfigure the loopback interface in Darling: it belongs to
# the Linux host or its network namespace (darlinghq/darling#293). Compiles the
# loopback_setup functions of launchctl.c on the host and counts their calls.
# usage: loopback-setup-host.sh <darling source dir> [cc]
set -eu
src=$1/src/launchd/support/launchctl.c
cc=${2:-cc}
tmp=$(mktemp -d "${TMPDIR:-/tmp}/loopback.XXXXXX")
trap 'rm -rf "$tmp"' EXIT

for family in ipv4 ipv6; do
	sed -n "/^loopback_setup_$family(void)\$/,/^}/p" "$src" > "$tmp/$family.h"
	test -s "$tmp/$family.h"
done

cat > "$tmp/test.c" <<'END'
#include <errno.h>
#include <stdio.h>
#include <string.h>

/* The Darwin types and constants the functions use; only the calls matter. */
struct ifreq { char ifr_name[16]; short ifr_flags; };
struct sockaddr_in { unsigned char sin_len, sin_family; struct { unsigned s_addr; } sin_addr; };
struct in6_addr { unsigned char bytes[16]; };
struct sockaddr_in6 { unsigned char sin6_len, sin6_family; struct in6_addr sin6_addr; };
struct ifaliasreq { char ifra_name[16]; struct sockaddr_in ifra_addr, ifra_mask; };
struct in6_aliasreq {
	char ifra_name[16];
	struct sockaddr_in6 ifra_addr, ifra_prefixmask;
	struct { unsigned ia6t_vltime, ia6t_pltime; } ifra_lifetime;
};
static const struct in6_addr in6addr_loopback;
enum { AF_INET, AF_INET6, SOCK_DGRAM, IFF_UP, IN_CLASSA_NET, INADDR_LOOPBACK,
	ND6_INFINITE_LIFETIME, SIOCGIFFLAGS, SIOCSIFFLAGS, SIOCAIFADDR, SIOCAIFADDR_IN6 };
#define htonl(value) (value)
#define posix_assumes_zero(value) (value)
#define os_assumes_zero(value) (value)

static int calls;
#define socket(domain, type, protocol) (calls++, 3)
#define ioctl(fd, request, argument) (calls++, 0)
#define close(fd) (0)

static void
#include "ipv4.h"
static void
#include "ipv6.h"

int main(void)
{
	int failed = 0;

	loopback_setup_ipv4();
#ifdef EXPECT_HOST_CALLS
	failed |= calls == 0;
#else
	failed |= calls != 0;
#endif
	printf("ipv4: %d calls\n", calls);
	calls = 0;
	loopback_setup_ipv6();
#ifdef EXPECT_HOST_CALLS
	failed |= calls == 0;
#else
	failed |= calls != 0;
#endif
	printf("ipv6: %d calls\n", calls);
	return failed;
}
END

"$cc" -O2 -w -DDARLING -o "$tmp/darling" "$tmp/test.c"
"$tmp/darling"
# The same code built without DARLING does call, so the count above can fail.
"$cc" -O2 -w -DEXPECT_HOST_CALLS -o "$tmp/native" "$tmp/test.c"
"$tmp/native"
