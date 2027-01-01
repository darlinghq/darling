/* SPDX-License-Identifier: GPL-3.0-only */
/* Account files for a new prefix. The text is the one the Linux launcher writes (src/startup/darling.c, formatPasswd). */
#include "prefix_account.h"
#include "launchd_env.h"
#include <crt_externs.h>
#include <errno.h>
#include <fcntl.h>
#include <pwd.h>
#include <sys/wait.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* Seams for the unit test (tests/mldr/macos/pfx_test_seams.h); the launcher uses the defaults. */
#ifdef PFX_TEST_SEAMS
#include "pfx_test_seams.h"
#endif
#ifndef PFX_GETPWUID_R
#define PFX_GETPWUID_R getpwuid_r
#define PFX_WAITPID waitpid
#define PFX_READ read
#define PFX_WRITE write
#define PFX_MKDIRAT mkdirat
#endif
#ifndef PFX_RAND32
#define PFX_RAND32() arc4random()
#endif

#define GUEST_LOGIN_SHELL "/bin/zsh"

int pfx_name_ok(const char *s)
{
	return s && *s && !strpbrk(s, ":\n\r/");
}

static void real_name(const struct pfx_account *a, char *out, size_t len)
{
	const char *name = a->gecos ? a->gecos : "";
	size_t n = strcspn(name, ",");

	if (n == 0) {
		name = a->name;
		n = strlen(name);
	}
	if (n >= len) n = len - 1;
	for (size_t i = 0; i < n; i++)
		out[i] = (name[i] == ':' || name[i] == '\n' || name[i] == '\r') ? ' ' : name[i];
	out[n] = '\0';
}

static int format_passwd(char *buf, size_t len, const struct pfx_account *a, int master)
{
	char rn[256];
	real_name(a, rn, sizeof rn);
	if (master)
		return snprintf(buf, len,
			"root:*:0:0::0:0:System Administrator:/var/root:/bin/sh\n"
			"%s:*:%u:%u::0:0:%s:/Users/%s:" GUEST_LOGIN_SHELL "\n", a->name, (unsigned) a->uid, (unsigned) a->gid, rn, a->name);
	return snprintf(buf, len,
		"root:*:0:0:System Administrator:/var/root:/bin/sh\n"
		"%s:*:%u:%u:%s:/Users/%s:" GUEST_LOGIN_SHELL "\n", a->name, (unsigned) a->uid, (unsigned) a->gid, rn, a->name);
}

/* The groups macOS 15 lists; `user` marks those the first administrator account is a member of. */
static const struct { const char *name; int gid; const char *members; int user; } groups[] = {
	{ "nobody", -2, "", 0 }, { "nogroup", -1, "", 0 }, { "wheel", 0, "root", 0 }, { "daemon", 1, "root", 0 },
	{ "kmem", 2, "root", 0 }, { "sys", 3, "root", 0 }, { "tty", 4, "root", 0 }, { "operator", 5, "root", 0 },
	{ "mail", 6, "", 0 }, { "bin", 7, "", 0 }, { "procview", 8, "root", 0 }, { "procmod", 9, "root", 0 },
	{ "owner", 10, "", 0 }, { "everyone", 12, "", 1 }, { "group", 16, "", 0 }, { "staff", 20, "root", 1 },
	{ "_appstore", 33, "", 1 }, { "localaccounts", 61, "", 1 }, { "_appserverusr", 79, "", 1 }, { "admin", 80, "root", 1 },
	{ "_appserveradm", 81, "", 1 }, { "_lpadmin", 98, "", 1 }, { "_lpoperator", 100, "", 1 }, { "_developer", 204, "", 1 },
	{ "_analyticsusers", 250, "", 1 },
};

/* A primary gid that macOS has no group for gets one named after the user, so that it still resolves. */
static int format_group(char *buf, size_t len, const struct pfx_account *a)
{
	size_t used = 0;
	int listed = 0;
	for (size_t i = 0; i < sizeof groups / sizeof groups[0]; i++) {
		const char *user = groups[i].user ? a->name : "";
		int n = snprintf(buf + used, used < len ? len - used : 0, "%s:*:%d:%s%s%s\n", groups[i].name, groups[i].gid,
			groups[i].members, (*groups[i].members && *user) ? "," : "", user);
		if (n < 0) return n;
		used += n;
		listed |= groups[i].gid == (int) a->gid;
	}
	if (!listed) {
		int n = snprintf(buf + used, used < len ? len - used : 0, "%s:*:%u:%s\n", a->name, (unsigned) a->gid, a->name);
		if (n < 0) return n;
		used += n;
	}
	return (int) used;
}

