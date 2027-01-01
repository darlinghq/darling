// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
//
// A signal sent to a thread that sleeps in the kernel runs its handler while the thread is still waiting, with and
// without SA_RESTART (sigaction(2)): on a mutex, a semaphore, a dispatch group, and in read(2) from an empty pipe.
// The wait then goes on; read(2) goes on with SA_RESTART and fails with EINTR without it.

#include <dispatch/dispatch.h>
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

enum { MUTEX, SEMAPHORE, GROUP, PIPE, KINDS };
static const char *const names[KINDS] = { "mutex", "semaphore", "dispatch group", "pipe" };

static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static dispatch_semaphore_t semaphore;
static dispatch_group_t group;
static int pipe_ends[2];
static atomic_int handled, finished, read_errno;
static ssize_t read_result;

static void handler(int signum)
{
	(void) signum;
	atomic_fetch_add(&handled, 1);
}

static void *waiter(void *argument)
{
	char byte;

	switch ((int)(long) argument) {
	case MUTEX:
		pthread_mutex_lock(&mutex);
		pthread_mutex_unlock(&mutex);
		break;
	case SEMAPHORE:
		dispatch_semaphore_wait(semaphore, DISPATCH_TIME_FOREVER);
		break;
	case GROUP:
		dispatch_group_wait(group, DISPATCH_TIME_FOREVER);
		break;
	case PIPE:
		read_result = read(pipe_ends[0], &byte, 1);
		atomic_store(&read_errno, read_result < 0 ? errno : 0);
		break;
	}
	atomic_store(&finished, 1);
	return NULL;
}

// Waits up to ten seconds for *value to reach wanted.
static int reaches(atomic_int *value, int wanted)
{
	for (int i = 0; i < 1000 && atomic_load(value) < wanted; i++)
		usleep(10000);
	return atomic_load(value) >= wanted;
}

static int check(int kind, int flags)
{
	const int ends = kind == PIPE && !(flags & SA_RESTART); // the signal ends this wait
	struct sigaction action;
	pthread_t thread;
	int failures = 0;

	memset(&action, 0, sizeof action);
	action.sa_handler = handler;
	action.sa_flags = flags;
	sigaction(SIGPROF, &action, NULL);
	atomic_store(&handled, 0);
	atomic_store(&finished, 0);
	pthread_mutex_lock(&mutex);
	dispatch_group_enter(group);
	pthread_create(&thread, NULL, waiter, (void *)(long) kind);
	usleep(100000);

	for (int n = 1; n <= (ends ? 1 : 2); n++) {
		pthread_kill(thread, SIGPROF);
		if (!reaches(&handled, n)) {
			printf("FAIL: %s, flags %#x: handler %d did not run during the wait\n", names[kind], flags, n);
			failures++;
			break;
		}
	}
	usleep(50000);
	if (atomic_load(&finished) != ends) {
		printf("FAIL: %s, flags %#x: the wait %s\n", names[kind], flags, ends ? "goes on" : "ended");
		failures++;
	}

	pthread_mutex_unlock(&mutex);
	dispatch_semaphore_signal(semaphore);
	dispatch_group_leave(group);
	if (!ends)
		write(pipe_ends[1], "x", 1);
	pthread_join(thread, NULL);
	if (kind == PIPE && (ends ? read_result != -1 || atomic_load(&read_errno) != EINTR : read_result != 1)) {
		printf("FAIL: pipe, flags %#x: read returned %zd, errno %d\n", flags, read_result, atomic_load(&read_errno));
		failures++;
	}
	// Take back what the waits of the other kinds did not use.
	while (dispatch_semaphore_wait(semaphore, DISPATCH_TIME_NOW) == 0)
		;
	if (kind != PIPE) {
		char byte;
		read(pipe_ends[0], &byte, 1);
	}
	return failures;
}

int main(void)
{
	int failures = 0;

	alarm(100);
	semaphore = dispatch_semaphore_create(0);
	group = dispatch_group_create();
	pipe(pipe_ends);
	for (int kind = 0; kind < KINDS; kind++) {
		failures += check(kind, SA_RESTART);
		failures += check(kind, 0);
	}
	if (!failures)
		puts("PASS");
	return failures != 0;
}
