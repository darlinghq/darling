// Copyright (C) 2026 Lubos Dolezel
//
// abort_with_reason() and abort_with_payload() (<sys/reason.h>) terminate the calling process
// only: the reason is attached to that process's exit. A program that aborts this way, or that
// dyld aborts because of a missing symbol, must not take down the other members of its process
// group, such as the shell that started it or a sibling job.
//
// A child in the parent's process group aborts, while a bystander in the same group stays up.
// The parent must survive, see the child killed by SIGABRT, and find the bystander still
// running. The abort call must not return even when SIGABRT is blocked, ignored or handled.
// With SIGABRT blocked the child dies of SIGABRT; when it is ignored or its handler returns, the
// child dies of SIGKILL (QUIRK, black-box observation on macOS 26.7.3 and 10.14.4: the process is
// then terminated by a fallback instead; this test pins it).
// Finally a shell launches a copy of this program in which an imported symbol name has been
// altered so that dyld cannot find it and aborts the launch. The shell must survive and report
// the abort status 128 + SIGABRT.
#include <errno.h>
#include <limits.h>
#include <mach-o/dyld.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#if __has_include(<sys/reason.h>)
#include <sys/reason.h>
#else
#define OS_REASON_TEST 5
void abort_with_reason(uint32_t, uint64_t, const char *, uint64_t) __attribute__((noreturn));
void abort_with_payload(uint32_t, uint64_t, void *, uint32_t, const char *, uint64_t) __attribute__((noreturn));
#endif


// Referenced through a pointer so that dyld binds it at launch. The copy used for the missing
// symbol test has the name of this import altered in its string table.
static int (*volatile imported_function)(const char *) = atoi;

static int failures;

#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

enum mode { PLAIN, BLOCKED, IGNORED, HANDLED };


static void handler(int sig)
{
	(void) sig;
}

static void child_abort(int use_payload, enum mode mode)
{
	if (mode == BLOCKED) {
		sigset_t s;
		sigemptyset(&s);
		sigaddset(&s, SIGABRT);
		sigprocmask(SIG_BLOCK, &s, NULL);
	} else if (mode == IGNORED) {
		signal(SIGABRT, SIG_IGN);
	} else if (mode == HANDLED) {
		signal(SIGABRT, handler);
	}
	if (use_payload) {
		char payload[4] = "abrt";
		abort_with_payload(OS_REASON_TEST, 1, payload, sizeof(payload), "test abort", 0);
	} else {
		abort_with_reason(OS_REASON_TEST, 1, "test abort", 0);
	}
	_exit(99); // must not return
}

static pid_t spawn_bystander(void)
{
	pid_t p = fork();
	if (p == 0) {
		for (;;)
			pause();
	}
	return p;
}

static void run_case(const char *name, int use_payload, enum mode mode, int expected_signal)
{
	pid_t bystander = spawn_bystander();
	pid_t child = fork();
	if (child == 0) {
		child_abort(use_payload, mode);
	}

	int status = 0;
	pid_t r = waitpid(child, &status, 0);
	CHECK(r == child, "%s: waitpid returned %d", name, (int) r);
	CHECK(WIFSIGNALED(status) && WTERMSIG(status) == expected_signal,
	      "%s: child status 0x%x, expected termination by signal %d", name, status, expected_signal);

	int bs = 0;
	pid_t br = waitpid(bystander, &bs, WNOHANG);
	CHECK(br == 0, "%s: bystander in the process group did not survive (waitpid %d, status 0x%x)",
	      name, (int) br, bs);
	kill(bystander, SIGKILL);
	waitpid(bystander, &bs, 0);
	printf("%s: done\n", name);
}

static int exec_path(char *out, uint32_t size)
{
	char raw[1024];
	uint32_t n = sizeof(raw);
	if (_NSGetExecutablePath(raw, &n) != 0)
		return -1;
	if (!realpath(raw, out))
		return -1;
	(void) size;
	return 0;
}

