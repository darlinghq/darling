/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest program of check_exec_classic.sh: starts classic Mac OS applications by their own path through execve, posix_spawn and
   /bin/sh -c, which is a Darling extension (on macOS exec of such a file fails and LaunchServices runs it through LaunchCFMApp):
   sys_execve hands a PEF container, a MacBinary application, and a file whose resource fork has the code of an application to
   LaunchCFMApp. Also the files it must leave alone: a binary file with no resource fork still fails with ENOEXEC, a text file
   still runs as a script, a Mach-O program is unchanged.

     exec_classic <work dir> <hello.pef> <missing-lib.pef> <launcher|nolauncher>

   The work dir is a directory of the guest (it creates its files there). With nolauncher (LaunchCFMApp is not installed, as in a
   build without PowerPC emulation) a classic application must not be started, and everything fails or runs as it did before.
   Written for x86_64 and i386. */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/xattr.h>
#include <unistd.h>

#define LAUNCHER "/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp"

extern char **environ;

static int checks, failures;
static int have_launcher;
static const char *dir;

#define CHECK(what, cond) do { checks++; if (cond) printf("PASS: %s\n", what); else { failures++; printf("FAIL: %s\n", what); } } while (0)

enum method { M_EXECVE, M_SPAWN, M_SHELL };
static const char *const method_name[] = { "execve", "posix_spawn", "sh -c" };

struct result {
	int err;        /* execve or posix_spawn failed with this errno */
	int exited;     /* the program exited ... */
	int status;     /* ... with this status */
	int sig;        /* or was killed by this signal */
	char out[4096];
	char errout[4096];
};

static void drain(int fd, char *buf, size_t cap)
{
	size_t n = 0;
	ssize_t r;

	while ((r = read(fd, buf + n, cap - 1 - n)) > 0 && n < cap - 1)
		n += (size_t)r;
	buf[n] = 0;
	close(fd);
}

static void run_env(enum method m, const char *path, char *const *extra, struct result *r)
{
	int po[2], pe[2], status, i, n = 0;
	pid_t pid = -1;
	char *argv_exec[] = { (char *)path, (char *)"an-argument", NULL };
	char *argv_sh[] = { (char *)"sh", (char *)"-c", (char *)path, NULL };
	char *env[256];

	memset(r, 0, sizeof *r);
	for (i = 0; environ[i] != NULL && n < 200; i++)
		env[n++] = environ[i];
	for (i = 0; extra != NULL && extra[i] != NULL; i++)
		env[n++] = extra[i];
	env[n] = NULL;
	if (pipe(po) != 0 || pipe(pe) != 0) {
		r->err = errno;
		return;
	}
	if (m == M_EXECVE) {
		pid = fork();
		if (pid == 0) {
			int in = open("/dev/null", O_RDONLY);

			dup2(in, 0);
			dup2(po[1], 1);
			dup2(pe[1], 2);
			close(po[0]); close(pe[0]);
			execve(path, argv_exec, env);
			_exit(200 + errno);
		}
	} else {
		posix_spawn_file_actions_t fa;
		int e;

		posix_spawn_file_actions_init(&fa);
		posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0);
		posix_spawn_file_actions_adddup2(&fa, po[1], 1);
		posix_spawn_file_actions_adddup2(&fa, pe[1], 2);
		posix_spawn_file_actions_addclose(&fa, po[0]);
		posix_spawn_file_actions_addclose(&fa, pe[0]);
		e = m == M_SPAWN ? posix_spawn(&pid, path, &fa, NULL, argv_exec, env) : posix_spawn(&pid, "/bin/sh", &fa, NULL, argv_sh, env);
		posix_spawn_file_actions_destroy(&fa);
		if (e != 0) {
			r->err = e;
			pid = -1;
		}
	}
	close(po[1]);
	close(pe[1]);
	drain(po[0], r->out, sizeof r->out);
	drain(pe[0], r->errout, sizeof r->errout);
	if (pid > 0 && waitpid(pid, &status, 0) == pid) {
		if (WIFEXITED(status)) {
			r->exited = 1;
			r->status = WEXITSTATUS(status);
			if (m == M_EXECVE && r->status >= 200) {
				r->err = r->status - 200;
				r->exited = 0;
			}
		} else if (WIFSIGNALED(status))
			r->sig = WTERMSIG(status);
	}
}

static void run(enum method m, const char *path, struct result *r)
{
	run_env(m, path, NULL, r);
}

