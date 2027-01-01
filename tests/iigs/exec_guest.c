// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Guest program of check_exec.py: exec_guest <execve|spawn|file> <path> [argument...]. execve and spawn start the file and print "errno <n>", or
// "status <n>" when it has ended. file prints whether LaunchServices takes the file for an application, as "application <0|1>".

#include <CoreServices/CoreServices.h>
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

int main(int argc, char **argv)
{
	pid_t child;
	int status, error = 0;
	if (argc < 3)
		return 64;
	if (!strcmp(argv[1], "file")) {
		for (int i = 2; i < argc; ++i) {
			LSItemInfoRecord info = {0};
			CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)argv[i], (CFIndex)strlen(argv[i]), false);
			if (!url || LSCopyItemInfoForURL(url, kLSRequestBasicFlagsOnly, &info))
				return 1;
			CFRelease(url);
			printf("application %d\n", (info.flags & kLSItemInfoIsApplication) != 0);
		}
		return 0;
	}
	if (!strcmp(argv[1], "spawn")) {
		error = posix_spawn(&child, argv[2], NULL, NULL, argv + 2, environ);
	} else {
		/* A pipe that an execve that works closes tells the error. */
		int ends[2];
		if (pipe(ends) || fcntl(ends[1], F_SETFD, FD_CLOEXEC) || (child = fork()) < 0)
			return 1;
		if (!child) {
			execve(argv[2], argv + 2, environ);
			error = errno;
			write(ends[1], &error, sizeof(error));
			_exit(127);
		}
		close(ends[1]);
		if (read(ends[0], &error, sizeof(error)) == sizeof(error))
			waitpid(child, &status, 0);
	}
	if (error)
		printf("errno %d\n", error);
	else if (waitpid(child, &status, 0) == child)
		printf("status %d\n", WIFEXITED(status) ? WEXITSTATUS(status) : -1);
	return 0;
}