// Writes a copy of this executable whose import "_atoi" is renamed to "_atoj", a name libSystem
// does not export, so dyld fails to bind it when the copy is launched.
static int make_broken_copy(const char *self, char *out_path, size_t out_size)
{
	FILE *f = fopen(self, "rb");
	if (!f)
		return -1;
	fseek(f, 0, SEEK_END);
	long size = ftell(f);
	fseek(f, 0, SEEK_SET);
	char *buf = malloc(size);
	if (!buf || fread(buf, 1, size, f) != (size_t) size) {
		fclose(f);
		return -1;
	}
	fclose(f);

	// the name appears as a NUL-terminated string in the string table and in the bind information
	int patched = 0;
	for (long i = 0; i + 6 <= size; i++) {
		if (memcmp(buf + i, "_atoi", 6) == 0) {
			buf[i + 3] = 'j';
			patched++;
		}
	}
	if (!patched)
		return -1;

	snprintf(out_path, out_size, "/tmp/abort-own-process-XXXXXX");
	int fd = mkstemp(out_path);
	if (fd < 0)
		return -1;
	int ok = write(fd, buf, size) == size && fchmod(fd, 0755) == 0;
	close(fd);
	free(buf);
	return ok ? 0 : -1;
}

static void run_dyld_case(void)
{
	char self[PATH_MAX], broken[PATH_MAX];
	if (exec_path(self, sizeof(self)) != 0 || make_broken_copy(self, broken, sizeof(broken)) != 0) {
		CHECK(0, "dyld: cannot prepare the executable with a missing symbol");
		return;
	}

	// before the pipe exists, so that the bystander does not keep its write end open
	pid_t bystander = spawn_bystander();
	int fds[2];
	CHECK(pipe(fds) == 0, "pipe");
	pid_t shell = fork();
	if (shell == 0) {
		dup2(fds[1], 1);
		dup2(fds[1], 2);
		close(fds[0]);
		close(fds[1]);
		// The shell stays in the process group of this test, as an interactive job shell's
		// children do, and keeps running after the program it started dies.
		execl("/bin/sh", "sh", "-c", "\"$1\"; echo \"shell-status=$?\"", "sh", broken, (char *) NULL);
		_exit(98);
	}
	close(fds[1]);

	char out[8192];
	size_t used = 0;
	ssize_t n;
	while ((n = read(fds[0], out + used, sizeof(out) - 1 - used)) > 0)
		used += n;
	out[used] = 0;
	close(fds[0]);
	unlink(broken);

	int status = 0;
	waitpid(shell, &status, 0);
	CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0,
	      "dyld: shell status 0x%x, expected a normal exit after the program died", status);
	CHECK(strstr(out, "shell-status=134") != NULL,
	      "dyld: the shell did not report status 134 (128 + SIGABRT); output: %s", out);

	int bs = 0;
	pid_t br = waitpid(bystander, &bs, WNOHANG);
	CHECK(br == 0, "dyld: bystander in the process group did not survive");
	kill(bystander, SIGKILL);
	waitpid(bystander, &bs, 0);
	printf("dyld missing symbol: done\n");
}

int main(int argc, char **argv)
{
	(void) argc;
	(void) argv;
	if (!imported_function)
		return 2;

	setvbuf(stdout, NULL, _IOLBF, 0);
	alarm(60);
	run_case("abort_with_reason", 0, PLAIN, SIGABRT);
	run_case("abort_with_payload", 1, PLAIN, SIGABRT);
	run_case("abort_with_payload, SIGABRT blocked", 1, BLOCKED, SIGABRT);
	run_case("abort_with_payload, SIGABRT ignored", 1, IGNORED, SIGKILL);
	run_case("abort_with_payload, SIGABRT handled", 1, HANDLED, SIGKILL);
	run_dyld_case();

	printf(failures ? "FAILED\n" : "PASS\n");
	return failures ? 1 : 0;
}
