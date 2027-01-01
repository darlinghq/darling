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
#include <crt_externs.h>
#include <errno.h>
#include <pwd.h>
#include <sched.h>
#include <sys/stat.h>
#include <signal.h>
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

/* The fakes for the reader. The account database and the child's message are replaced, the rest is real. */
static pid_t parent_pid;
static int pw_mode;    /* 0 real, 1 made-up account, 2 no such user, 3 error, 4 name too long, 5 very long full name */
static int wait_mode;  /* 0 real, 1 ECHILD with status 256 (the child is reaped), 2 EINTR once without reaping */
static int read_mode;  /* 0 real, 1 EINTR once */
static int cwrite_mode; /* the child: 0 real, 1 dies before, 2 half then exit 0, 3 all then exit 1, 4 half then SIGKILL */
static char longname[400], longgecos[3100];

int pfx_t_getpwuid_r(uid_t uid, struct passwd *pw, char *buf, size_t len, struct passwd **res)
{
	static struct passwd fake;
	if (pw_mode == 0) return getpwuid_r(uid, pw, buf, len, res);
	*res = NULL;
	if (pw_mode == 2) return 0;
	if (pw_mode == 3) return ERANGE;
	fake = (struct passwd) { .pw_name = "tester", .pw_gecos = "Test User,Room 1", .pw_uid = 3000000000u, .pw_gid = 20 };
	if (pw_mode == 4) fake.pw_name = longname;
	if (pw_mode == 5) fake.pw_gecos = longgecos;
	*pw = fake;
	*res = pw;
	return 0;
}

pid_t pfx_t_waitpid(pid_t pid, int *status, int opt)
{
	static int once;
	if (wait_mode == 1) {
		waitpid(pid, status, opt);
		*status = 256;
		errno = ECHILD;
		return -1;
	}
	if (wait_mode == 2 && !once++) { errno = EINTR; return -1; }
	return waitpid(pid, status, opt);
}

ssize_t pfx_t_read(int fd, void *b, size_t n)
{
	static int once;
	if (read_mode == 1 && !once++) { errno = EINTR; return -1; }
	return read(fd, b, n);
}

/* Another launcher wins the race for "etc": 1 it made the directory, 2 it put a link out of the prefix, 3 a file */
static int mk_mode;
static const char *mk_target;
int pfx_t_mkdirat(int fd, const char *name, mode_t mode)
{
	if (!mk_mode || strcmp(name, "etc")) return mkdirat(fd, name, mode);
	if (mk_mode == 1) mkdirat(fd, name, mode);
	if (mk_mode == 2) symlinkat(mk_target, fd, name);
	if (mk_mode == 3) close(openat(fd, name, O_WRONLY | O_CREAT | O_EXCL, 0600));
	errno = EEXIST;
	return -1;
}

static int fwrite_mode; /* the file writes in this process: 0 real, 1 short, 2 fail, 3 fail the first, 4 watch WATCH */
static int fwrite_calls, watch_seen;
static const char *watch;

ssize_t pfx_t_write(int fd, const void *b, size_t n)
{
	if (getpid() == parent_pid && fwrite_mode) {
		fwrite_calls++;
		if (fwrite_mode == 4 && fwrite_calls == 1 && watch && access(watch, F_OK) == 0) watch_seen = 1;
		if (fwrite_mode == 1) return write(fd, b, n - 1);
		if (fwrite_mode == 2 || (fwrite_mode == 3 && fwrite_calls == 1)) { errno = EIO; return -1; }
	}
	if (getpid() != parent_pid && cwrite_mode) {
		if (cwrite_mode == 1) _exit(0);
		if (cwrite_mode == 2) { write(fd, b, n / 2); _exit(0); }
		if (cwrite_mode == 3) { write(fd, b, n); _exit(1); }
		if (cwrite_mode == 4) { write(fd, b, n / 2); raise(SIGKILL); }
	}
	return write(fd, b, n);
}

