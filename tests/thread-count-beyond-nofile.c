/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// The number of threads a process can have is not bounded by its descriptor
// limit: a Darwin thread holds no file descriptor. The process lowers its
// RLIMIT_NOFILE to 256 (the macOS default soft limit), checks that the lowered
// limit still applies to its own descriptors, then creates more threads than
// that limit many times over and keeps them all alive. The limit and the
// numbers of the lowest free descriptors must not change while they run.
// A forked child that closes every descriptor up to the limit, and one that
// calls closefrom-style loops past it, must still be able to create threads
// and use Mach calls.
//
// Usage: thread-count-beyond-nofile [threads] (default 4000; macOS 10.14
// allows 2048 per process, kern.num_taskthreads, so pass at most that there)

#include <errno.h>
#include <fcntl.h>
#include <mach/mach.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

static semaphore_t release_sem;
static volatile int started;

static void* parked(void* arg)
{
	__atomic_fetch_add(&started, 1, __ATOMIC_RELAXED);
	semaphore_wait(release_sem);
	return arg;
}

static void* nop(void* arg)
{
	return arg;
}

static double now_ms(void)
{
	struct timeval tv;
	gettimeofday(&tv, NULL);
	return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

static int lowest_free_fd(void)
{
	int fd = dup(0);
	if (fd >= 0)
		close(fd);
	return fd;
}

// creates and joins a few threads and makes a Mach call; returns 0 on success
static int threads_and_mach_work(void)
{
	for (int i = 0; i < 8; i++) {
		pthread_t t;
		if (pthread_create(&t, NULL, nop, NULL) != 0)
			return 1;
		if (pthread_join(t, NULL) != 0)
			return 2;
	}
	mach_port_t port = MACH_PORT_NULL;
	if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port) != KERN_SUCCESS)
		return 3;
	if (mach_port_destroy(mach_task_self(), port) != KERN_SUCCESS)
		return 4;
	return 0;
}

// fork a child that closes descriptors 0..`upto`-1 (ignoring errors), then works
static int close_all_child(int upto)
{
	pid_t pid = fork();
	if (pid < 0)
		return -1;
	if (pid == 0) {
		for (int fd = 0; fd < upto; fd++)
			close(fd);
		_exit(threads_and_mach_work());
	}
	int status;
	if (waitpid(pid, &status, 0) != pid)
		return -1;
	return WIFEXITED(status) ? WEXITSTATUS(status) : 100 + (WIFSIGNALED(status) ? WTERMSIG(status) : 0);
}

int main(int argc, char** argv)
{
	long count = argc > 1 ? atol(argv[1]) : 4000;
	int failures = 0;

	struct rlimit lim;
	if (getrlimit(RLIMIT_NOFILE, &lim) != 0) {
		perror("getrlimit");
		return 1;
	}
	lim.rlim_cur = 256;
	if (setrlimit(RLIMIT_NOFILE, &lim) != 0) {
		perror("setrlimit");
		return 1;
	}

	// the lowered limit applies to the process's own descriptors
	if (fcntl(0, F_DUPFD, 256) != -1 || errno != EINVAL) {
		printf("FAIL: F_DUPFD at the soft limit: errno %d, expected EINVAL\n", errno);
		failures++;
	}

	int free_before = lowest_free_fd();
	semaphore_create(mach_task_self(), &release_sem, SYNC_POLICY_FIFO, 0);

	pthread_attr_t attr;
	pthread_attr_init(&attr);
	pthread_attr_setstacksize(&attr, 64 * 1024);

	pthread_t* threads = calloc(count, sizeof(pthread_t));
	long created = 0;
	double t0 = now_ms(), tlast = t0;
	for (; created < count; created++) {
		int err = pthread_create(&threads[created], &attr, parked, NULL);
		if (err != 0) {
			printf("FAIL: pthread_create of thread %ld: %d\n", created + 1, err);
			failures++;
			break;
		}
		if ((created + 1) % 1000 == 0) {
			double t = now_ms();
			printf("%ld threads, last 1000 at %.3f ms each\n", created + 1, (t - tlast) / 1000);
			tlast = t;
		}
	}
	while (__atomic_load_n(&started, __ATOMIC_RELAXED) < created)
		usleep(1000);

	// with every thread alive
	struct rlimit now;
	if (getrlimit(RLIMIT_NOFILE, &now) != 0 || now.rlim_cur != 256 || now.rlim_max != lim.rlim_max) {
		printf("FAIL: RLIMIT_NOFILE changed to %llu/%llu\n", (unsigned long long)now.rlim_cur,
			(unsigned long long)now.rlim_max);
		failures++;
	}
	int free_during = lowest_free_fd();
	if (free_during != free_before) {
		printf("FAIL: lowest free descriptor %d with the threads alive, %d before\n", free_during, free_before);
		failures++;
	}
	int rc = threads_and_mach_work();
	if (rc != 0) {
		printf("FAIL: thread/Mach work with %ld threads alive: step %d\n", created, rc);
		failures++;
	}
	rc = close_all_child(256);
	if (rc != 0) {
		printf("FAIL: child closing descriptors below the limit: %d\n", rc);
		failures++;
	}
	rc = close_all_child(65536);
	if (rc != 0) {
		printf("FAIL: child closing descriptors up to 65536: %d\n", rc);
		failures++;
	}

	for (long i = 0; i < created; i++)
		semaphore_signal(release_sem);
	for (long i = 0; i < created; i++)
		pthread_join(threads[i], NULL);

	printf("%s: %ld threads alive at once with RLIMIT_NOFILE 256 (%.1f ms to create), %d failures\n",
		failures ? "FAIL" : "PASS", created, tlast - t0, failures);
	return failures ? 1 : 0;
}