static int ran_launcher(const struct result *r)
{
	return r->err == 0 && r->exited && r->status == 1 && strstr(r->errout, "LaunchCFMApp: ") != NULL;
}

/* ---- files ---- */

static void put_file(const char *path, const void *data, size_t length)
{
	int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0755);

	if (fd < 0 || write(fd, data, length) != (ssize_t)length || close(fd) != 0) {
		fprintf(stderr, "cannot write %s: %s\n", path, strerror(errno));
		exit(2);
	}
}

static uint8_t *get_file(const char *path, size_t *length)
{
	struct stat st;
	uint8_t *b;
	int fd = open(path, O_RDONLY);

	if (fd < 0 || fstat(fd, &st) != 0 || (b = malloc((size_t)st.st_size + 1)) == NULL || read(fd, b, (size_t)st.st_size) != st.st_size) {
		fprintf(stderr, "cannot read %s: %s\n", path, strerror(errno));
		exit(2);
	}
	close(fd);
	*length = (size_t)st.st_size;
	return b;
}

static void path_in(char *out, size_t cap, const char *name)
{
	snprintf(out, cap, "%s/%s", dir, name);
}

static void put16(uint8_t *p, unsigned v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void put32(uint8_t *p, uint32_t v) { put16(p, v >> 16); put16(p + 2, v & 0xFFFF); }

struct res { const char *type; int id; const uint8_t *data; size_t length; };

/* A resource file (Inside Macintosh: More Macintosh Toolbox, "Resource File Format"); resources of one type must be next to each other */
static size_t make_rsrc(uint8_t *b, const struct res *r, int n)
{
	size_t data_length = 0, map_off, map_length;
	uint8_t *p, *map, *tl;
	int i, ntypes = 0;
	uint32_t at[64];

	for (i = 0; i < n; i++)
		data_length += 4 + r[i].length;
	map_off = 256 + data_length;
	memset(b, 0, map_off + 28 + 2 + 8 * 8 + 12 * 64);
	p = b + 256;
	for (i = 0; i < n; i++) {
		at[i] = (uint32_t)(p - (b + 256));
		put32(p, (uint32_t)r[i].length);
		memcpy(p + 4, r[i].data, r[i].length);
		p += 4 + r[i].length;
	}
	for (i = 0; i < n; i++)
		if (i == 0 || memcmp(r[i].type, r[i - 1].type, 4) != 0)
			ntypes++;
	map = b + map_off;
	tl = map + 28;
	put16(map + 24, 28);
	{
		uint8_t *te = tl + 2, *refs = tl + 2 + 8 * ntypes;
		int t = 0;

		for (i = 0; i < n; i++) {
			if (i == 0 || memcmp(r[i].type, r[i - 1].type, 4) != 0) {
				memcpy(te + 8 * t, r[i].type, 4);
				put16(te + 8 * t + 6, (unsigned)(2 + 8 * ntypes + 12 * i));
				t++;
			}
		}
		/* the count of each type: the number of its resources, minus one */
		for (t = 0, i = 0; i < n; ) {
			int j = i;

			while (j < n && memcmp(r[j].type, r[i].type, 4) == 0)
				j++;
			put16(te + 8 * t + 4, (unsigned)(j - i - 1));
			t++;
			i = j;
		}
		for (i = 0; i < n; i++) {
			put16(refs + 12 * i, (unsigned)(r[i].id & 0xFFFF));
			put16(refs + 12 * i + 2, 0xFFFF);
			put32(refs + 12 * i + 4, at[i]);  /* attributes 0, data offset in the low 24 bits */
		}
	}
	put16(tl, (unsigned)(ntypes - 1));
	map_length = 28 + 2 + 8 * (size_t)ntypes + 12 * (size_t)n;
	put16(map + 26, (unsigned)map_length);
	put32(b, 256);
	put32(b + 4, (uint32_t)map_off);
	put32(b + 8, (uint32_t)data_length);
	put32(b + 12, (uint32_t)map_length);
	memcpy(map, b, 16);
	return map_off + map_length;
}

static uint8_t g_fork[300000];

static size_t fork_of(const char *type, int id, size_t pad)
{
	static uint8_t pad_data[200000];
	static const uint8_t body[32] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 };  /* a cfrg header: version 1, no members */
	static const uint8_t code0[16] = { 0, 0, 0, 0x10, 0, 0, 0, 0x20, 0, 0, 0, 0, 0x3F, 0x3C, 0, 0 };
	struct res r[2];
	int n = 0;

	r[n].type = type; r[n].id = id;
	r[n].data = strcmp(type, "cfrg") == 0 ? body : code0;
	r[n].length = strcmp(type, "cfrg") == 0 ? sizeof body : sizeof code0;
	n++;
	if (pad > 0) {
		r[n].type = "XXXX"; r[n].id = 1; r[n].data = pad_data; r[n].length = pad;
		n++;
	}
	return make_rsrc(g_fork, r, n);
}

