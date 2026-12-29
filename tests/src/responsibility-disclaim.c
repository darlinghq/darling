/*
 Copyright (C) 2026 Darling contributors

 Guest test: responsibility_spawnattrs_setdisclaim() makes the program started with the attributes its own responsible
 process, and the responsible process of what it starts.
 Contract: the declarations and the use in open-source clients of libquarantine; observed on macOS 26.7.3, where every
 check passes (run the program unchanged).
 Build: guest-cc.sh -o t responsibility-disclaim.c (libquarantine is part of libSystem)
 Prints ok/FAIL lines; the exit status is the number of failures.
*/
#include <errno.h>
#include <mach-o/dyld.h>
#include <signal.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
extern int responsibility_get_pid_responsible_for_pid(int pid);
extern int responsibility_spawnattrs_setdisclaim(void *attrs, int disclaim);

enum { OWN = 1, PARENT = 2, OTHER = 3 };

static char self[4096];
static int failures;

static void check(const char *what, int got, int want)
{
	printf("%s: %s (%d)\n", got == want ? "ok" : "FAIL", what, got);
	failures += got != want;
}

/* starts this program in @p mode; @p first and @p second are values for setdisclaim, or -1 */
static int start(const char *program, const char *mode, short flags, int first, int second, pid_t *pid)
{
	posix_spawnattr_t attrs;
	char *argv[] = { self, (char *)mode, NULL };

	posix_spawnattr_init(&attrs);
	posix_spawnattr_setflags(&attrs, flags);
	if (first >= 0 && responsibility_spawnattrs_setdisclaim(&attrs, first) != 0)
		return -1;
	if (second >= 0 && responsibility_spawnattrs_setdisclaim(&attrs, second) != 0)
		return -1;
	int error = posix_spawn(pid, program, NULL, &attrs, argv, environ);
	posix_spawnattr_destroy(&attrs);
	return error;
}

static int result(const char *mode, int first, int second)
{
	pid_t pid;
	int status;

	if (start(self, mode, 0, first, second, &pid) != 0 || waitpid(pid, &status, 0) != pid || !WIFEXITED(status))
		return -1;
	return WEXITSTATUS(status);
}

int main(int argc, char **argv)
{
	uint32_t size = sizeof(self);
	const char *mode = argc > 1 ? argv[1] : "";

	alarm(30);
	_NSGetExecutablePath(self, &size);
	if (strcmp(mode, "who") == 0) {
		int responsible = responsibility_get_pid_responsible_for_pid(getpid());
		return responsible == getpid() ? OWN : responsible == getppid() ? PARENT : OTHER;
	}
	if (strcmp(mode, "child") == 0) /* the responsible process of a child of this one */
		return result("who", -1, -1);
	if (strcmp(mode, "replace") == 0)
		return start(self, "child", POSIX_SPAWN_SETEXEC, 1, -1, NULL);
	if (strcmp(mode, "replace-normally") == 0)
		return start(self, "child", POSIX_SPAWN_SETEXEC, -1, -1, NULL);
	if (strcmp(mode, "replace-fails") == 0) {
		if (start("/nonexistent", "child", POSIX_SPAWN_SETEXEC, 1, -1, NULL) != ENOENT)
			return 100;
		return result("who", -1, -1);
	}

	check("a disclaimed child is its own responsible process", result("who", 1, -1), OWN);
	check("a value other than 1 disclaims too", result("child", 7, -1), PARENT);
	check("a child of a disclaimed child has that as its responsible process", result("child", 1, -1), PARENT);
	check("a child of a normal child does not", result("child", -1, -1) == PARENT, 0);
	check("nor with 0", result("child", 0, -1) == PARENT, 0);
	check("nor with 1 and then 0", result("child", 1, 0) == PARENT, 0);
	check("a process that replaces itself, disclaimed", result("replace", -1, -1), PARENT);
	check("a disclaimed child that replaces itself normally", result("replace-normally", 1, -1), PARENT);
	check("a replacement that fails changes nothing", result("replace-fails", -1, -1) == PARENT, 0);

	pid_t pid;
	int status;
	check("a disclaimed child, before it runs: spawn", start(self, "who", POSIX_SPAWN_START_SUSPENDED, 1, -1, &pid), 0);
	check("a disclaimed child, before it runs", responsibility_get_pid_responsible_for_pid(pid) == pid, 1);
	kill(pid, SIGCONT);
	waitpid(pid, &status, 0);

	posix_spawnattr_t none = NULL;
	check("no attributes", responsibility_spawnattrs_setdisclaim(NULL, 1), EINVAL);
	check("attributes that were not initialised", responsibility_spawnattrs_setdisclaim(&none, 1), EINVAL);
	return failures;
}
