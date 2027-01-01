// Copyright (C) 2026 Lê Đình Quốc Hưng (@bobbyshop-vui)
//
// sandbox-exec(1) runs a command in a sandbox: the command gets its own arguments, its exit status comes back, and
// sandbox_check(3) reports it as sandboxed. The program runs itself as that command.
// Contract: the manual page sandbox-exec(1) (options -f, -n, -p and -D) and sandbox_check(), which is 1 for a process
// that has a sandbox when it is asked without an operation.
// Build: guest-cc.sh -o t sandbox_exec_command.c
#include <mach-o/dyld.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
extern int sandbox_check(pid_t pid, const char *operation, int type, ...);

static int failures;

// Runs a program and gives its exit status, or -1 if it did not start or was killed
static int run(char *const argv[])
{
	pid_t pid;
	int status;

	if (posix_spawn(&pid, argv[0], NULL, NULL, argv, environ) != 0 || waitpid(pid, &status, 0) != pid)
		return -1;
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

// Counts and prints a result that differs from the expected one
static void check(int got, int want, const char *what)
{
	if (got != want) {
		failures++;
		printf("FAIL %s: %d instead of %d\n", what, got, want);
	}
}

int main(int argc, char *argv[])
{
	char self[4096];
	unsigned int size = sizeof(self);
	char tool[] = "/usr/bin/sandbox-exec", allow[] = "(version 1)(allow default)";

	// the command: 42 if it has a sandbox and got its option, else 1
	if (argc > 1)
		return strcmp(argv[1], "-child") == 0 && argc == 3 && strcmp(argv[2], "-x") == 0
				&& sandbox_check(getpid(), NULL, 0) == 1 ? 42 : 1;

	if (_NSGetExecutablePath(self, &size) != 0)
		return 1;
	check(run((char *[]){self, "-child", "-x", NULL}), 1, "the command without a sandbox");
	check(run((char *[]){tool, "-p", allow, self, "-child", "-x", NULL}), 42, "-p");
	check(run((char *[]){tool, "-D", "HOME=/tmp", "-p", allow, self, "-child", "-x", NULL}), 42, "-D and -p");
	check(run((char *[]){tool, "-n", "no-network", self, "-child", "-x", NULL}), 42, "-n");
	// exit codes as on macOS 26.7.3: the manual page does not list them
	check(run((char *[]){tool, "-f", "/nonexistent.sb", self, "-child", "-x", NULL}), 65, "-f with a missing file");
	check(run((char *[]){tool, self, NULL}), 64, "no profile");
	check(run((char *[]){tool, "-p", allow, "-p", allow, self, "-child", "-x", NULL}), 64, "two profiles");
	check(run((char *[]){tool, "-D", "=x", "-p", allow, self, "-child", "-x", NULL}), 42, "-D with an empty key");
	check(run((char *[]){tool, "-p", allow, "/nonexistent", NULL}), 71, "a command that is not there");
	printf(failures ? "FAILED\n" : "PASS\n");
	return failures != 0;
}
