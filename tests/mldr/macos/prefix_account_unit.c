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
#include <dirent.h>
#include <pwd.h>
#include <sched.h>
#include <stdatomic.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include "ha_tsd.h"
#include "prefix_account.h"

/* The seam for the temporary names: a counter when the test asks, else the real thing. */
static unsigned rand_counter;
static int rand_fixed;
unsigned pfx_t_rand32(void) { return rand_fixed ? ++rand_counter : arc4random(); }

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
static int dotfiles(const char *dir)
{
	int n = 0;
	DIR *d = opendir(dir);
	for (struct dirent *e; d && (e = readdir(d));) n += e->d_name[0] == '.' && strcmp(e->d_name, ".") && strcmp(e->d_name, "..");
	if (d) closedir(d);
	return n;
}
static const char *fresh(const char *name) /* a new empty prefix */
{
	char *p = P("%s/%s", tmp, name);
	assert(mkdir(p, 0755) == 0);
	return p;
}
static void mkdirs(const char *p) { assert(mkdir(P("%s/private", p), 0755) == 0 && mkdir(P("%s/private/etc", p), 0755) == 0); }

static const struct pfx_account ACCT = { "tester", "Test User,Room 1", 501, 20 };

struct run { const char *prefix; int reads, handoffs, files_at_handoff, env_clean_at_handoff, reads_at_handoff; int fail; };
static int rd(struct pfx_account *o, void *c) { struct run *r = c; r->reads++; if (r->fail) return -1; *o = ACCT; return 0; }
static int ho(void *c)
{
	struct run *r = c;
	r->handoffs++;
	r->reads_at_handoff = r->reads;
	r->files_at_handoff = exists(P("%s/private/etc/passwd", r->prefix)) && exists(P("%s/private/etc/resolv.conf", r->prefix)) &&
		exists(P("%s/private/var/run/resolv.conf", r->prefix));
	r->env_clean_at_handoff = !getenv("LAUNCHD_SOCKET") && !getenv("__LAUNCHD_FD");
	return 42;
}

static int slot_in_handoff = -1;
static int ho_slot(void *c) { (void) c; slot_in_handoff = ha_tsd_word(8) == 0; return 7; }

/* Run alone, in a fresh process: host TSD slot 8 is 0 before, inside the handoff and after a whole pfx_prepare with the real
 * reader. The positive control: the direct lookup in a separate process does make it non-zero. */
static int slot8(void)
{
	int status = -1;
	pid_t pid;

	CHECK(ha_tsd_word(8) == 0);
	if ((pid = fork()) == 0) {
		struct passwd pw, *res;
		char buf[4096];
		getpwuid_r(getuid(), &pw, buf, sizeof buf, &res);
		_exit(ha_tsd_word(8) != 0 ? 0 : 1);
	}
	assert(pid > 0 && waitpid(pid, &status, 0) == pid);
	CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0); /* control: getpwuid_r sets slot 8 */
	CHECK(ha_tsd_word(8) == 0); /* the control ran in a child */

	struct pfx_ops ops = { pfx_read_host_account, ho_slot, NULL };
	CHECK(pfx_prepare(fresh("slot8"), &ops) == 7);
	CHECK(slot_in_handoff == 1);
	CHECK(ha_tsd_word(8) == 0);
	printf(failures ? "slot8 FAILED: %d\n" : "slot8 OK\n", failures);
	return failures != 0;
}

