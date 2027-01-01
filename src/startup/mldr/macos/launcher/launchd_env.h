/* SPDX-License-Identifier: GPL-3.0-only */
/* The environment variables that would lead liblaunch to the host's launchd, and the one test that decides whether an entry of
 * an environment is one of them. No system header: launch.c (freestanding), fex_host (C++), ppcg_host and the launcher's front
 * end all include this file, so they drop the same entries. Compiles as C and as C++. */
#ifndef LAUNCHD_ENV_H
#define LAUNCHD_ENV_H

#define LAUNCHD_ENV_SOCKET "LAUNCHD_SOCKET"
#define LAUNCHD_ENV_FD "__LAUNCHD_FD"
#define LAUNCHD_ENV_USE_SYSTEM "__USE_SYSTEM_LAUNCHD"
#define LAUNCHD_ENV_SUDO "SUDO_COMMAND"

/* 1 when the entry E ("NAME=value") has exactly the name NAME before its first '='. An entry without '=' has no name. */
static inline int launchd_env_name_is(const char *e, const char *name)
{
	while (*name)
		if (*e++ != *name++) return 0;
	return *e == '=';
}

/* Takes one entry of an environment as it reaches a guest launcher. Skips EVERY leading "GUEST_" and returns 1 when the name
 * before the '=' is one of the four names above, else 0; the caller drops the entry on 1. Look-alikes return 0:
 * LAUNCHD_SOCKET_X, GUEST_LAUNCHD, XGUEST_LAUNCHD_SOCKET, "GUEST_" alone, an entry without '=' and an empty one.
 * It moves *ENTRY past the prefixes, so pass a COPY of the pointer and use only the answer: *ENTRY is NOT what the guest gets,
 * because a launcher takes off one "GUEST_" only (GUEST_GUEST_X=v reaches the guest as GUEST_X=v). */
static inline int launchd_env_entry_is_scrubbed(const char **entry)
{
	const char *e = *entry;

	while (e[0] == 'G' && e[1] == 'U' && e[2] == 'E' && e[3] == 'S' && e[4] == 'T' && e[5] == '_')
		e += 6;
	*entry = e;
	return launchd_env_name_is(e, LAUNCHD_ENV_SOCKET) || launchd_env_name_is(e, LAUNCHD_ENV_FD) ||
		launchd_env_name_is(e, LAUNCHD_ENV_USE_SYSTEM) || launchd_env_name_is(e, LAUNCHD_ENV_SUDO);
}

#endif