static void set_fork(const char *path, size_t length)
{
	if (setxattr(path, "com.apple.ResourceFork", g_fork, length, 0, 0) != 0) {
		fprintf(stderr, "setxattr %s: %s\n", path, strerror(errno));
		exit(2);
	}
}

static void set_finder_type(const char *path, const char *type)
{
	uint8_t info[32] = { 0 };

	memcpy(info, type, 4);
	memcpy(info + 4, "????", 4);
	if (setxattr(path, "com.apple.FinderInfo", info, sizeof info, 0, 0) != 0) {
		fprintf(stderr, "setxattr %s: %s\n", path, strerror(errno));
		exit(2);
	}
}

/* a MacBinary II file: 128-byte header, data fork, resource fork, each padded to a multiple of 128 */
static size_t make_macbinary(uint8_t *out, const char *type, const uint8_t *data, size_t data_length, const uint8_t *fork, size_t fork_length)
{
	size_t at = 128, pd = (data_length + 127) & ~(size_t)127, pf = (fork_length + 127) & ~(size_t)127;

	memset(out, 0, 128 + pd + pf);
	out[1] = 3;
	memcpy(out + 2, "app", 3);
	memcpy(out + 65, type, 4);
	memcpy(out + 69, "????", 4);
	put32(out + 83, (uint32_t)data_length);
	put32(out + 87, (uint32_t)fork_length);
	out[122] = 129;  /* MacBinary II */
	out[123] = 129;
	memcpy(out + at, data, data_length);
	memcpy(out + at + pd, fork, fork_length);
	return at + pd + pf;
}

/* ---- cases ---- */

static void expect_hello(const char *what, const char *path)
{
	enum method m;
	char msg[300];
	struct result r;

	for (m = M_EXECVE; m <= M_SHELL; m++) {
		run(m, path, &r);
		snprintf(msg, sizeof msg, "%s: %s starts it through LaunchCFMApp (stdout, exit status 0)", what, method_name[m]);
		CHECK(msg, r.err == 0 && r.exited && r.status == 0 && strcmp(r.out, "hello from PEF\n") == 0);
		if (!(r.err == 0 && r.exited && r.status == 0 && strcmp(r.out, "hello from PEF\n") == 0))
			printf("  err=%d exited=%d status=%d sig=%d out=\"%s\" stderr=\"%s\"\n", r.err, r.exited, r.status, r.sig, r.out, r.errout);
	}
}

/* a launcher error that is the launcher's own: exit status 1 (the status of the launcher for an application it cannot run) or 69 (a 68k
   application it has prepared and cannot yet run), and its message on standard error */
static int launcher_error(const struct result *r)
{
	return r->err == 0 && r->exited && (r->status == 1 || r->status == 69) && strstr(r->errout, "LaunchCFMApp: ") != NULL;
}

static void expect_launcher_error(const char *what, const char *path)
{
	enum method m;
	char msg[300];
	struct result r;

	for (m = M_EXECVE; m <= M_SHELL; m++) {
		run(m, path, &r);
		snprintf(msg, sizeof msg, "%s: %s reaches LaunchCFMApp, which reports its error (no crash)", what, method_name[m]);
		CHECK(msg, launcher_error(&r));
		if (!launcher_error(&r))
			printf("  err=%d exited=%d status=%d sig=%d out=\"%s\" stderr=\"%s\"\n", r.err, r.exited, r.status, r.sig, r.out, r.errout);
	}
}

/* what exec says for a file that is not a classic application: ENOEXEC from execve and posix_spawn; the shell falls back to running
   it as a script, which is the shell's behaviour and not looked at here */
