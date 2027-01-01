/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * fork() while another thread is inside a library initializer that dlopen() runs:
 * the child, which does not have that thread, must still be able to dlopen() the
 * library. Also fork() from an initializer, after which parent and child both
 * return from dlopen().
 */
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#define LIBRARY "@executable_path/libfork_dlopen_initializer_lib.dylib"

static void* load(void* arg)
{
	(void) arg;
	return dlopen(LIBRARY, RTLD_NOW);
}

static int passed(pid_t pid)
{
	int status;

	return pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

int main(void)
{
	int fds[2];
	char number[16], byte;
	pthread_t thread;
	void* handle = NULL;
	pid_t pid;

	alarm(60);

	/* a single-threaded process forks from the initializer */
	pid = fork();
	if (pid == 0)
	{
		alarm(20);
		setenv("FORK_DLOPEN_IN_INITIALIZER", "1", 1);
		_exit(dlopen(LIBRARY, RTLD_NOW) != NULL ? 0 : 1);
	}
	if (!passed(pid))
	{
		printf("FAIL: fork() from an initializer\n");
		return 1;
	}

	if (pipe(fds) != 0)
		return 1;
	snprintf(number, sizeof(number), "%d", fds[1]);
	setenv("FORK_DLOPEN_FD", number, 1);
	if (pthread_create(&thread, NULL, load, NULL) != 0 || read(fds[0], &byte, 1) != 1)
		return 1;

	pid = fork();
	if (pid == 0)
	{
		alarm(20);
		_exit(dlopen(LIBRARY, RTLD_NOW) != NULL ? 0 : 1);
	}
	if (!passed(pid))
	{
		printf("FAIL: dlopen() in the child of a fork() during an initializer\n");
		return 1;
	}

	if (pthread_join(thread, &handle) != 0 || handle == NULL)
	{
		printf("FAIL: dlopen() in the parent\n");
		return 1;
	}
	printf("PASS\n");
	return 0;
}
