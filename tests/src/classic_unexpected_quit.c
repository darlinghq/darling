// Copyright (C) 2026 Lubos Dolezel
//
// A classic program that LaunchServices started and that ends with a fault is reported in an alert, as the classic Mac OS
// reported a program that quit unexpectedly: the launcher stays until the alert is dismissed. Started otherwise, or without
// a window system, the launcher prints its message and ends at once. The programs are made here: a 68k application that
// executes an illegal instruction, one that exits normally, and a PEF container that cannot be prepared. Needs a window
// system.
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <sys/xattr.h>
#include <unistd.h>

#define LAUNCHER "/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp"

extern char **environ;

static int failures;

static void check(int ok, const char *what)
{
	printf("%s %s\n", ok ? "PASS" : "FAIL", what);
	failures += !ok;
}

static void put(uint8_t **p, uint32_t value, int bytes)
{
	while (bytes--)
		*(*p)++ = (uint8_t)(value >> (8 * bytes));
}

// A resource fork (Inside Macintosh volume I, Resource Manager) with 'CODE' 0 and 1: a jump table of one entry, and a
// segment of the instructions given
static size_t application(uint8_t *fork, const uint16_t *code, int words)
{
	uint8_t *p = fork + 256, *map;
	uint32_t second, data_length, map_length = 30 + 8 + 2 * 12;
	int i;

	memset(fork, 0, 1024);
	put(&p, 24, 4);       // 'CODE' 0: above A5, below A5, length and offset of the jump table, its entry
	put(&p, 40, 4);
	put(&p, 256, 4);
	put(&p, 8, 4);
	put(&p, 32, 4);
	put(&p, 0, 2);
	put(&p, 0x3F3C, 2);
	put(&p, 1, 2);
	put(&p, 0xA9F0, 2);
	second = (uint32_t)(p - fork - 256);
	put(&p, 4 + 2 * words, 4);      // 'CODE' 1: its first jump table entry and count of them, then the code
	put(&p, 0, 2);
	put(&p, 1, 2);
	for (i = 0; i < words; i++)
		put(&p, code[i], 2);
	data_length = (uint32_t)(p - fork - 256);
	map = p;
	p = map + 24;
	put(&p, 28, 2);                  // type list
	put(&p, map_length, 2);          // name list
	put(&p, 0, 2);                   // one type
	put(&p, 0x434F4445, 4);          // 'CODE'
	put(&p, 1, 2);                   // two resources
	put(&p, 10, 2);                  // references, from the type list
	for (i = 0; i < 2; i++) {
		put(&p, i, 2);
		put(&p, 0xFFFF, 2);
		put(&p, i == 0 ? 0 : second, 4);
		put(&p, 0, 4);
	}
	p = fork;
	put(&p, 256, 4);
	put(&p, (uint32_t)(map - fork), 4);
	put(&p, data_length, 4);
	put(&p, map_length, 4);
	memcpy(map, fork, 16);
	return (size_t)(map - fork) + map_length;
}

static int make(const char *path, const void *data, size_t data_length, const void *fork, size_t fork_length)
{
	int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0755);
	int ok = fd >= 0 && write(fd, data, data_length) == (ssize_t)data_length;

	if (fd >= 0)
		close(fd);
	return ok && (fork == NULL || setxattr(path, "com.apple.ResourceFork", fork, fork_length, 0, 0) == 0);
}

// Runs the launcher on the program with the environment changed. Returns 1 when it has ended within 'seconds', 0 when it
// is still there, and then ends it. A nonzero 'fault' is a signal the launcher is sent when the program has had time to start.
static int ends(const char *path, const char *job, int display, int seconds, int fault, int *status)
{
	const char *const argv[] = { LAUNCHER, path, NULL };
	char *envp[256], jobvar[256];
	int n = 0, i;
	pid_t pid;

	for (i = 0; environ[i] != NULL && n < 250; i++)
		if (strncmp(environ[i], "XPC_SERVICE_NAME=", 17) != 0 &&
				(display || (strncmp(environ[i], "DISPLAY=", 8) != 0 && strncmp(environ[i], "WAYLAND_DISPLAY=", 16) != 0)))
			envp[n++] = environ[i];
	if (job != NULL) {
		snprintf(jobvar, sizeof jobvar, "XPC_SERVICE_NAME=%s", job);
		envp[n++] = jobvar;
	}
	envp[n] = NULL;
	if (posix_spawn(&pid, LAUNCHER, NULL, NULL, (char *const *)argv, envp) != 0)
		return -1;
	if (fault != 0) {
		sleep(8);
		kill(pid, fault);
	}
	for (i = 0; i < seconds * 10; i++) {
		if (waitpid(pid, status, WNOHANG) == pid)
			return 1;
		usleep(100000);
	}
	kill(pid, SIGKILL);
	waitpid(pid, status, 0);
	return 0;
}

int main(void)
{
	static const uint16_t faulting[] = { 0x4AFC, 0xA9F4 };  // ILLEGAL; _ExitToShell
	static const uint16_t leaving[] = { 0xA9F4 };
	static const uint16_t looping[] = { 0x60FE };              // BRA to itself
	static uint8_t fork[1024];
	const char *job = "application.classic.test.1.2";
	char dir[] = "/tmp/classic_unexpected_quit.XXXXXX", fault[256], clean[256], broken[256], loops[256];
	uint8_t peff[64] = "Joy!peffpwpc";
	int status = 0;
	size_t length;

	setvbuf(stdout, NULL, _IONBF, 0);
	if (mkdtemp(dir) == NULL)
		return 1;
	snprintf(fault, sizeof fault, "%s/faults", dir);
	snprintf(clean, sizeof clean, "%s/leaves", dir);
	snprintf(broken, sizeof broken, "%s/broken", dir);
	snprintf(loops, sizeof loops, "%s/loops", dir);
	length = application(fork, looping, 1);
	check(make(loops, "", 0, fork, length), "a program that runs on");
	length = application(fork, leaving, 1);
	check(make(clean, "", 0, fork, length), "a program that exits");
	length = application(fork, faulting, 2);
	check(make(fault, "", 0, fork, length), "a program that faults");
	check(make(broken, peff, sizeof peff, NULL, 0), "a container that cannot be prepared");

	check(ends(clean, job, 1, 60, 0, &status) == 1 && WIFEXITED(status) && WEXITSTATUS(status) == 0,
		"a normal exit shows no alert");
	check(ends(fault, NULL, 1, 60, 0, &status) == 1 && WIFEXITED(status) && WEXITSTATUS(status) != 0,
		"a fault of a program started without LaunchServices shows no alert");
	check(ends(fault, job, 0, 60, 0, &status) == 1, "no alert without a window system");
	check(ends(fault, job, 1, 15, 0, &status) == 0, "a fault of a program that LaunchServices started is shown");
	check(ends(broken, job, 1, 15, 0, &status) == 0, "so is a program that cannot be run");
	check(ends(broken, NULL, 1, 60, 0, &status) == 1, "and not when it was started otherwise");
	check(ends(loops, job, 1, 15, SIGSEGV, &status) == 0, "so is one that a fault signal ends");
	check(ends(loops, NULL, 1, 30, SIGSEGV, &status) == 1 && WIFSIGNALED(status), "which otherwise ends at once");

	unlink(loops);
	unlink(fault);
	unlink(clean);
	unlink(broken);
	rmdir(dir);
	return failures != 0;
}