static int open_fds(void)
{
	int n = 0;
	for (int fd = 0; fd < 256; fd++) n += fcntl(fd, F_GETFD) != -1;
	return n;
}
static int no_child_left(void) { int s; errno = 0; return waitpid(-1, &s, WNOHANG) == -1 && errno == ECHILD; }
static void on_alarm(int sig) { static const char m[] = "TIMEOUT: the reader tests did not end\n"; (void) sig; write(1, m, sizeof m - 1); _exit(1); }
static void reap_handler(int sig) { int s; (void) sig; while (waitpid(-1, &s, WNOHANG) > 0) {} }
static int saved_err = -1;
static void err_begin(const char *file) { fflush(stderr); saved_err = dup(2); int fd = open(file, O_WRONLY | O_CREAT | O_TRUNC, 0600); dup2(fd, 2); close(fd); }
static const char *err_end(const char *file) { fflush(stderr); dup2(saved_err, 2); close(saved_err); return slurp(file); }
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
static int rd_bad(struct pfx_account *o, void *c) { struct run *r = c; r->reads++; *o = ACCT; o->name = "a:b"; return 0; }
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
	/* the same prefix again is complete: no read at all, and slot 8 still 0 */
	slot_in_handoff = -1;
	CHECK(pfx_prepare(P("%s/slot8", tmp), &ops) == 7 && slot_in_handoff == 1 && ha_tsd_word(8) == 0);
	printf(failures ? "slot8 FAILED: %d\n" : "slot8 OK\n", failures);
	return failures != 0;
}

