// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
// CFLAGS: -I src/libdarlingstubs/include -L/usr/lib/darling -ldarlingstubs
//
// Exercises libdarlingstubs: the first-call line on stderr, rate limit, milestones, argument capture, exit counts, the on/off switch, the size cap,
// logging from forked processes, a missing log directory and the Objective-C table. Each scenario runs in a child
// process because the switch and the log file are fixed at a process's first stub call.
// Guest: clang with the CFLAGS above, from the source root.
// Host (no prefix): add src/libdarlingstubs/stubs.c and -DDARLING_STUBS_ROOT='"<dir>"' with <dir>/private/{etc,var/log/darling-stubs}.
#include <darling-stubs.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

DARLING_STUB_FUNCTION(stub_a, "_darling_test_a", "")
DARLING_STUB_FUNCTION(stub_args, "_darling_test_args", "iiiiiiii")

#define LOG_DIR_AWAY DARLING_STUBS_ROOT "/private/var/log/darling-stubs.away"
#define ERR_FILE "darling-stubs-runtime.err"

// The log is named after the process, so it is named after this binary.
static char log_path[512], log_text[1 << 20];
static int failures;

// The size at which a non-final line stops being written: LOG_CAP - LOG_RESERVE (stubs.c:27-28, 118).
#define CAP_LIMIT (256 * 1024 - 8 * 1024)

static void check(int ok, const char *what)
{
	if (!ok) {
		fprintf(stderr, "FAIL: %s\n", what);
		failures++;
	}
}

static int count(const char *haystack, const char *needle)
{
	int n = 0;
	for (const char *p = haystack; (p = strstr(p, needle)); p += strlen(needle))
		n++;
	return n;
}

static long read_log(void)
{
	FILE *f = fopen(log_path, "r");
	long n = 0;
	if (f) {
		n = (long)fread(log_text, 1, sizeof(log_text) - 1, f);
		fclose(f);
	}
	log_text[n < 0 ? 0 : n] = '\0';
	return f ? n : -1;
}

// Runs one scenario in a fresh process and leaves its log in log_text; returns -1 if there is no log file.
static long run_keep(const char *self, const char *scenario, const char *switch_value, int capture_stderr, int keep)
{
	if (!keep) unlink(log_path);
	pid_t pid = fork();
	if (pid == 0) {
		if (switch_value) setenv("DARLING_STUBS", switch_value, 1); else unsetenv("DARLING_STUBS");
		if (capture_stderr) freopen(ERR_FILE, "w", stderr);
		execl(self, self, "child", scenario, (char *)NULL);
		_exit(127);
	}
	int status;
	waitpid(pid, &status, 0);
	check(WIFEXITED(status) && WEXITSTATUS(status) == 0, scenario);
	return read_log();
}

static long run(const char *self, const char *scenario, const char *switch_value, int capture_stderr)
{
	return run_keep(self, scenario, switch_value, capture_stderr, 0);
}

// The captured stderr of the last run.
static const char *read_err(void)
{
	static char err[256 * 1024];
	FILE *f = fopen(ERR_FILE, "r");
	err[f ? fread(err, 1, sizeof(err) - 1, f) : 0] = '\0';
	if (f) fclose(f);
	unlink(ERR_FILE);
	return err;
}

static long log_size(void)
{
	struct stat sb;
	return stat(log_path, &sb) == 0 ? (long)sb.st_size : 0;
}

