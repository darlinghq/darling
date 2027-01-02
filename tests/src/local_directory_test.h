// Copyright (C) 2027 Lubos Dolezel
//
// Shared by the tests of the local directory node. They create accounts, which needs root, and delete them again:
// meant for a Darling prefix.
#include <mach-o/dyld.h>
#include <limits.h>
#include <stdarg.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// The programs for both architectures, and those of the other tests, run at the same time: each has its own accounts,
// with up to ten numbers from the base on.
#define ARCH_NAME (sizeof(void*) == 8 ? "64" : "32")
#define ARCH_ID(base) ((base) + (sizeof(void*) == 8 ? 0 : 10))

static void on_alarm(int sig)
{
	(void) sig;
	printf("FAIL: timed out\n");
	fflush(stdout);
	_exit(2);
}

static inline int finish(void)
{
	if (g_failures)
		printf("FAIL: %d check(s) failed\n", g_failures);
	else
		printf("PASS\n");
	fflush(stdout);
	return g_failures ? 1 : 0;
}

// Path of this program
static inline const char* self(void)
{
	static char path[PATH_MAX];
	uint32_t size = sizeof(path);
	return _NSGetExecutablePath(path, &size) == 0 ? path : "";
}

// Continues in this program as root, with "root" as its argument; returns only on failure
static inline int restart_as_root(void)
{
	fflush(stdout);
	execl("/usr/bin/sudo", "sudo", self(), "root", (char*) NULL);
	perror("sudo");
	return 1;
}

// Runs a shell command. Returns its exit status; what it printed, errors included, is in output.
static char output[65536];

static inline int run(const char* format, ...)
{
	char command[2048];
	va_list args;
	size_t used = 0, n;

	va_start(args, format);
	vsnprintf(command, sizeof(command) - 8, format, args);
	va_end(args);
	strlcat(command, " 2>&1", sizeof(command));

	FILE* f = popen(command, "r");
	if (f == NULL)
		return -1;
	while (used < sizeof(output) - 1 && (n = fread(output + used, 1, sizeof(output) - 1 - used, f)) > 0)
		used += n;
	output[used] = '\0';
	int status = pclose(f);
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

// CHECK for a command: its status and, unless NULL, exactly what it prints
#define CHECK_RUN(status, text, ...) do { \
	int ran_ = run(__VA_ARGS__); \
	const char* text_ = (text); \
	if (ran_ != (status) || (text_ != NULL && strcmp(output, text_) != 0)) { \
		printf("FAIL %d: status %d, output \"%s\"\n", __LINE__, ran_, output); \
		g_failures++; \
	} \
} while (0)
