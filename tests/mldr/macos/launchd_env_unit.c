/* SPDX-License-Identifier: GPL-3.0-only */
/* Unit test of launcher/launchd_env.h; built as C and as C++. */
#include <stdio.h>
#include <string.h>
#include "launchd_env.h"

static int failures;
/* the entry's verdict and what is left of it */
static void row(const char *entry, int want, const char *rest, int line)
{
	const char *e = entry;
	int got = launchd_env_entry_is_scrubbed(&e);
	if (got != want || strcmp(e, rest)) { printf("FAIL: line %d: \"%s\" gave %d and \"%s\"\n", line, entry, got, e); failures++; }
	else printf("ok: \"%s\"\n", entry);
}
#define ROW(e, want, rest) row(e, want, rest, __LINE__)

int main(void)
{
	/* each name with no, one and two prefixes */
	ROW("LAUNCHD_SOCKET=/x", 1, "LAUNCHD_SOCKET=/x");
	ROW("GUEST_LAUNCHD_SOCKET=/x", 1, "LAUNCHD_SOCKET=/x");
	ROW("GUEST_GUEST_LAUNCHD_SOCKET=/x", 1, "LAUNCHD_SOCKET=/x");
	ROW("__LAUNCHD_FD=3", 1, "__LAUNCHD_FD=3");
	ROW("GUEST___LAUNCHD_FD=3", 1, "__LAUNCHD_FD=3");
	ROW("GUEST_GUEST___LAUNCHD_FD=3", 1, "__LAUNCHD_FD=3");
	ROW("__USE_SYSTEM_LAUNCHD=1", 1, "__USE_SYSTEM_LAUNCHD=1");
	ROW("GUEST___USE_SYSTEM_LAUNCHD=1", 1, "__USE_SYSTEM_LAUNCHD=1");
	ROW("GUEST_GUEST___USE_SYSTEM_LAUNCHD=1", 1, "__USE_SYSTEM_LAUNCHD=1");
	ROW("SUDO_COMMAND=ls", 1, "SUDO_COMMAND=ls");
	ROW("GUEST_SUDO_COMMAND=ls", 1, "SUDO_COMMAND=ls");
	ROW("GUEST_GUEST_SUDO_COMMAND=ls", 1, "SUDO_COMMAND=ls");
	ROW("GUEST_GUEST_GUEST_SUDO_COMMAND=", 1, "SUDO_COMMAND=");
	ROW("LAUNCHD_SOCKET==", 1, "LAUNCHD_SOCKET==");
	/* look-alikes stay; the prefixes are still removed from what is left */
	ROW("LAUNCHD_SOCKET_X=1", 0, "LAUNCHD_SOCKET_X=1");
	ROW("GUEST_LAUNCHD=1", 0, "LAUNCHD=1");
	ROW("XGUEST_LAUNCHD_SOCKET=1", 0, "XGUEST_LAUNCHD_SOCKET=1");
	ROW("GUEST_", 0, "");
	ROW("GUEST_GUEST_", 0, "");
	ROW("GUEST_X=1", 0, "X=1");
	ROW("GUEST_LAUNCHD_SOCKET", 0, "LAUNCHD_SOCKET"); /* no '=': no name */
	ROW("SUDO_COMMAND", 0, "SUDO_COMMAND");
	ROW("SUDO_COMMANDS=1", 0, "SUDO_COMMANDS=1");
	ROW("SUDO_COMMAN=1", 0, "SUDO_COMMAN=1");
	ROW("PATH=/bin", 0, "PATH=/bin");
	ROW("GUEST", 0, "GUEST");
	ROW("", 0, "");
	printf(failures ? "launchd_env_unit FAILED: %d\n" : "launchd_env_unit OK\n", failures);
	return failures != 0;
}