static void child(const char *scenario)
{
	static char names[1600][96];

	if (!strcmp(scenario, "calls")) {
		for (int i = 0; i < 5; i++) stub_a(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
	} else if (!strcmp(scenario, "few")) {
		for (int i = 0; i < 3; i++) stub_a(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
	} else if (!strcmp(scenario, "hundred")) {
		for (int i = 0; i < 100; i++) stub_a(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
	} else if (!strcmp(scenario, "args")) {
		stub_args(0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 1.5, 0, 0, 2.5, 0, 0, 0, 0);
	} else if (!strcmp(scenario, "fork")) {
		stub_a(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
		pid_t pid = fork();
		if (pid == 0) {
			stub_a(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
			_exit(0);
		}
		waitpid(pid, NULL, 0);
		stub_a(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
	} else if (!strcmp(scenario, "errno")) {
		// the first call looks for the conf file; with stderr closed the write fails too
		errno = 77;
		stub_a(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
		if (errno != 77) _exit(3);
		close(2);
		darling_stub_objc_hit("DarlingTestClass", "doIt:with:", &names, 0);
		if (errno != 77) _exit(4);
	} else if (!strcmp(scenario, "objc")) {
		for (int i = 0; i < 6; i++) darling_stub_objc_hit("DarlingTestClass", "doIt:with:", &names, i >= 4);
	} else if (!strcmp(scenario, "cap") || !strcmp(scenario, "full")) {
		int keys = !strcmp(scenario, "cap") ? 600 : 1600, calls = !strcmp(scenario, "cap") ? 3 : 1;
		for (int i = 0; i < keys; i++) {
			snprintf(names[i], sizeof(names[i]), "ClassNameThatIsRatherLong%04d_xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx", i);
			for (int c = 0; c < calls; c++) darling_stub_objc_hit(names[i], names[i] + 8, &names, 0);
		}
	} else if (!strcmp(scenario, "pad")) {
		// Long ObjC lines come close to the limit, short ones leave a gap between a long line less one short line and
		// a long line, and a last long line crosses it. The gap then exceeds the cap note (45 B plus the pid digits) and
		// stays under 511, so the note is padded to the limit (stubs.c:123-127) on any host, not left short of it.
		int k = 0;
		long size = 0, prev = 0, line, gap;
		char pid[16];
		for (; k < 1600 && (size = log_size()) + 1500 <= CAP_LIMIT; k++) {
			prev = size;
			snprintf(names[k], sizeof(names[k]), "ClassNameThatIsRatherLong%04d_xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx", k);
			for (int c = 0; c < 3; c++) darling_stub_objc_hit(names[k], names[k] + 8, &names, 0);
		}
		line = (log_size() - prev) / 3;
		for (; k < 1599 && CAP_LIMIT - log_size() >= line; k++) {
			snprintf(names[k], sizeof(names[k]), "k%d", k);
			darling_stub_objc_hit(names[k], names[k], &names, 0);
		}
		gap = CAP_LIMIT - log_size();
		snprintf(pid, sizeof(pid), "%ld", (long)getpid());
		if (k >= 1599 || gap <= 45 + (long)strlen(pid) || gap >= line) _exit(2);
		snprintf(names[k], sizeof(names[k]), "ClassNameThatIsRatherLong%04d_xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx", k);
		darling_stub_objc_hit(names[k], names[k] + 8, &names, 0);
	}
}

int main(int argc, char **argv)
{
	const char *base = strrchr(argv[0], '/');
	snprintf(log_path, sizeof(log_path), DARLING_STUBS_LOG_DIR "%s.log", base ? base + 1 : argv[0]);
	if (argc == 3 && !strcmp(argv[1], "child")) {
		child(argv[2]);
		return 0;
	}
	mkdir(DARLING_STUBS_ROOT "/private/var/log/darling-stubs", 0755);

	long n = run(argv[0], "calls", "1", 0);
	check(n > 0 && count(log_text, "call label=_darling_test_a") == 3, "5 calls log exactly 3 lines");
	check(count(log_text, "exit label=_darling_test_a calls=5") == 1, "exit dump carries the count");
	check(count(log_text, "pid=") == count(log_text, "\n"), "every line is pid-tagged");

	run(argv[0], "hundred", "1", 0);
	check(count(log_text, "call label=_darling_test_a") == 5 && strstr(log_text, " n=10 ") && strstr(log_text, " n=100 "), "milestones at 10 and 100");

	run(argv[0], "args", "1", 0);
	check(strstr(log_text, " a0=0x11 a1=0x22 a2=0x33 a3=0x44 a4=0x55 a5=0x66") != NULL, "six integer registers reach the log");
	check((DARLING_STUBS_GPRS == 8) == (strstr(log_text, " a6=0x77 a7=0x88") != NULL), "a6 and a7 only where they are registers");
	check(strstr(log_text, " d0=0x3ff8000000000000") && strstr(log_text, " d3=0x4004000000000000") && !strstr(log_text, " d1="), "nonzero d registers only");
	check(strstr(log_text, " spec=iiiiiiii") != NULL, "argspec reaches the log");
	check(!strstr(log_text, "exit label=_darling_test_args"), "a stub called once has no exit line");

	check(run(argv[0], "calls", "0", 1) == -1, "DARLING_STUBS=0 writes no file");
	check(!*read_err(), "DARLING_STUBS=0 is silent");
	run(argv[0], "calls", "1", 1);
	check(!strcmp(read_err(), "darling-stubs: _darling_test_a is a placeholder, returning 0\n"), "a logged stub also prints its first call");
	if (access(DARLING_STUBS_CONF, F_OK) != 0) {
		check(run(argv[0], "calls", NULL, 1) == -1, "a missing conf writes no file");
		check(!strcmp(read_err(), "darling-stubs: _darling_test_a is a placeholder, returning 0\n"), "5 calls print one line by default");
		check(run(argv[0], "objc", NULL, 1) == -1, "a missing conf writes no file for objc");
		check(!strcmp(read_err(), "darling-stubs: -[DarlingTestClass doIt:with:] is a placeholder, returning 0\n"
		                          "darling-stubs: +[DarlingTestClass doIt:with:] is a placeholder, returning 0\n"), "each objc message prints one line by default");
		run(argv[0], "errno", NULL, 1);
		read_err();
		run(argv[0], "full", NULL, 1);
		const char *err = read_err();
		check(count(err, "too many different placeholder messages") == 1 && count(err, " is a placeholder") > 900,
		      "a full objc table says once by default that messages go unnamed");
	} else
		fprintf(stderr, "SKIP: %s exists, the missing-conf case cannot be tested\n", DARLING_STUBS_CONF);

	n = run(argv[0], "cap", "1", 0);
	check(n <= 256 * 1024 && n >= 240 * 1024, "300 KB of events stop at the cap");
	check(count(log_text, "cap reached") == 1 && strstr(log_text, "pid=") == log_text, "one pid-tagged cap line");
	check(count(log_text, "pid=") == count(log_text, "\n"), "the cap note is pid-tagged like every line");
	for (int i = 0; i < 5; i++) {
		long after = run_keep(argv[0], "few", "1", 0, 1);
		check(after == n && count(log_text, "cap reached") == 1, "processes after the cap add no bytes");
	}

	n = run(argv[0], "pad", "1", 0);
	check(n == CAP_LIMIT && count(log_text, "cap reached") == 1, "a cap note over a wide gap is padded to exactly the limit");

	run(argv[0], "fork", "1", 0);
	{
		int pids = 0;
		char seen[8][32] = {{0}};
		for (char *p = log_text; (p = strstr(p, "pid=")); p++) {
			char id[32];
			sscanf(p, "pid=%31s", id);
			int known = 0;
			for (int i = 0; i < pids; i++) known |= !strcmp(seen[i], id);
			if (!known && pids < 8) strcpy(seen[pids++], id);
		}
		check(pids >= 2 && count(log_text, "call label=_darling_test_a") == 3, "a fork child writes tagged lines to the same file");
	}

	rename(DARLING_STUBS_ROOT "/private/var/log/darling-stubs", LOG_DIR_AWAY);
	run(argv[0], "calls", "1", 1);
	rename(LOG_DIR_AWAY, DARLING_STUBS_ROOT "/private/var/log/darling-stubs");
	check(count(read_err(), "darling-stubs: cannot open") == 1, "a missing directory prints one stderr line");

	run(argv[0], "objc", "1", 0);
	check(strstr(log_text, "objc -[DarlingTestClass doIt:with:] n=1 ") && strstr(log_text, "objc +[DarlingTestClass doIt:with:] n=1 "), "class and selector reach the log");
	check(count(log_text, "exit objc class=DarlingTestClass sel=doIt:with: calls=4") == 1 && !strstr(log_text, "class+="), "objc exit count, + and - counted apart");
	check(strstr(log_text, "objc +[DarlingTestClass doIt:with:] n=2 ") != NULL, "meta calls are counted apart");

	run(argv[0], "full", "1", 0);
	check(count(log_text, "objc-full") == 4 && strstr(log_text, "objc table full, uncounted="), "a full objc table logs overflow a few times");

	puts(failures ? "FAIL" : "PASS");
	return failures != 0;
}
