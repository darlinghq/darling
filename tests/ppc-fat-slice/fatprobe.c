// Copyright (C) 2026 Lubos Dolezel
//
// A program for choosing a slice of a universal binary. It is built once per architecture and joined into one
// universal file (build.sh). Without arguments it prints the architecture of the slice that runs. With arguments it
// starts a program (the same file again) in one of the ways Mac OS X lets a caller choose the slice, so that one
// test file checks each of them.
//
//   fatprobe                         prints "arch=<name>"
//   fatprobe spawn <path> <list>     posix_spawn <path> with the binary preferences <list> (architecture names
//                                    separated by commas; "any" is CPU_TYPE_ANY; "-" sets none), prints
//                                    "spawn=<error number>" and, if it started, the child's exit status
//   fatprobe log <file>              writes "arch=<name>" to <file> (for programs that have no usable standard output)
//   fatprobe exec <path>             execv <path>
//   fatprobe forkexec <path>         fork, execv <path> in the child, wait
//   fatprobe affinity <name> <path>  sets sysctl.proc_exec_affinity to the architecture, then as forkexec
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <spawn.h>
#include <sys/wait.h>
#include <sys/sysctl.h>
#include <mach/machine.h>

extern char** environ;

#ifndef CPU_TYPE_ANY
#define CPU_TYPE_ANY ((cpu_type_t) -1)
#endif

static const struct { const char* name; cpu_type_t type; } names[] = {
	{"i386", CPU_TYPE_I386},
	{"x86_64", CPU_TYPE_X86_64},
	{"ppc", CPU_TYPE_POWERPC},
	{"ppc64", CPU_TYPE_POWERPC64},
	{"any", CPU_TYPE_ANY},
};

static const char* self_arch(void)
{
#if defined(__i386__)
	return "i386";
#elif defined(__x86_64__)
	return "x86_64";
#elif defined(__ppc__)
	return "ppc";
#else
	return "unknown";
#endif
}

static int parse(const char* list, cpu_type_t* out, int max)
{
	char buf[128];
	int n = 0;

	if (strcmp(list, "-") == 0)
		return 0;
	strncpy(buf, list, sizeof(buf) - 1);
	buf[sizeof(buf) - 1] = '\0';
	for (char* tok = strtok(buf, ","); tok != NULL && n < max; tok = strtok(NULL, ",")) {
		int found = 0;

		for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
			if (strcmp(tok, names[i].name) == 0) {
				out[n++] = names[i].type;
				found = 1;
			}
		}
		if (!found) {
			fprintf(stderr, "unknown architecture %s\n", tok);
			exit(2);
		}
	}
	return n;
}

static int report_status(pid_t pid)
{
	int status = 0;

	if (waitpid(pid, &status, 0) < 0) {
		printf("wait=%d\n", errno);
		return 1;
	}
	if (WIFEXITED(status))
		printf("status=exit %d\n", WEXITSTATUS(status));
	else
		printf("status=signal %d\n", WTERMSIG(status));
	return 0;
}

static int set_affinity(const char* name)
{
	cpu_type_t type[1], old = 0;
	size_t size = sizeof(old);

	if (parse(name, type, 1) != 1)
		return -1;
	if (sysctlbyname("sysctl.proc_exec_affinity", &old, &size, type, sizeof(type[0])) == -1) {
		printf("affinity=error %d\n", errno);
		return -1;
	}
	printf("affinity=ok\n");
	return 0;
}

int main(int argc, char** argv)
{
	char* args[2];
	cpu_type_t prefs[4];
	posix_spawnattr_t attr;
	pid_t pid;
	int n, rc;

	setvbuf(stdout, NULL, _IOLBF, 0);
	if (argc < 2) {
		printf("arch=%s\n", self_arch());
		return 0;
	}
	if (strcmp(argv[1], "spawn") == 0 && argc == 4) {
		size_t used = 0;

		n = parse(argv[3], prefs, 4);
		posix_spawnattr_init(&attr);
		if (n > 0) {
			rc = posix_spawnattr_setbinpref_np(&attr, (size_t) n, prefs, &used);
			if (rc != 0 || used != (size_t) n) {
				printf("setbinpref=%d used=%zu\n", rc, used);
				return 1;
			}
		}
		args[0] = argv[2];
		args[1] = NULL;
		rc = posix_spawn(&pid, argv[2], NULL, &attr, args, environ);
		printf("spawn=%d\n", rc);
		return rc != 0 ? 0 : report_status(pid);
	}
	if (strcmp(argv[1], "log") == 0 && argc == 3) {
		FILE* f = fopen(argv[2], "w");

		if (f == NULL)
			return 1;
		fprintf(f, "arch=%s\n", self_arch());
		return fclose(f) != 0;
	}
	if (strcmp(argv[1], "exec") == 0 && argc == 3) {
		args[0] = argv[2];
		args[1] = NULL;
		execv(argv[2], args);
		printf("exec=%d\n", errno);
		return 1;
	}
	if ((strcmp(argv[1], "forkexec") == 0 && argc == 3) || (strcmp(argv[1], "affinity") == 0 && argc == 4)) {
		const char* path = argv[argc - 1];

		if (strcmp(argv[1], "affinity") == 0 && set_affinity(argv[2]) != 0)
			return 1;
		pid = fork();
		if (pid == 0) {
			args[0] = (char*) path;
			args[1] = NULL;
			execv(path, args);
			printf("exec=%d\n", errno);
			_exit(1);
		}
		return report_status(pid);
	}
	fprintf(stderr, "usage: see the header of fatprobe.c\n");
	return 2;
}
