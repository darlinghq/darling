// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
//
// POSIX named semaphores, from the manual pages of sem_open(2), sem_wait(2), sem_post(2), sem_close(2) and
// sem_unlink(2): creation, the errors of an existing and a missing name, counting, a wait ended by another thread and
// by another process, and a wait that a signal interrupts.

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static int failures;
static sem_t *semaphore;
static atomic_int handled, result, error;

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			printf("FAIL: line %d: %s (errno %d)\n", __LINE__, #condition, errno); \
			failures++; \
		} \
	} while (0)

static void handler(int signum)
{
	int saved = errno;

	(void) signum;
	// A failing call here must not change what the interrupted sem_wait() reports.
	CHECK(sem_trywait(semaphore) == -1 && errno == EAGAIN);
	errno = saved;
	atomic_store(&handled, 1);
}

static void *waiter(void *argument)
{
	(void) argument;
	atomic_store(&result, sem_wait(semaphore));
	atomic_store(&error, errno);
	return NULL;
}

int main(void)
{
	char name[32];
	struct sigaction action;
	pthread_t thread;
	sem_t *second;
	int status;
	pid_t child;

	alarm(60);
	snprintf(name, sizeof name, "/darling-sem-%d", getpid());
	CHECK(sem_open(name, 0) == SEM_FAILED && errno == ENOENT);
	semaphore = sem_open(name, O_CREAT | O_EXCL, 0600, 1);
	CHECK(semaphore != SEM_FAILED);
	if (semaphore == SEM_FAILED)
		return 1;
	CHECK(sem_open(name, O_CREAT | O_EXCL, 0600, 1) == SEM_FAILED && errno == EEXIST);

	// The initial value is 1.
	CHECK(sem_wait(semaphore) == 0);
	CHECK(sem_trywait(semaphore) == -1 && errno == EAGAIN);
	CHECK(sem_post(semaphore) == 0);
	CHECK(sem_trywait(semaphore) == 0);

	// The name refers to the same semaphore.
	second = sem_open(name, 0);
	CHECK(second != SEM_FAILED);
	if (second != SEM_FAILED) {
		CHECK(sem_post(second) == 0);
		CHECK(sem_trywait(semaphore) == 0);
		CHECK(sem_close(second) == 0);
	}

	// Another thread ends a wait.
	atomic_store(&result, -2);
	pthread_create(&thread, NULL, waiter, NULL);
	usleep(100000);
	CHECK(atomic_load(&result) == -2);
	CHECK(sem_post(semaphore) == 0);
	pthread_join(thread, NULL);
	CHECK(atomic_load(&result) == 0);

	// Another process ends a wait.
	child = fork();
	if (child == 0) {
		usleep(100000);
		_exit(sem_post(semaphore) == 0 ? 0 : 1);
	}
	CHECK(child > 0);
	CHECK(sem_wait(semaphore) == 0);
	CHECK(waitpid(child, &status, 0) == child && status == 0);

	// A signal whose handler does not ask to restart system calls interrupts a wait.
	memset(&action, 0, sizeof action);
	action.sa_handler = handler;
	sigaction(SIGUSR1, &action, NULL);
	atomic_store(&result, -2);
	pthread_create(&thread, NULL, waiter, NULL);
	usleep(100000);
	pthread_kill(thread, SIGUSR1);
	pthread_join(thread, NULL);
	CHECK(atomic_load(&handled) == 1);
	CHECK(atomic_load(&result) == -1 && atomic_load(&error) == EINTR);

	CHECK(sem_unlink(name) == 0);
	CHECK(sem_unlink(name) == -1 && errno == ENOENT);
	CHECK(sem_post(semaphore) == 0);
	CHECK(sem_trywait(semaphore) == 0);
	CHECK(sem_close(semaphore) == 0);
	if (!failures)
		puts("PASS");
	return failures != 0;
}