static void expect_enoexec(const char *what, const char *path)
{
	struct result r;
	char msg[300];

	run(M_EXECVE, path, &r);
	snprintf(msg, sizeof msg, "%s: execve fails with ENOEXEC", what);
	CHECK(msg, r.err == ENOEXEC);
	run(M_SPAWN, path, &r);
	snprintf(msg, sizeof msg, "%s: posix_spawn fails with ENOEXEC", what);
	CHECK(msg, r.err == ENOEXEC);
	run(M_SHELL, path, &r);
	snprintf(msg, sizeof msg, "%s: sh -c does not start it through LaunchCFMApp (no message of it, no output)", what);
	CHECK(msg, strstr(r.errout, "LaunchCFMApp") == NULL && r.out[0] == 0 && r.sig == 0);
}

static void expect_unstarted(const char *what, const char *path)
{
	struct result r;
	char msg[300];
	enum method m;

	for (m = M_EXECVE; m <= M_SHELL; m++) {
		run(m, path, &r);
		snprintf(msg, sizeof msg, "%s: %s without LaunchCFMApp neither starts it nor crashes", what, method_name[m]);
		CHECK(msg, strstr(r.out, "hello from PEF") == NULL && strstr(r.errout, "LaunchCFMApp") == NULL && r.sig == 0);
	}
}

