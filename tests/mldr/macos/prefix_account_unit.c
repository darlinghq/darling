/* SPDX-License-Identifier: GPL-3.0-only */
/* Host unit test of the launcher's prefix preparation (launcher/prefix_account.c). argv[1] is an empty scratch directory.
 * The account is made up and injected; no host account is read. */
#include <assert.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "prefix_account.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL: line %d: %s\n", __LINE__, #c); failures++; } else printf("ok: %s\n", #c); } while (0)

static char tmp[1024];
static char *P(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static char *P(const char *fmt, ...)
{
	static char b[16][2048]; static int i;
	char *o = b[i++ & 15];
	va_list ap; va_start(ap, fmt); vsnprintf(o, 2048, fmt, ap); va_end(ap);
	return o;
}
static char *slurp(const char *path)
{
	static char buf[16][8192]; static int i;
	char *o = buf[i++ & 15];
	int fd = open(path, O_RDONLY);
	ssize_t n = fd < 0 ? -1 : read(fd, o, 8191);
	if (fd >= 0) close(fd);
	if (n < 0) return "<missing>"; /* a named check fails, not a crash */
	o[n] = 0;
	return o;
}
static int mode_of(const char *path) { struct stat st; return lstat(path, &st) ? -1 : (int) (st.st_mode & 07777); }
static int exists(const char *path) { struct stat st; return lstat(path, &st) == 0; }
static int lines(const char *s) { int n = 0; for (; s && *s; s++) n += *s == '\n'; return n; }
static const char *fresh(const char *name) /* a new empty prefix */
{
	char *p = P("%s/%s", tmp, name);
	assert(mkdir(p, 0755) == 0);
	return p;
}
static void mkdirs(const char *p) { assert(mkdir(P("%s/private", p), 0755) == 0 && mkdir(P("%s/private/etc", p), 0755) == 0); }

static const struct pfx_account ACCT = { "tester", "Test User,Room 1", 501, 20 };

int main(int argc, char **argv)
{
	assert(argc == 2 && strlen(argv[1]) < 900);
	strcpy(tmp, argv[1]);

	/* contents and modes in a new prefix */
	const char *a = fresh("a");
	CHECK(pfx_write_account_files(a, &ACCT) == 0);
	CHECK(!strcmp(slurp(P("%s/private/etc/passwd", a)),
		"root:*:0:0:System Administrator:/var/root:/bin/sh\n"
		"tester:*:501:20:Test User:/Users/tester:/bin/zsh\n"));
	CHECK(!strcmp(slurp(P("%s/private/etc/master.passwd", a)),
		"root:*:0:0::0:0:System Administrator:/var/root:/bin/sh\n"
		"tester:*:501:20::0:0:Test User:/Users/tester:/bin/zsh\n"));
	const char *g = slurp(P("%s/private/etc/group", a));
	CHECK(g && strstr(g, "\nstaff:*:20:root,tester\n") && strstr(g, "\nadmin:*:80:root,tester\n") && strstr(g, "\nwheel:*:0:root\n"));
	CHECK(g && !strstr(g, "tester:*:20:")); /* gid 20 is staff: no extra group */
	CHECK(mode_of(P("%s/private/etc/passwd", a)) == 0644 && mode_of(P("%s/private/etc/master.passwd", a)) == 0644 &&
	      mode_of(P("%s/private/etc/group", a)) == 0644);
	CHECK(!strchr(slurp(P("%s/private/etc/master.passwd", a)), '$')); /* no hash */

	/* a gid macOS has no group for gets a group of the user's name; an empty full name becomes the login name */
	{
		struct pfx_account b = { "tester", NULL, 1000, 1000 };
		const char *p = fresh("gid");
		CHECK(pfx_write_account_files(p, &b) == 0);
		CHECK(strstr(slurp(P("%s/private/etc/group", p)), "\ntester:*:1000:tester\n") != NULL);
		CHECK(strstr(slurp(P("%s/private/etc/passwd", p)), "tester:*:1000:1000:tester:/Users/tester:") != NULL);
	}

	/* existing files are never changed, not their content and not their mode */
	{
		const char *p = fresh("keep");
		mkdirs(p);
		int fd = open(P("%s/private/etc/passwd", p), O_WRONLY | O_CREAT, 0600);
		assert(fd >= 0 && write(fd, "mine\n", 5) == 5);
		close(fd);
		CHECK(pfx_write_account_files(p, &ACCT) == 0);
		CHECK(!strcmp(slurp(P("%s/private/etc/passwd", p)), "mine\n") && mode_of(P("%s/private/etc/passwd", p)) == 0600);
		CHECK(exists(P("%s/private/etc/group", p)));
		char *before = strdup(slurp(P("%s/private/etc/group", p)));
		struct pfx_account other = { "other", NULL, 7, 7 };
		CHECK(pfx_write_account_files(p, &other) == 0 && !strcmp(slurp(P("%s/private/etc/group", p)), before));
		free(before);
		CHECK(!exists(P("%s/private/etc/.passwd.%d.tmp", p, (int) getpid()))); /* no temporary file is left */
	}

	/* a link in the way: a file that is a link to somewhere outside, a directory that is, the prefix's own private */
	{
		const char *out = fresh("outside"), *p = fresh("link");
		mkdirs(p);
		assert(symlink(P("%s/victim", out), P("%s/private/etc/passwd", p)) == 0); /* dangling, points out */
		assert(symlink("nowhere", P("%s/private/etc/group", p)) == 0);
		CHECK(pfx_write_account_files(p, &ACCT) == 0);
		CHECK(!exists(P("%s/victim", out)));
		char lnk[256];
		CHECK(readlink(P("%s/private/etc/passwd", p), lnk, sizeof lnk - 1) > 0); /* still a link */
		CHECK(readlink(P("%s/private/etc/group", p), lnk, sizeof lnk - 1) > 0);
		CHECK(exists(P("%s/private/etc/master.passwd", p)));

		const char *q = fresh("dirlink");
		assert(mkdir(P("%s/etc", out), 0755) == 0 && mkdir(P("%s/private", q), 0755) == 0);
		assert(symlink(P("%s/etc", out), P("%s/private/etc", q)) == 0);
		CHECK(pfx_write_account_files(q, &ACCT) == -1);
		CHECK(!exists(P("%s/etc/passwd", out)) && !exists(P("%s/etc/group", out)) && !exists(P("%s/etc/master.passwd", out)));

		const char *r = fresh("toplink");
		assert(symlink(P("%s/etc", out), P("%s/private", r)) == 0);
		CHECK(pfx_write_account_files(r, &ACCT) == -1);
		CHECK(!exists(P("%s/etc/passwd", out)));
	}

	/* a colon or newline in a name cannot add or split a record; in a full name it becomes a space. The host's home path is
	 * not an input: the guest's home is /Users/NAME */
	{
		static const char *const bad[] = { "a:b", "a\nb", "root:*:0:0", "a/b", "", "x\ry" };
		for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
			struct pfx_account b = { bad[i], NULL, 501, 20 };
			const char *p = fresh(P("bad%zu", i));
			CHECK(pfx_write_account_files(p, &b) == -1 && !exists(P("%s/private", p)));
		}
		struct pfx_account n = { "tester", "Te:st\nUs\rer:0:0", 501, 20 };
		const char *p = fresh("gecos");
		CHECK(pfx_write_account_files(p, &n) == 0);
		const char *pw = slurp(P("%s/private/etc/passwd", p)), *mp = slurp(P("%s/private/etc/master.passwd", p));
		CHECK(lines(pw) == 2 && lines(mp) == 2);
		CHECK(strstr(pw, "\ntester:*:501:20:Te st Us er 0 0:/Users/tester:/bin/zsh\n") != NULL);
		struct pfx_account z = { NULL, NULL, 1, 1 };
		CHECK(pfx_write_account_files(fresh("null"), &z) == -1 && pfx_write_account_files(fresh("null2"), NULL) == -1);
	}

	/* resolv.conf: the two links, with the targets the plan gives */
	{
		const char *p = fresh("resolv"), *out = fresh("rout");
		char lnk[256];
		CHECK(pfx_write_resolv_links(p) == 0);
		ssize_t n = readlink(P("%s/private/etc/resolv.conf", p), lnk, sizeof lnk - 1);
		CHECK(n > 0 && !strncmp(lnk, "../var/run/resolv.conf", (size_t) n) && n == 22);
		n = readlink(P("%s/private/var/run/resolv.conf", p), lnk, sizeof lnk - 1);
		CHECK(n > 0 && n == 47 && !strncmp(lnk, "/Volumes/SystemRoot/private/var/run/resolv.conf", (size_t) n));
		CHECK(pfx_write_resolv_links(p) == 0); /* a second run is success and changes nothing */

		/* existing entries stay: a regular file, and a link that leads somewhere else */
		const char *q = fresh("resolv_keep");
		assert(mkdir(P("%s/private", q), 0755) == 0 && mkdir(P("%s/private/etc", q), 0755) == 0);
		int fd = open(P("%s/private/etc/resolv.conf", q), O_WRONLY | O_CREAT, 0600);
		assert(fd >= 0 && write(fd, "nameserver 192.0.2.1\n", 21) == 21);
		close(fd);
		assert(mkdir(P("%s/private/var", q), 0755) == 0 && mkdir(P("%s/private/var/run", q), 0755) == 0);
		assert(symlink("/elsewhere", P("%s/private/var/run/resolv.conf", q)) == 0);
		CHECK(pfx_write_resolv_links(q) == 0);
		CHECK(!strcmp(slurp(P("%s/private/etc/resolv.conf", q)), "nameserver 192.0.2.1\n"));
		n = readlink(P("%s/private/var/run/resolv.conf", q), lnk, sizeof lnk - 1);
		CHECK(n == 10 && !strncmp(lnk, "/elsewhere", 10));

		/* a directory that is a link out of the prefix is not followed */
		const char *r = fresh("resolv_dirlink");
		assert(mkdir(P("%s/run", out), 0755) == 0 && mkdir(P("%s/private", r), 0755) == 0 && mkdir(P("%s/private/var", r), 0755) == 0);
		assert(symlink(P("%s/run", out), P("%s/private/var/run", r)) == 0);
		CHECK(pfx_write_resolv_links(r) == -1);
		CHECK(!exists(P("%s/run/resolv.conf", out)));
		CHECK(readlink(P("%s/private/etc/resolv.conf", r), lnk, sizeof lnk - 1) > 0); /* the other link was still made */
	}

	/* the environment: each variable alone, and the others stay */
	{
		static const char *const v[] = { "LAUNCHD_SOCKET", "__LAUNCHD_FD", "__USE_SYSTEM_LAUNCHD", "SUDO_COMMAND" };
		for (int i = 0; i < 4; i++) {
			for (int j = 0; j < 4; j++) unsetenv(v[j]);
			setenv("KEEP_ME", "1", 1);
			setenv(v[i], "x", 1);
			pfx_scrub_env();
			CHECK(!getenv(v[i]) && getenv("KEEP_ME"));
		}
		for (int j = 0; j < 4; j++) setenv(v[j], "x", 1);
		pfx_scrub_env();
		CHECK(!getenv(v[0]) && !getenv(v[1]) && !getenv(v[2]) && !getenv(v[3]));
	}

	printf(failures ? "prefix_account_unit FAILED: %d\n" : "prefix_account_unit OK\n", failures);
	return failures != 0;
}
