// CFLAGS: -pthread
// Copyright (C) 2026 Lubos Dolezel
//
// Threads must not use up the descriptor table of a process. On macOS a thread holds no file descriptor, so a
// program that starts a few dozen threads (a dispatch pool on a machine with many cores, a thread per task) runs
// with the default descriptor limit. This test checks, with the process's own descriptor listing (/dev/fd, one
// entry per open descriptor), that
//   - dispatch_apply with many iterations, and blocks that wait on each other so the pool has to grow, run to
//     completion, and the descriptors added while they run stay in proportion to the threads that ran (a small
//     constant per thread);
//   - threads created and joined in sequence (hundreds) and in concurrent groups leave no descriptor behind;
//   - the above also holds when other descriptors sit at the top of the descriptor range, where a program that
//     raises its own descriptors, or inherits them, may keep them (the descriptors a process starts with already
//     do in Darling: the threads are placed around them).
// Nothing here changes a resource limit.
#include <dispatch/dispatch.h>
#include <mach-o/dyld.h>
#include <spawn.h>
#include <sys/wait.h>
#include <dirent.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <unistd.h>

#define SLACK 4

extern char **environ;

static int failures;

#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL: " __VA_ARGS__); printf("\n"); failures++; } } while (0)

static void watchdog(int sig)
{
	static const char msg[] = "FAIL: timed out\n";
	write(1, msg, sizeof(msg) - 1);
	_exit(1);
}

// the number of open descriptors, not counting the one used for the listing (one listing at a time, so that
// threads that look at the same moment do not count each other's)
static pthread_mutex_t listing_lock = PTHREAD_MUTEX_INITIALIZER;

static int open_fd_count(void)
{
	pthread_mutex_lock(&listing_lock);
	DIR *d = opendir("/dev/fd");
	int n = 0;
	struct dirent *e;

	if (d == NULL)
	{
		pthread_mutex_unlock(&listing_lock);
		return -1;
	}
	while ((e = readdir(d)) != NULL)
		if (e->d_name[0] != '.')
			n++;
	closedir(d);
	pthread_mutex_unlock(&listing_lock);
	return n - 1;
}

// pthread_join() returns while the thread it waited for may still be on its way out, and Darling closes a
// thread's descriptor only there: give the count a moment to come down. A leaked descriptor stays.
static int settled_fd_count(int expected)
{
	int n = open_fd_count();

	for (int i = 0; i < 500 && n > expected; i++)
	{
		usleep(10000);
		n = open_fd_count();
	}
	return n;
}

static volatile int max_fds_seen;

static void note_fds(void)
{
	int n = open_fd_count();
	int old = max_fds_seen;

	while (n > old && !__sync_bool_compare_and_swap(&max_fds_seen, old, n))
		old = max_fds_seen;
}

// thread-safe set of the threads a phase ran on
static pthread_mutex_t seen_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_t seen[1024];
static int seen_count;

static void note_thread(void)
{
	pthread_t self = pthread_self();

	pthread_mutex_lock(&seen_lock);
	for (int i = 0; i < seen_count; i++)
		if (pthread_equal(seen[i], self))
			goto out;
	if (seen_count < 1024)
		seen[seen_count++] = self;
out:
	pthread_mutex_unlock(&seen_lock);
}

static void* quick(void *arg)
{
	return arg;
}

static void* group_member(void *arg)
{
	note_fds();
	usleep(20000);
	return arg;
}

static void phase_dispatch(const char *label, int iterations)
{
	int before = open_fd_count();

	seen_count = 0;
	max_fds_seen = before;
	dispatch_apply(iterations, dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^(size_t i) {
		note_thread();
		usleep(50000);
		note_fds();
	});

	// blocks that stay busy for a while, so the pool grows beyond what the iterations alone need
	dispatch_group_t group = dispatch_group_create();
	for (int i = 0; i < iterations; i++)
		dispatch_group_async(group, dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
			note_thread();
			usleep(50000);
			note_fds();
		});
	CHECK(dispatch_group_wait(group, dispatch_time(DISPATCH_TIME_NOW, 60 * NSEC_PER_SEC)) == 0,
		"%s: the group did not finish", label);

	int threads = seen_count;
	int added = max_fds_seen - before;
	printf("%s: %d iterations ran on %d threads, descriptors %d -> at most %d\n", label, iterations, threads, before, max_fds_seen);
	CHECK(added <= threads + SLACK, "%s: %d descriptors added for %d threads", label, added, threads);
}