int main(int argc, char **argv)
{
	assert((argc == 2 || argc == 3) && strlen(argv[1]) < 900);
	parent_pid = getpid();
	setvbuf(stdout, NULL, _IOLBF, 0); /* a kill or _exit must not lose the lines before it */
	umask(022);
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
		for (int n = 3; n <= 4; n++) { /* the group file draws 4 when passwd had to retry, 3 when it did not */
			int fd = open(P("%s/private/etc/.group.0000000%d", p, n), O_WRONLY | O_CREAT, 0600);
			assert(fd >= 0 && write(fd, "left\n", 5) == 5);
			close(fd);
		}
		rand_fixed = 1; rand_counter = 0;
		CHECK(pfx_write_account_files(p, &ACCT) == 0);
		rand_fixed = 0;
		CHECK(!exists(P("%s/victim", out)));
		CHECK(strstr(slurp(P("%s/private/etc/passwd", p)), "tester:*:501:20:") != NULL);
		CHECK(strstr(slurp(P("%s/private/etc/group", p)), "\nstaff:*:20:root,tester\n") != NULL);
		CHECK(!strcmp(slurp(P("%s/private/etc/.group.00000004", p)), "left\n")); /* the leftovers are untouched */
		CHECK(!strcmp(slurp(P("%s/private/etc/.group.00000003", p)), "left\n"));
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
				alarm(30); /* a way out if the parent is killed while this child waits at the barrier */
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

	/* the whole group file, the ids as unsigned numbers, the modes of the directories made */
	{
		const char *p = fresh("exact");
		CHECK(pfx_write_account_files(p, &ACCT) == 0);
		CHECK(!strcmp(slurp(P("%s/private/etc/group", p)),
			"nobody:*:-2:\nnogroup:*:-1:\nwheel:*:0:root\ndaemon:*:1:root\nkmem:*:2:root\nsys:*:3:root\ntty:*:4:root\n"
			"operator:*:5:root\nmail:*:6:\nbin:*:7:\nprocview:*:8:root\nprocmod:*:9:root\nowner:*:10:\neveryone:*:12:tester\n"
			"group:*:16:\nstaff:*:20:root,tester\n_appstore:*:33:tester\nlocalaccounts:*:61:tester\n_appserverusr:*:79:tester\n"
			"admin:*:80:root,tester\n_appserveradm:*:81:tester\n_lpadmin:*:98:tester\n_lpoperator:*:100:tester\n"
			"_developer:*:204:tester\n_analyticsusers:*:250:tester\n"));
		CHECK(mode_of(P("%s/private", p)) == 0755 && mode_of(P("%s/private/etc", p)) == 0755);
		struct pfx_account big = { "tester", NULL, 3000000000u, 20 };
		const char *q = fresh("bigid");
		CHECK(pfx_write_account_files(q, &big) == 0);
		CHECK(strstr(slurp(P("%s/private/etc/passwd", q)), "\ntester:*:3000000000:20:tester:/Users/tester:") != NULL);
		CHECK(strstr(slurp(P("%s/private/etc/master.passwd", q)), "\ntester:*:3000000000:20::0:0:tester:") != NULL);
		pfx_write_resolv_links(q);
		CHECK(mode_of(P("%s/private/var", q)) == 0755 && mode_of(P("%s/private/var/run", q)) == 0755);
	}

	/* a write that is short or fails leaves no file; the others are still tried; the launch still hands over */
	{
		const char *p = fresh("shortw");
		fwrite_mode = 1;
		CHECK(pfx_write_account_files(p, &ACCT) == -1);
		fwrite_mode = 0;
		CHECK(!exists(P("%s/private/etc/passwd", p)) && !exists(P("%s/private/etc/group", p)) && dotfiles(P("%s/private/etc", p)) == 0);

		const char *q = fresh("firstw");
		fwrite_mode = 3; fwrite_calls = 0;
		CHECK(pfx_write_account_files(q, &ACCT) == -1);
		fwrite_mode = 0;
		CHECK(!exists(P("%s/private/etc/passwd", q)) && exists(P("%s/private/etc/master.passwd", q)) && exists(P("%s/private/etc/group", q)));
		CHECK(fwrite_calls == 3);

		struct run f = { fresh("failw"), 0, 0, 0, 0, 0, 0 };
		struct pfx_ops o = { rd, ho, &f };
		fwrite_mode = 2;
		err_begin(P("%s/err4", tmp));
		int rc = pfx_prepare(f.prefix, &o);
		const char *msg = err_end(P("%s/err4", tmp));
		fwrite_mode = 0;
		CHECK(rc == 42 && f.handoffs == 1 && strstr(msg, "account files not written"));

		/* the final name does not exist while the content is written: it appears whole or not at all */
		const char *w = fresh("inplace");
		mkdirs(w);
		watch = P("%s/private/etc/passwd", w); watch_seen = 0; fwrite_calls = 0; fwrite_mode = 4; /* at the first write */
		CHECK(pfx_write_account_files(w, &ACCT) == 0);
		fwrite_mode = 0; watch = NULL;
		CHECK(!watch_seen && exists(P("%s/private/etc/passwd", w)));
	}

	/* the reader: what it returns, and what it does to the process */
	{
		struct pfx_account r;
		parent_pid = getpid();
		signal(SIGALRM, on_alarm);
		alarm(20);
		memset(longname, 'n', 256); /* 256 bytes: one too many for the record */
		memset(longgecos, 'g', sizeof longgecos - 1);
		pw_mode = 1;
		CHECK(pfx_read_host_account(&r, NULL) == 0);
		CHECK(!strcmp(r.name, "tester") && !strcmp(r.gecos, "Test User,Room 1") && r.uid == 3000000000u && r.gid == 20);
		int fds_before = open_fds(); /* no descriptor stays open after a successful read (early: a leak could hang the rest) */
		pfx_read_host_account(&r, NULL);
		CHECK(open_fds() == fds_before);
		pw_mode = 5;
		CHECK(pfx_read_host_account(&r, NULL) == 0 && strlen(r.gecos) == 255 && r.gecos[254] == 'g'); /* cut, not refused */
		pw_mode = 2; CHECK(pfx_read_host_account(&r, NULL) == -1); /* no such user */
		pw_mode = 3; CHECK(pfx_read_host_account(&r, NULL) == -1); /* lookup error */
		pw_mode = 4; CHECK(pfx_read_host_account(&r, NULL) == -1); /* name too long for the record */

		/* a child that dies before, in the middle of, or after the message */
		pw_mode = 1;
		cwrite_mode = 1; CHECK(pfx_read_host_account(&r, NULL) == -1);
		cwrite_mode = 2; CHECK(pfx_read_host_account(&r, NULL) == -1); /* a short read */
		cwrite_mode = 4; CHECK(pfx_read_host_account(&r, NULL) == -1);
		cwrite_mode = 3; CHECK(pfx_read_host_account(&r, NULL) == 0); /* the whole record is the proof, not the exit status */
		cwrite_mode = 0;
		CHECK(no_child_left()); /* every child was reaped, also the dead ones */

		/* waitpid cannot give a status: SIGCHLD ignored, a handler that reaps, a fake that fails with ECHILD */
		signal(SIGCHLD, SIG_IGN);
		CHECK(pfx_read_host_account(&r, NULL) == 0 && r.gid == 20);
		signal(SIGCHLD, reap_handler);
		CHECK(pfx_read_host_account(&r, NULL) == 0 && r.gid == 20);
		signal(SIGCHLD, SIG_DFL);
		wait_mode = 1; CHECK(pfx_read_host_account(&r, NULL) == 0 && r.gid == 20);
		CHECK(no_child_left());
		wait_mode = 2; CHECK(pfx_read_host_account(&r, NULL) == 0 && r.gid == 20); /* EINTR is retried */
		wait_mode = 0;
		CHECK(no_child_left());
		read_mode = 1; CHECK(pfx_read_host_account(&r, NULL) == 0 && r.gid == 20);
		read_mode = 0;

		/* no descriptor stays open, on success or failure */
		int before = open_fds();
		pfx_read_host_account(&r, NULL);
		pw_mode = 2; pfx_read_host_account(&r, NULL);
		CHECK(open_fds() == before);
		pw_mode = 0;
		alarm(0);
	}

	/* a lost race: the directory is there (fine), or a link out of the prefix or a file is there instead (refused) */
	{
		const char *out = fresh("lostout");
		assert(mkdir(P("%s/etc", out), 0755) == 0);
		mk_target = P("%s/etc", out);
		for (int m = 1; m <= 3; m++) {
			const char *p = fresh(P("lost%d", m));
			assert(mkdir(P("%s/private", p), 0755) == 0);
			mk_mode = m;
			int rc = pfx_write_account_files(p, &ACCT);
			mk_mode = 0;
			if (m == 1) CHECK(rc == 0 && exists(P("%s/private/etc/passwd", p)));
			else CHECK(rc == -1 && !exists(P("%s/etc/passwd", out)) && !exists(P("%s/etc/group", out)));
		}
	}

	/* a prefix with its account files but no resolv.conf links still gets the links, with no account read */
	{
		struct run l = { fresh("nolinks"), 0, 0, 0, 0, 0, 0 };
		struct pfx_ops o = { rd, ho, &l };
		assert(pfx_write_account_files(l.prefix, &ACCT) == 0);
		CHECK(!exists(P("%s/private/etc/resolv.conf", l.prefix)));
		CHECK(pfx_prepare(l.prefix, &o) == 42 && l.reads == 0);
		char lnk[256];
		CHECK(readlink(P("%s/private/etc/resolv.conf", l.prefix), lnk, sizeof lnk - 1) > 0 &&
		      readlink(P("%s/private/var/run/resolv.conf", l.prefix), lnk, sizeof lnk - 1) > 0);
	}

	/* pfx_missing_account_file leaves no descriptor open on any of its paths: no private, no etc, partial, complete */
	{
		const char *none = fresh("fd_none"), *priv = fresh("fd_private"), *part = fresh("fd_partial"), *full = fresh("fd_full");
		assert(mkdir(P("%s/private", priv), 0755) == 0);
		assert(pfx_write_account_files(full, &ACCT) == 0);
		mkdirs(part);
		int before = open_fds();
		CHECK(pfx_missing_account_file(none) && pfx_missing_account_file(priv) && pfx_missing_account_file(part) && !pfx_missing_account_file(full));
		CHECK(open_fds() == before);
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

		/* GUEST_ in front, once or twice, counts as the name; look-alikes stay */
		setenv("GUEST_LAUNCHD_SOCKET", "x", 1);
		setenv("GUEST_GUEST_SUDO_COMMAND", "x", 1);
		setenv("GUEST_GUEST___LAUNCHD_FD", "x", 1);
		setenv("LAUNCHD_SOCKET_X", "keep", 1);
		setenv("XGUEST_LAUNCHD_SOCKET", "keep", 1);
		setenv("GUEST_LAUNCHD", "keep", 1);
		pfx_scrub_env();
		CHECK(!getenv("GUEST_LAUNCHD_SOCKET") && !getenv("GUEST_GUEST_SUDO_COMMAND") && !getenv("GUEST_GUEST___LAUNCHD_FD"));
		CHECK(getenv("LAUNCHD_SOCKET_X") && getenv("XGUEST_LAUNCHD_SOCKET") && getenv("GUEST_LAUNCHD") && getenv("KEEP_ME"));

		/* the vector itself: hits next to each other, first and last, the same name twice, empty; the order is kept */
		char **saved = *_NSGetEnviron();
		char *adj[] = { "A=1", "LAUNCHD_SOCKET=x", "SUDO_COMMAND=y", "B=2", "GUEST___USE_SYSTEM_LAUNCHD=1", "GUEST_GUEST___LAUNCHD_FD=3", "C=3", NULL };
		char *ends[] = { "SUDO_COMMAND=1", "X=1", "GUEST___LAUNCHD_FD=3", NULL };
		char *twice[] = { "LAUNCHD_SOCKET=a", "Y=1", "LAUNCHD_SOCKET=b", "Y2=2", NULL };
		char *alls[] = { "LAUNCHD_SOCKET=a", "SUDO_COMMAND=b", NULL };
		char *none[] = { NULL };
		char *like[] = { "P=1", "LAUNCHD_SOCKET_X=1", "SUDO_COMMAND", NULL };
		*_NSGetEnviron() = adj; pfx_scrub_env();
		CHECK(adj[0] && !strcmp(adj[0], "A=1") && !strcmp(adj[1], "B=2") && !strcmp(adj[2], "C=3") && !adj[3]);
		*_NSGetEnviron() = ends; pfx_scrub_env();
		CHECK(!strcmp(ends[0], "X=1") && !ends[1]);
		*_NSGetEnviron() = twice; pfx_scrub_env();
		CHECK(!strcmp(twice[0], "Y=1") && !strcmp(twice[1], "Y2=2") && !twice[2]);
		*_NSGetEnviron() = alls; pfx_scrub_env();
		CHECK(!alls[0]);
		*_NSGetEnviron() = none; pfx_scrub_env();
		CHECK(!none[0]);
		*_NSGetEnviron() = like; pfx_scrub_env();
		CHECK(!strcmp(like[0], "P=1") && !strcmp(like[1], "LAUNCHD_SOCKET_X=1") && !strcmp(like[2], "SUDO_COMMAND") && !like[3]);
		/* the shortened vector still works for getenv, setenv and unsetenv of other names */
		*_NSGetEnviron() = adj;
		CHECK(getenv("B") && !strcmp(getenv("B"), "2") && !getenv("LAUNCHD_SOCKET"));
		CHECK(setenv("NEWVAR", "n", 1) == 0 && getenv("NEWVAR") && !strcmp(getenv("NEWVAR"), "n") && getenv("A") && getenv("C"));
		CHECK(unsetenv("B") == 0 && !getenv("B") && getenv("A") && getenv("C") && getenv("NEWVAR"));
		*_NSGetEnviron() = saved;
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

		/* a complete prefix: no read, no message, also with a read-only etc and var/run */
		struct run c = { fresh("complete"), 0, 0, 0, 0, 0, 0 };
		assert(pfx_write_account_files(c.prefix, &ACCT) == 0 && pfx_write_resolv_links(c.prefix) == 0);
		chmod(P("%s/private/etc", c.prefix), 0555);
		chmod(P("%s/private/var/run", c.prefix), 0555);
		ops.ctx = &c;
		setenv("LAUNCHD_SOCKET", "/x", 1); /* set again: a complete prefix is scrubbed too */
		setenv("__LAUNCHD_FD", "3", 1);
		err_begin(P("%s/err1", tmp));
		int rc = pfx_prepare(c.prefix, &ops);
		const char *msg = err_end(P("%s/err1", tmp));
		chmod(P("%s/private/etc", c.prefix), 0755);
		chmod(P("%s/private/var/run", c.prefix), 0755);
		CHECK(rc == 42 && c.reads == 0 && c.handoffs == 1);
		CHECK(!*msg);
		CHECK(c.files_at_handoff && c.env_clean_at_handoff);

		/* one file missing: the account is read, and only that file is written */
		struct run m = { fresh("missing1"), 0, 0, 0, 0, 0, 0 };
		assert(pfx_write_account_files(m.prefix, &ACCT) == 0 && pfx_write_resolv_links(m.prefix) == 0);
		assert(unlink(P("%s/private/etc/group", m.prefix)) == 0);
		ops.ctx = &m;
		CHECK(pfx_missing_account_file(m.prefix) && !strcmp(pfx_missing_account_file(m.prefix), "group"));
		CHECK(pfx_prepare(m.prefix, &ops) == 42 && m.reads == 1 && !pfx_missing_account_file(m.prefix));
		CHECK(!pfx_missing_account_file(c.prefix));

		/* a file missing and no account: stop, the message names the file and the uid, nothing is handed over */
		struct run n = { fresh("missing2"), 0, 0, 0, 0, 0, 1 };
		ops.ctx = &n;
		char want[64];
		snprintf(want, sizeof want, "of uid %u", (unsigned) getuid());
		err_begin(P("%s/err2", tmp));
		rc = pfx_prepare(n.prefix, &ops);
		msg = err_end(P("%s/err2", tmp));
		CHECK(rc == -1 && n.handoffs == 0 && strstr(msg, "no passwd") && strstr(msg, want));

		/* a file missing and a name the files cannot hold: the same */
		struct run b = { fresh("missing3"), 0, 0, 0, 0, 0, 0 };
		ops.ctx = &b;
		ops.read_account = rd_bad;
		err_begin(P("%s/err3", tmp));
		rc = pfx_prepare(b.prefix, &ops);
		msg = err_end(P("%s/err3", tmp));
		CHECK(rc == -1 && b.handoffs == 0 && strstr(msg, "login name") && !exists(P("%s/private", b.prefix)));
		ops.read_account = rd;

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