int main(int argc, char **argv)
{
	static uint8_t big[400000];
	uint8_t random_bytes[4096];
	uint8_t *hello, *missing;
	size_t hello_length, missing_length, n, i;
	char p[1024], p2[1024];
	struct result r;
	struct stat st;

	if (argc != 5 || (strcmp(argv[4], "launcher") != 0 && strcmp(argv[4], "nolauncher") != 0)) {
		fprintf(stderr, "usage: exec_classic <work dir> <hello.pef> <missing-lib.pef> <launcher|nolauncher>\n");
		return 2;
	}
	dir = argv[1];
	have_launcher = strcmp(argv[4], "launcher") == 0;
	CHECK("the launcher is where the test expects it", (stat(LAUNCHER, &st) == 0) == have_launcher);
	hello = get_file(argv[2], &hello_length);
	missing = get_file(argv[3], &missing_length);
	for (i = 0; i < sizeof random_bytes; i++)
		random_bytes[i] = (uint8_t)(0x80 | (i * 7919u >> 3));

	/* 1. a PEF container in the data fork (a PEF's tag is text, which the text fallback would run as a shell script) */
	path_in(p, sizeof p, "pef-app");
	put_file(p, hello, hello_length);
	if (have_launcher) {
		expect_hello("PEF container", p);
		{
			char *core[] = { (char *)"DARLING_PPC_CORE=jit", NULL };
			char *core2[] = { (char *)"DARLING_PPC_CORE=interpreter", NULL };
			char *bad[] = { (char *)"DARLING_PPC_CORE=nosuchcore", NULL };
			char trace[1100], trace_out[1100];
			char *tr[3];

			run_env(M_SPAWN, p, core, &r);
			CHECK("DARLING_PPC_CORE=jit reaches the program", r.err == 0 && r.exited && r.status == 0 && strcmp(r.out, "hello from PEF\n") == 0);
			run_env(M_EXECVE, p, core2, &r);
			CHECK("DARLING_PPC_CORE=interpreter reaches the program", r.err == 0 && r.exited && r.status == 0 && strcmp(r.out, "hello from PEF\n") == 0);
			run_env(M_SPAWN, p, bad, &r);
			CHECK("a DARLING_PPC_CORE that names no core ends the program as it does when LaunchCFMApp is started directly", r.err == 0 && !(r.exited && r.status == 0));
			path_in(trace, sizeof trace, "trace.txt");
			snprintf(trace_out, sizeof trace_out, "DARLING_PPC_TRACE_OUT=%s", trace);
			tr[0] = (char *)"DARLING_PPC_TRACE=syscalls"; tr[1] = trace_out; tr[2] = NULL;
			unlink(trace);
			run_env(M_SPAWN, p, tr, &r);
			CHECK("DARLING_PPC_TRACE and DARLING_PPC_TRACE_OUT reach the program (the trace file is written)", r.exited && r.status == 0 && stat(trace, &st) == 0 && st.st_size > 0);
		}
		/* the exit status and the standard error of the launcher are the program's, as when the launcher is started by its path */
		path_in(p2, sizeof p2, "missing-lib-app");
		put_file(p2, missing, missing_length);
		{
			struct result direct, viaexec;
			char *argv_direct[] = { (char *)LAUNCHER, p2, NULL };
			pid_t pid;
			int status, po[2], pe[2];

			pipe(po); pipe(pe);
			pid = fork();
			if (pid == 0) {
				dup2(po[1], 1); dup2(pe[1], 2); close(po[0]); close(pe[0]);
				execve(LAUNCHER, argv_direct, environ);
				_exit(200 + errno);
			}
			close(po[1]); close(pe[1]);
			memset(&direct, 0, sizeof direct);
			drain(po[0], direct.out, sizeof direct.out);
			drain(pe[0], direct.errout, sizeof direct.errout);
			waitpid(pid, &status, 0);
			direct.exited = WIFEXITED(status);
			direct.status = WEXITSTATUS(status);
			run(M_EXECVE, p2, &viaexec);
			CHECK("a PEF that cannot be prepared: exit status and message are the launcher's", direct.status == 1 && viaexec.exited
				&& viaexec.status == direct.status && strstr(viaexec.errout, "LaunchCFMApp: ") != NULL
				&& strstr(viaexec.errout, strrchr(direct.errout, ':') != NULL ? strrchr(direct.errout, ':') + 2 : "") != NULL);
		}
	} else
		expect_unstarted("PEF container", p);

	/* a Carbon application bundle: LaunchCFMApp takes a file, so the executable inside is started (the bundle directory is not) */
	{
		char bundle[1024];

		path_in(bundle, sizeof bundle, "Test.app");
		mkdir(bundle, 0755);
		path_in(bundle, sizeof bundle, "Test.app/Contents");
		mkdir(bundle, 0755);
		path_in(bundle, sizeof bundle, "Test.app/Contents/MacOS");
		mkdir(bundle, 0755);
		path_in(bundle, sizeof bundle, "Test.app/Contents/MacOS/Test");
		put_file(bundle, hello, hello_length);
		if (have_launcher)
			expect_hello("the executable of a Carbon bundle", bundle);
		else
			expect_unstarted("the executable of a Carbon bundle", bundle);
		path_in(bundle, sizeof bundle, "Test.app");
		run(M_EXECVE, bundle, &r);
		CHECK("the bundle directory itself is not started", r.err != 0 && strstr(r.errout, "LaunchCFMApp") == NULL);
	}

	/* 2. a MacBinary file of type APPL: PEF data fork; a CODE 0 resource fork; type TEXT is left alone */
	n = make_macbinary(big, "APPL", hello, hello_length, NULL, 0);
	path_in(p, sizeof p, "macbinary-pef.bin");
	put_file(p, big, n);
	if (have_launcher)
		expect_hello("MacBinary with a PEF data fork", p);
	else
		expect_unstarted("MacBinary with a PEF data fork", p);
	n = make_macbinary(big, "TEXT", hello, hello_length, NULL, 0);
	path_in(p, sizeof p, "macbinary-text.bin");
	put_file(p, big, n);
	expect_enoexec("MacBinary of type TEXT", p);
	{
		size_t fl = fork_of("CODE", 0, 0);

		n = make_macbinary(big, "APPL", (const uint8_t *)"", 0, g_fork, fl);
		path_in(p, sizeof p, "macbinary-code.bin");
		put_file(p, big, n);
		if (have_launcher)
			expect_launcher_error("MacBinary with a CODE 0 resource fork", p);
		else
			expect_enoexec("MacBinary with a CODE 0 resource fork", p);
		fl = fork_of("STR ", 0, 0);
		n = make_macbinary(big, "APPL", (const uint8_t *)"", 0, g_fork, fl);
		path_in(p, sizeof p, "macbinary-nocode.bin");
		put_file(p, big, n);
		expect_enoexec("MacBinary of type APPL with no PEF and no code resource", p);
	}

	/* 3. no data fork, the resource fork in the file's attribute */
	{
		size_t fl;

		path_in(p, sizeof p, "rsrc-cfrg");
		put_file(p, "", 0);
		fl = fork_of("cfrg", 0, 0);
		set_fork(p, fl);
		if (have_launcher)
			expect_launcher_error("empty data fork, cfrg 0 in the resource fork", p);
		else
			expect_enoexec("empty data fork, cfrg 0 in the resource fork", p);
		set_finder_type(p, "APPL");
		if (have_launcher)
			expect_launcher_error("the same with the Finder file type APPL", p);
		set_finder_type(p, "TEXT");
		expect_enoexec("the same with the Finder file type TEXT", p);

		path_in(p, sizeof p, "rsrc-code");
		put_file(p, "", 0);
		fl = fork_of("CODE", 0, 0);
		set_fork(p, fl);
		set_finder_type(p, "APPL");
		if (have_launcher)
			expect_launcher_error("empty data fork, CODE 0 (a 68k application)", p);
		else
			expect_enoexec("empty data fork, CODE 0 (a 68k application)", p);

		path_in(p, sizeof p, "rsrc-code1");
		put_file(p, "", 0);
		fl = fork_of("CODE", 1, 0);
		set_fork(p, fl);
		expect_enoexec("CODE 1 only (no CODE 0)", p);

		path_in(p, sizeof p, "rsrc-other");
		put_file(p, "", 0);
		fl = fork_of("STR ", 0, 0);
		set_fork(p, fl);
		expect_enoexec("a resource fork with neither cfrg nor CODE", p);

		path_in(p, sizeof p, "rsrc-binary-data");
		put_file(p, random_bytes, 64);
		fl = fork_of("cfrg", 0, 0);
		set_fork(p, fl);
		if (have_launcher)
			expect_launcher_error("a binary data fork that is not PEF, cfrg 0 in the resource fork", p);
		else
			expect_enoexec("a binary data fork that is not PEF, cfrg 0 in the resource fork", p);

		/* a fork too big for the host's attribute: kept in the AppleDouble file next to it */
		path_in(p, sizeof p, "rsrc-big");
		put_file(p, "", 0);
		fl = fork_of("CODE", 0, 150000);
		set_fork(p, fl);
		if (have_launcher)
			expect_launcher_error("a 150 KB resource fork (an AppleDouble sidecar) with CODE 0", p);
		else
			expect_enoexec("a 150 KB resource fork (an AppleDouble sidecar) with CODE 0", p);

		/* the resource file of LaunchCFMApp's own convention: <name>.rsrc */
		path_in(p, sizeof p, "rsrc-sidecar");
		put_file(p, "", 0);
		fl = fork_of("CODE", 0, 0);
		path_in(p2, sizeof p2, "rsrc-sidecar.rsrc");
		put_file(p2, g_fork, fl);
		if (have_launcher)
			expect_launcher_error("empty data fork, CODE 0 in <name>.rsrc", p);
		else
			expect_enoexec("empty data fork, CODE 0 in <name>.rsrc", p);
	}

	/* 4. what must stay as it is */
	path_in(p, sizeof p, "random-binary");
	put_file(p, random_bytes, sizeof random_bytes);
	expect_enoexec("a binary file with no resource fork", p);
	path_in(p, sizeof p, "empty-file");
	put_file(p, "", 0);
	expect_enoexec("an empty file", p);
	{
		enum method m;
		char msg[300];

		path_in(p, sizeof p, "script-shebang");
		put_file(p, "#!/bin/sh\necho script\n", 22);
		path_in(p2, sizeof p2, "script-plain");
		put_file(p2, "echo plain\n", 11);
		for (m = M_EXECVE; m <= M_SHELL; m++) {
			run(m, p, &r);
			snprintf(msg, sizeof msg, "a #! script: %s runs it", method_name[m]);
			CHECK(msg, r.err == 0 && r.exited && r.status == 0 && strcmp(r.out, "script\n") == 0);
			run(m, p2, &r);
			snprintf(msg, sizeof msg, "a text file: %s runs it as a shell script", method_name[m]);
			CHECK(msg, r.err == 0 && r.exited && r.status == 0 && strcmp(r.out, "plain\n") == 0);
		}
		/* a text file that has a classic resource fork is still a script */
		set_fork(p2, fork_of("CODE", 0, 0));
		run(M_EXECVE, p2, &r);
		CHECK("a text file with a CODE 0 resource fork still runs as a shell script", r.err == 0 && r.exited && r.status == 0 && strcmp(r.out, "plain\n") == 0);
		run(M_SPAWN, "/bin/echo", &r);
		CHECK("a Mach-O program is unchanged (posix_spawn)", r.err == 0 && r.exited && r.status == 0 && strcmp(r.out, "an-argument\n") == 0);
		run(M_EXECVE, "/bin/echo", &r);
		CHECK("a Mach-O program is unchanged (execve)", r.err == 0 && r.exited && r.status == 0 && strcmp(r.out, "an-argument\n") == 0);
	}
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