int main(int argc, char **argv)
{
	assert((argc == 2 || argc == 3) && strlen(argv[1]) < 900);
	strcpy(tmp, argv[1]);
	if (argc == 3) return slot8();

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
		CHECK(dotfiles(P("%s/private/etc", p)) == 0); /* no temporary file is left */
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

	/* a leftover or planted entry with the name the launcher would use for its temporary file is never used or followed */
	{
		const char *out = fresh("tmpout"), *p = fresh("tmpplant");
		mkdirs(p);
		assert(symlink(P("%s/victim", out), P("%s/private/etc/.passwd.00000001", p)) == 0);
		int fd = open(P("%s/private/etc/.group.00000003", p), O_WRONLY | O_CREAT, 0600);
		assert(fd >= 0 && write(fd, "left\n", 5) == 5);
		close(fd);
		rand_fixed = 1; rand_counter = 0;
		CHECK(pfx_write_account_files(p, &ACCT) == 0);
		rand_fixed = 0;
		CHECK(!exists(P("%s/victim", out)));
		CHECK(strstr(slurp(P("%s/private/etc/passwd", p)), "tester:*:501:20:") != NULL);
		CHECK(strstr(slurp(P("%s/private/etc/group", p)), "\nstaff:*:20:root,tester\n") != NULL);
		CHECK(!strcmp(slurp(P("%s/private/etc/.group.00000003", p)), "left\n")); /* the leftover is untouched */
	}

	/* two first launches at once, released together: both must end with the files and both links */
	{
		enum { ROUNDS = 400 };
		atomic_int *ready = mmap(NULL, sizeof *ready, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
		int bad = 0, missing = 0;
		assert(ready != MAP_FAILED);
		for (int r = 0; r < ROUNDS; r++) {
			const char *p = fresh(P("race%d", r));
			pid_t pid;
			atomic_store(ready, 0);
			if ((pid = fork()) == 0) {
				atomic_fetch_add(ready, 1);
				while (atomic_load(ready) < 2) sched_yield();
				_exit(pfx_write_account_files(p, &ACCT) == 0 && pfx_write_resolv_links(p) == 0 ? 0 : 1);
			}
			atomic_fetch_add(ready, 1);
			while (atomic_load(ready) < 2) sched_yield();
			int mine = pfx_write_account_files(p, &ACCT) == 0 && pfx_write_resolv_links(p) == 0, status = 0;
			assert(waitpid(pid, &status, 0) == pid);
			bad += !mine + !(WIFEXITED(status) && WEXITSTATUS(status) == 0);
			missing += !(exists(P("%s/private/etc/passwd", p)) && exists(P("%s/private/etc/group", p)) &&
				exists(P("%s/private/etc/master.passwd", p)) && exists(P("%s/private/etc/resolv.conf", p)) &&
				exists(P("%s/private/var/run/resolv.conf", p))) + (dotfiles(P("%s/private/etc", p)) != 0);
		}
		CHECK(bad == 0);
		CHECK(missing == 0);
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

	/* the order: the account is read before the handoff, and at the handoff the files and links are there and the
	 * environment is clean */
	{
		struct run s = { 0 };
		struct pfx_ops ops;
		ops = (struct pfx_ops) { rd, ho, &s };
		s.prefix = fresh("order");
		setenv("LAUNCHD_SOCKET", "/x", 1);
		setenv("__LAUNCHD_FD", "3", 1);
		CHECK(pfx_prepare(s.prefix, &ops) == 42);
		CHECK(s.reads == 1 && s.handoffs == 1 && s.reads_at_handoff == 1);
		CHECK(s.files_at_handoff && s.env_clean_at_handoff);
		CHECK(strstr(slurp(P("%s/private/etc/passwd", s.prefix)), "tester:*:501:20:") != NULL);

		/* no account: no handoff and nothing written */
		struct run f = { fresh("noacct"), 0, 0, 0, 0, 0, 1 };
		ops.ctx = &f;
		CHECK(pfx_prepare(f.prefix, &ops) == -1 && f.handoffs == 0 && !exists(P("%s/private", f.prefix)));

		/* the host reader gives the current user's ids (the name is not printed) */
		struct pfx_account h;
		CHECK(pfx_read_host_account(&h, NULL) == 0 && h.uid == getuid() && h.name && *h.name);
	}

	printf(failures ? "prefix_account_unit FAILED: %d\n" : "prefix_account_unit OK\n", failures);
	return failures != 0;
}
