// Copyright (C) 2026 Darling Developers
//
// Several threads wait on one condition variable with one mutex while other threads broadcast on it: the
// shape of a work queue with a worker that waits for jobs and clients that wait for the queue to drain
// (the callback queue of an AudioQueue is one).
//
// Every pthread_cond_wait must return 0. A waiter or a signaller that brings the condition variable's
// counts level clears its record of the mutex it is used with, and a thread that entered the wait at that
// moment used to read that record twice (libpthread built without optimization), take the clear for a
// different mutex and return EINVAL. std::condition_variable then throws std::system_error ("condition_variable
// wait failed: Invalid argument") and the process terminates.
//
// The program counts the waits that were entered and fails if there were fewer than a thousandth of the
// rounds: a run in which the waiters never block would pass without testing anything. The failure rates
// measured for this test (a few to a few dozen EINVAL per 1,000,000 rounds, every run) are for a Debug
// libpthread; with optimization the compiler will most likely merge the two reads and nothing fails.
//
// Usage: psynch_cond_wait_shared [rounds=1000000 [drainers=2]]
// Exits 0 if every wait returned 0 and enough of them entered, 1 otherwise.
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cond = PTHREAD_COND_INITIALIZER;
static int jobs;
static int busy;
static int quit;
static atomic_long failures;
static atomic_long waits;
static atomic_long first_error;
static long rounds;

// pthread_cond_wait, counted: it is called only when the predicate says to sleep.
static int counted_wait(void)
{
	atomic_fetch_add(&waits, 1);
	return pthread_cond_wait(&cond, &lock);
}

static void note(int rc)
{
	if (atomic_fetch_add(&failures, 1) == 0)
		atomic_store(&first_error, rc);
}

// The queue's own thread: takes a job, runs it, tells everyone.
static void* worker(void* arg)
{
	(void) arg;
	for (;;)
	{
		pthread_mutex_lock(&lock);
		while (!jobs && !quit)
		{
			int rc = counted_wait();
			if (rc)
				note(rc);
		}
		if (!jobs)
		{
			pthread_mutex_unlock(&lock);
			return NULL;
		}
		jobs--;
		busy = 1;
		pthread_mutex_unlock(&lock);

		pthread_mutex_lock(&lock);
		busy = 0;
		pthread_mutex_unlock(&lock);
		pthread_cond_broadcast(&cond);
	}
}

// A render thread handing buffers back: queue a job, wake the waiters.
static void* poster(void* arg)
{
	(void) arg;
	for (long i = 0; i < rounds; i++)
	{
		pthread_mutex_lock(&lock);
		jobs++;
		pthread_mutex_unlock(&lock);
		pthread_cond_broadcast(&cond);
	}
	return NULL;
}

// A client waiting for the queue to be idle.
static void* drainer(void* arg)
{
	(void) arg;
	for (long i = 0; i < rounds; i++)
	{
		pthread_mutex_lock(&lock);
		while (jobs || busy)
		{
			int rc = counted_wait();
			if (rc)
				note(rc);
		}
		pthread_mutex_unlock(&lock);
	}
	return NULL;
}

static void on_alarm(int sig)
{
	(void) sig;
	static const char message[] = "FAIL: timed out after 240 s (a wakeup was lost, or the guest is very slow)\n";
	write(1, message, sizeof(message) - 1);
	_exit(2);
}

int main(int argc, char** argv)
{
	rounds = argc > 1 ? atol(argv[1]) : 1000000;
	int drainers = argc > 2 ? atoi(argv[2]) : 2;
	if (drainers < 1 || drainers > 8 || rounds < 1)
	{
		printf("usage: psynch_cond_wait_shared [rounds [drainers 1-8]]\n");
		return 1;
	}
	signal(SIGALRM, on_alarm);
	alarm(240);

	pthread_t thread_worker, thread_poster, thread_drainers[8];
	pthread_create(&thread_worker, NULL, worker, NULL);
	pthread_create(&thread_poster, NULL, poster, NULL);
	for (int i = 0; i < drainers; i++)
		pthread_create(&thread_drainers[i], NULL, drainer, NULL);
	pthread_join(thread_poster, NULL);
	for (int i = 0; i < drainers; i++)
		pthread_join(thread_drainers[i], NULL);
	pthread_mutex_lock(&lock);
	quit = 1;
	pthread_mutex_unlock(&lock);
	pthread_cond_broadcast(&cond);
	pthread_join(thread_worker, NULL);

	long failed = atomic_load(&failures);
	long entered = atomic_load(&waits);
	if (failed)
	{
		printf("FAIL: %ld of %ld pthread_cond_wait call(s) failed, the first with %d (%s)\n", failed, entered,
			(int) atomic_load(&first_error), strerror((int) atomic_load(&first_error)));
		return 1;
	}
	if (entered < rounds / 1000)
	{
		printf("FAIL: only %ld pthread_cond_wait call(s) in %ld rounds: the waiters did not block, nothing was tested\n",
			entered, rounds);
		return 1;
	}
	printf("PASS: %ld broadcasts, %d drainers, %ld waits, 0 EINVAL, every wait returned 0\n", rounds, drainers, entered);
	return 0;
}