/* Opens the directory REL below ROOT one component at a time. A link in the way is an error, so nothing is reached outside
 * the prefix; a missing directory is made. Another launcher may make it first (EEXIST): that is not an error, and the
 * openat that follows still refuses a link or a file in its place. */
static int open_dir(int root, const char *rel)
{
	char copy[256];
	int fd = dup(root);

	if (strlen(rel) >= sizeof copy) { close(fd); errno = ENAMETOOLONG; return -1; }
	strcpy(copy, rel);
	for (char *save, *c = strtok_r(copy, "/", &save); c && fd >= 0; c = strtok_r(NULL, "/", &save)) {
		int next = openat(fd, c, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
		if (next < 0 && errno == ENOENT && (PFX_MKDIRAT(fd, c, 0755) == 0 || errno == EEXIST))
			next = openat(fd, c, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
		close(fd);
		fd = next;
	}
	return fd;
}

/* Creates NAME in DIR with CONTENT and mode 0644, complete or not at all; an existing NAME of any kind is success and stays.
 * The content goes to a temporary name first and is linked in, so two first launches at once never see half a file. The
 * temporary name has a random part and is created with O_EXCL and O_NOFOLLOW: an entry already there (a leftover, another
 * launcher's, a planted link) is never used, another name is tried. */
static int create_file(int dir, const char *name, const char *content)
{
	char tmp[128];
	size_t len = strlen(content);
	int rc = -1, fd = -1;

	for (int attempt = 0; attempt < 16 && fd < 0; attempt++) {
		snprintf(tmp, sizeof tmp, ".%s.%08x", name, (unsigned) PFX_RAND32());
		fd = openat(dir, tmp, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
		if (fd < 0 && errno != EEXIST) return -1;
	}
	if (fd < 0) return -1;
	if (PFX_WRITE(fd, content, len) == (ssize_t) len && fchmod(fd, 0644) == 0 &&
	    (linkat(dir, tmp, dir, name, 0) == 0 || errno == EEXIST))
		rc = 0;
	close(fd);
	unlinkat(dir, tmp, 0);
	return rc;
}

static int open_prefix(const char *prefix)
{
	return open(prefix, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
}

const char *pfx_missing_account_file(const char *prefix)
{
	static const char *const names[] = { "passwd", "master.passwd", "group" };
	const char *missing = NULL;
	int root = open_prefix(prefix), priv = -1, etc = -1;
	struct stat st;

	if (root >= 0) priv = openat(root, "private", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
	if (priv >= 0) etc = openat(priv, "etc", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
	for (int i = 2; i >= 0; i--)
		if (etc < 0 || fstatat(etc, names[i], &st, AT_SYMLINK_NOFOLLOW) != 0) missing = names[i];
	for (int fd = 0; fd < 3; fd++) {
		int all[3] = { root, priv, etc };
		if (all[fd] >= 0) close(all[fd]);
	}
	return missing;
}

int pfx_write_account_files(const char *prefix, const struct pfx_account *acct)
{
	char content[8192];
	int rc = 0, root, etc;

	if (!acct || !pfx_name_ok(acct->name)) return -1;
	if ((root = open_prefix(prefix)) < 0) return -1;
	if ((etc = open_dir(root, "private/etc")) < 0) { close(root); return -1; }
	for (int i = 0; i < 3; i++) {
		static const char *const names[] = { "passwd", "master.passwd", "group" };
		int n = i == 2 ? format_group(content, sizeof content, acct) : format_passwd(content, sizeof content, acct, i);
		if (n < 0 || (size_t) n >= sizeof content || create_file(etc, names[i], content) != 0)
			rc = -1;
	}
	close(etc);
	close(root);
	return rc;
}

/* Creates the link NAME in DIR; an entry of any kind that exists is success and stays. */
static int create_link(int dir, const char *name, const char *target)
{
	return symlinkat(target, dir, name) == 0 || errno == EEXIST ? 0 : -1;
}

int pfx_write_resolv_links(const char *prefix)
{
	static const struct { const char *dir, *target; } links[] = {
		{ "private/etc", "../var/run/resolv.conf" },
		{ "private/var/run", "/Volumes/SystemRoot/private/var/run/resolv.conf" },
	};
	int rc = 0, root = open_prefix(prefix);

	if (root < 0) return -1;
	for (int i = 0; i < 2; i++) {
		int dir = open_dir(root, links[i].dir);
		if (dir < 0 || create_link(dir, "resolv.conf", links[i].target) != 0) rc = -1;
		if (dir >= 0) close(dir);
	}
	close(root);
	return rc;
}

void pfx_scrub_env(void)
{
	/* It cannot fail: no allocation. The hits are removed by closing the gap in the vector of the process's environment in
	 * place, in one pass, keeping the order, with the NULL moved down. The process has one thread at this point (see the header),
	 * and getenv, setenv, unsetenv and execv afterwards see the shortened vector. GUEST_X=v counts as X=v (the launcher passes it
	 * on to the guest as X), so GUEST_LAUNCHD_SOCKET and GUEST_GUEST_LAUNCHD_SOCKET go too. The removed strings are not freed. */
	char **env = *_NSGetEnviron(), **out = env;

	if (!env) return;
	for (; *env; env++) {
		const char *e = *env;

		if (!launchd_env_entry_is_scrubbed(&e)) *out++ = *env;
	}
	*out = NULL;
}

/* What the child sends: fixed size, so a short read is detectable. */
struct wire { unsigned uid, gid; char name[256], gecos[256]; };

/* The lookup itself. It sets the calling thread's TSD slot 8, so only the child runs it. */
static int lookup(struct wire *w)
{
	struct passwd pw, *res = NULL;
	char buf[4096];

	if (PFX_GETPWUID_R(getuid(), &pw, buf, sizeof buf, &res) != 0 || !res) return -1;
	if (strlen(res->pw_name) >= sizeof w->name) return -1;
	memset(w, 0, sizeof *w);
	w->uid = res->pw_uid;
	w->gid = res->pw_gid;
	strcpy(w->name, res->pw_name);
	if (res->pw_gecos) strncpy(w->gecos, res->pw_gecos, sizeof w->gecos - 1);
	return 0;
}

static int read_via_child(struct wire *w)
{
	int fds[2], status = 0;
	size_t got = 0;
	pid_t pid;

	if (pipe(fds) != 0) return -1;
	fcntl(fds[0], F_SETFD, FD_CLOEXEC);
	fcntl(fds[1], F_SETFD, FD_CLOEXEC);
	if ((pid = fork()) < 0) { close(fds[0]); close(fds[1]); return -1; }
	if (pid == 0) {
		struct wire out;
		close(fds[0]);
		if (lookup(&out) == 0 && PFX_WRITE(fds[1], &out, sizeof out) == (ssize_t) sizeof out) _exit(0);
		_exit(1);
	}
	close(fds[1]);
	while (got < sizeof *w) {
		ssize_t n = PFX_READ(fds[0], (char *) w + got, sizeof *w - got);
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) break;
		got += n;
	}
	close(fds[0]);
	/* waitpid only reaps. The child sends the record after a successful lookup and nothing else, so the whole record is the
	 * proof; the exit status is not read. With SIGCHLD ignored, or a handler that reaps, waitpid fails with ECHILD (status
	 * is then not set), which is fine. */
	while (PFX_WAITPID(pid, &status, 0) < 0 && errno == EINTR) {}
	return got == sizeof *w ? 0 : -1;
}

int pfx_read_host_account(struct pfx_account *out, void *ctx)
{
	static struct wire w;

	(void) ctx;
	if (read_via_child(&w) != 0) return -1;
	w.name[sizeof w.name - 1] = w.gecos[sizeof w.gecos - 1] = '\0';
	*out = (struct pfx_account) { w.name, w.gecos, w.uid, w.gid };
	return 0;
}

int pfx_prepare(const char *prefix, const struct pfx_ops *ops)
{
	struct pfx_account acct = { 0 };
	const char *missing = pfx_missing_account_file(prefix);

	/* A complete prefix needs no account, and no write access: that is the usual launch, and under machsrv the host
	 * database cannot be asked. Only a missing file needs the account, and then the launch stops without it. */
	if (missing) {
		if (ops->read_account(&acct, ops->ctx) != 0) {
			fprintf(stderr, "launcher: the prefix has no %s and the host account of uid %u cannot be read\n", missing, (unsigned) getuid());
			return -1;
		}
		if (!pfx_name_ok(acct.name)) {
			fprintf(stderr, "launcher: the prefix has no %s and the login name of uid %u cannot be used in it\n", missing, (unsigned) getuid());
			return -1;
		}
		if (pfx_write_account_files(prefix, &acct) != 0) fprintf(stderr, "launcher: account files not written in the prefix\n");
	}
	if (pfx_write_resolv_links(prefix) != 0) fprintf(stderr, "launcher: resolv.conf links not made in the prefix\n");
	pfx_scrub_env();
	return ops->handoff(ops->ctx);
}