static void phase_pthreads(const char *label)
{
	int before = open_fd_count();

	// one after the other
	for (int i = 0; i < 400; i++)
	{
		pthread_t th;
		void *ret = NULL;

		if (pthread_create(&th, NULL, quick, (void*) (intptr_t) i) != 0)
		{
			CHECK(0, "%s: pthread_create failed at %d", label, i);
			return;
		}
		pthread_join(th, &ret);
		CHECK(ret == (void*) (intptr_t) i, "%s: wrong thread result", label);
	}
	int after_sequence = settled_fd_count(before + SLACK);
	CHECK(after_sequence <= before + SLACK, "%s: %d descriptors left after 400 sequential threads", label, after_sequence - before);

	// groups of threads alive together
	for (int round = 0; round < 8; round++)
	{
		pthread_t th[40];

		max_fds_seen = open_fd_count();
		for (int i = 0; i < 40; i++)
			if (pthread_create(&th[i], NULL, group_member, NULL) != 0)
			{
				CHECK(0, "%s: pthread_create failed in group %d at %d", label, round, i);
				th[i] = NULL;
			}
		for (int i = 0; i < 40; i++)
			if (th[i] != NULL)
				pthread_join(th[i], NULL);
		CHECK(max_fds_seen <= before + 40 + SLACK, "%s: %d descriptors for a group of 40 threads", label, max_fds_seen - before);
	}
	int after = settled_fd_count(before + SLACK);
	printf("%s: descriptors %d before, %d after 720 threads\n", label, before, after);
	CHECK(after <= before + SLACK, "%s: %d descriptors left behind", label, after - before);
}

// Occupies descriptor numbers at the top of the range the process may use.
static int hold_top_descriptors(int fds[], int count)
{
	struct rlimit rl;
	int top, held = 0;

	if (getrlimit(RLIMIT_NOFILE, &rl) != 0)
		return 0;
	top = rl.rlim_cur > 16384 ? 16384 : (int) rl.rlim_cur;
	for (int fd = top - 2; fd > top - 8 && held < count; fd--)
	{
		if (fcntl(fd, F_GETFD) >= 0)
			continue;
		if (dup2(STDERR_FILENO, fd) == fd)
			fds[held++] = fd;
	}
	return held;
}

// The run with descriptors held at the top of the range is a separate process: the dispatch pool of the first run
// keeps its threads, and with them their descriptors, at the top.
static int run_held(void)
{
	int held[8], nheld;

	nheld = hold_top_descriptors(held, 4);
	CHECK(nheld > 0, "could not occupy descriptors at the top of the range");
	phase_pthreads("held: pthreads");
	phase_dispatch("held: dispatch_apply 64", 64);
	for (int i = 0; i < nheld; i++)
		close(held[i]);
	return failures != 0;
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	signal(SIGALRM, watchdog);
	alarm(240);

	if (open_fd_count() < 0)
	{
		printf("SKIP: no descriptor listing\n");
		return 77;
	}

	if (argc > 1 && strcmp(argv[1], "held") == 0)
		return run_held();

	phase_pthreads("pthreads");
	phase_dispatch("dispatch_apply 64", 64);

	char path[4096];
	uint32_t size = sizeof(path);
	char *child_argv[] = { path, "held", NULL };
	pid_t child;
	int status = -1;

	if (_NSGetExecutablePath(path, &size) != 0 || posix_spawn(&child, path, NULL, NULL, child_argv, environ) != 0)
		CHECK(0, "cannot start the run with held descriptors");
	else
	{
		waitpid(child, &status, 0);
		CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0, "the run with held descriptors failed (status %d)", status);
	}

	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
