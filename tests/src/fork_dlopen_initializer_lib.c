/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Library of fork_dlopen_initializer.c. Its initializer either forks, or reports
 * on the pipe that the program names that it runs, and then stays in it.
 */
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

__attribute__((constructor))
static void slow_initializer(void)
{
	const char* fd = getenv("FORK_DLOPEN_FD");

	if (fd != NULL)
	{
		write(atoi(fd), "i", 1);
		sleep(2);
		return;
	}
	if (getenv("FORK_DLOPEN_IN_INITIALIZER") != NULL)
	{
		pid_t pid = fork();
		int status;

		if (pid > 0 && (waitpid(pid, &status, 0) != pid || status != 0))
			_exit(1);
	}
}
