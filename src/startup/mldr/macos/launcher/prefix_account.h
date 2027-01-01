/* SPDX-License-Identifier: GPL-3.0-only */
/* What the macOS launcher puts into a new prefix before it hands over to the guest: the account files, the resolv.conf links
 * and a clean environment. Host code: it may call the host's account database, so it runs BEFORE the handoff, never after. */
#ifndef PREFIX_ACCOUNT_H
#define PREFIX_ACCOUNT_H

#include <stddef.h>
#include <sys/types.h>

/* The host account the guest's files are built from. Strings are owned by the caller. */
struct pfx_account {
	const char *name;  /* login name: no colon, newline or slash, not empty */
	const char *gecos; /* full name, may be NULL; a colon or newline in it becomes a space */
	uid_t uid;
	gid_t gid;
};

/* Writes private/etc/passwd, master.passwd and group under PREFIX. A file that exists (also a link, also a dangling one) is
 * never changed, and nothing is written through a link in the path. No password hash is copied. Returns 0, or -1 when
 * the account is refused or a file could not be written (the others are still tried). */
int pfx_write_account_files(const char *prefix, const struct pfx_account *acct);

#endif
