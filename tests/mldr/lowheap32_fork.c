/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// fork() of a 32-bit guest while another thread's host heap maps and unmaps memory (emu/emu_lowheap32.h): the heap's
// lock and the guest allocator's must be taken in one order, or the two threads wait for each other.

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>
#include "emu/emu_guest_alloc32.h"
#include "emu/emu_lowheap32.h"

static int g_stop;
static int g_forks;
static pid_t g_churn_tid;

static void* churn(void* arg)
{
	(void)arg;
	__atomic_store_n(&g_churn_tid, (pid_t)syscall(SYS_gettid), __ATOMIC_RELAXED);
	while (!__atomic_load_n(&g_stop, __ATOMIC_RELAXED)) {
		char* volatile p = malloc(1 << 20);
		free(p);
		usleep(20);
	}
	return NULL;
}

// No fork finished within the limit: say who holds the allocator's lock and whether the allocating thread waits for it.
static void hung(int sig)
{
	(void)sig;
	pthread_mutex_t* lock = &emu_guest32_default()->lock;
	const pid_t tid = __atomic_load_n(&g_churn_tid, __ATOMIC_RELAXED);
	char path[64], call[256] = { 0 }, msg[256];
	snprintf(path, sizeof(path), "/proc/self/task/%d/syscall", tid);
	const int fd = open(path, O_RDONLY);
	long nr = -1;
	unsigned long addr = 0;
	if (fd >= 0 && read(fd, call, sizeof(call) - 1) > 0)
		sscanf(call, "%ld %lx", &nr, &addr);
	int n = snprintf(msg, sizeof(msg), "FAIL: hung after %d forks: space lock owner %d, forking thread %d, allocating thread %d %s it\n",
		g_forks, lock->__data.__owner, getpid(), tid,
		nr == SYS_futex && addr == (unsigned long)lock ? "waits for" : "does not wait for");
	if (write(1, msg, n) != n)
		_exit(3);
	_exit(2);
}

static int g_unheld;
// Registered before the heap's fork handlers, so it runs after them: fork() must hold the space lock by then.
static void check_held(void)
{
	pthread_mutex_t* lock = &emu_guest32_default()->lock;
	if (pthread_mutex_trylock(lock) == 0) {
		g_unheld++;
		pthread_mutex_unlock(lock);
	}
}

int main(void)
{
	pthread_atfork(check_held, NULL, NULL);
	signal(SIGALRM, hung);
	emu_lowheap32_enable();
	pthread_t t;
	// the watchdog is for the forking thread
	sigset_t alrm;
	sigemptyset(&alrm);
	sigaddset(&alrm, SIGALRM);
	pthread_sigmask(SIG_BLOCK, &alrm, NULL);
	pthread_create(&t, NULL, churn, NULL);
	pthread_sigmask(SIG_UNBLOCK, &alrm, NULL);
	for (g_forks = 0; g_forks < 1000; g_forks++) {
		alarm(10); // per fork: a deadlock stops the forks; a machine loaded enough to stall one this long fails too
		emu_lowheap32_fork_lock();
		pid_t pid = fork();
		emu_lowheap32_fork_unlock(pid == 0);
		if (pid == 0) {
			alarm(5);
			char* volatile p = malloc(1 << 20);
			_exit(p != NULL ? 0 : 1);
		}
		int status;
		if (pid < 0 || waitpid(pid, &status, 0) != pid || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
			printf("FAIL: fork %d\n", g_forks);
			return 1;
		}
	}
	alarm(10);
	__atomic_store_n(&g_stop, 1, __ATOMIC_RELAXED);
	pthread_join(t, NULL);
	printf("%s: %d forks, %d without the space lock\n", g_unheld ? "FAIL" : "PASS", g_forks, g_unheld);
	return g_unheld != 0;
}
