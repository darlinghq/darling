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

/* Whether NAME is usable as a login name in the files: not empty, no colon, newline, carriage return or slash. */
int pfx_name_ok(const char *name);

/* The first of passwd, master.passwd and group that the prefix does not have (a link counts as having), or NULL when all
 * three exist. Nothing is created or written. */
const char *pfx_missing_account_file(const char *prefix);

/* Writes private/etc/passwd, master.passwd and group under PREFIX. A file that exists (also a link, also a dangling one) is
 * never changed, and nothing is written through a link in the path. No password hash is copied. Returns 0, or -1 when
 * the account is refused or a file could not be written (the others are still tried). */
int pfx_write_account_files(const char *prefix, const struct pfx_account *acct);

/* Makes private/etc/resolv.conf a link to ../var/run/resolv.conf and private/var/run/resolv.conf a mount link to the host's
 * file (/Volumes/SystemRoot/private/var/run/resolv.conf), so the guest follows network changes. Nothing is copied. An
 * entry that exists is left as it is, and no link in the path is followed. Returns 0 or -1. */
int pfx_write_resolv_links(const char *prefix);

/* Removes the variables that would lead liblaunch to the host's launchd: LAUNCHD_SOCKET, __LAUNCHD_FD,
 * __USE_SYSTEM_LAUNCHD and SUDO_COMMAND. */
void pfx_scrub_env(void);

/* The launcher's whole preparation, in the one order that works: read the host account, write the files and links, scrub
 * the environment, and only then hand over. Call it before any other thread exists, from the thread that hands over. Host
 * account calls (getpwuid_r) set host TSD slot 8 on the calling thread, and the guest must find slot 8 at 0; the real reader
 * therefore asks a forked child, and fork is only safe to rely on while this process is single-threaded. The handoff is the guest's first instruction; after it, host account calls
 * fail (machsrv's bootstrap port rejects them), so the account is never read later. */
struct pfx_ops {
	int (*read_account)(struct pfx_account *out, void *ctx); /* 0 or -1 */
	int (*handoff)(void *ctx);                               /* returns what pfx_prepare returns */
	void *ctx;
};

/* The account is read only when one of the three files is missing, so a complete prefix launches without it and with a
 * read-only etc (the host database cannot be asked under machsrv). A missing file and an account that cannot be read, or
 * whose name the files cannot hold, stop the launch: -1 and a message naming the file and the uid, no handoff. A file
 * that cannot be written is only reported on stderr and the handoff still happens, as in the Linux launcher. Otherwise
 * returns what handoff returns. */
int pfx_prepare(const char *prefix, const struct pfx_ops *ops);

/* read_account for the real launcher: the account of the current user from the host's database, asked in a forked child that
 * returns it through a pipe, so the calling thread never touches the database and its TSD stays as it was. Returns -1 when
 * the child fails, dies or sends a short answer. The strings are static. */
int pfx_read_host_account(struct pfx_account *out, void *ctx);

#endif
