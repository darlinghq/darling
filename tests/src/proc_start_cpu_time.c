// Copyright (C) 2026 Lubos Dolezel
//
// Process start time and CPU time in mach absolute time units, as macOS
// reports them (observed on macOS 26.7.3, x86_64 and arm64):
// - proc_pid_rusage(): ri_proc_start_abstime is the mach_absolute_time() at
//   which the process started; a process started later has a later value.
// - proc_pidinfo(PROC_PIDTASKINFO): pti_total_user and pti_total_system are
//   in mach absolute time units, like ri_user_time and ri_system_time.
//
// The same program runs on macOS. Prints PASS and exits 0 on success.
#include <libproc.h>
#include <mach/mach_time.h>
#include <signal.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/resource.h>
#include <sys/wait.h>

extern char** environ;
static int failures;

static uint64_t abs_to_ns(uint64_t t)
{
	static mach_timebase_info_data_t tb;
	if (tb.denom == 0)
		mach_timebase_info(&tb);
	return t * tb.numer / tb.denom;
}

static void spin_ms(long ms)
{
	struct timespec a, b;
	volatile uint64_t x = 0;
	clock_gettime(CLOCK_MONOTONIC, &a);
	do
	{
		for (int i = 0; i < 10000; i++)
			x += i;
		clock_gettime(CLOCK_MONOTONIC, &b);
	}
	while ((b.tv_sec - a.tv_sec) * 1000L + (b.tv_nsec - a.tv_nsec) / 1000000L < ms);
}

static int start_of(pid_t pid, uint64_t* start)
{
	struct rusage_info_v4 ri;
	if (proc_pid_rusage(pid, RUSAGE_INFO_V4, (rusage_info_t*) &ri) != 0)
		return -1;
	*start = ri.ri_proc_start_abstime;
	return 0;
}

static void fail(const char* msg, unsigned long long a, unsigned long long b)
{
	printf("FAIL %s (%llu, %llu)\n", msg, a, b);
	failures++;
}

int main(int argc, char** argv)
{
	uint64_t self_start, child_start, now;
	pid_t child;
	char* child_argv[] = { argv[0], "child", NULL };

	if (argc > 1 && strcmp(argv[1], "child") == 0)
	{
		pause();
		return 0;
	}

	// start time of this process
	if (start_of(getpid(), &self_start) != 0)
	{
		perror("proc_pid_rusage");
		return 1;
	}
	now = mach_absolute_time();
	if (self_start == 0)
		fail("ri_proc_start_abstime is 0", self_start, now);
	else if (self_start > now)
		fail("start time is in the future", self_start, now);
	else if (abs_to_ns(now - self_start) > 60ULL * 1000000000ULL)
		fail("start time is more than 60 s ago", self_start, now);

	// a process started later has a later start time, about when it was started
	spin_ms(50);
	uint64_t before = mach_absolute_time();
	if (posix_spawn(&child, argv[0], NULL, NULL, child_argv, environ) != 0)
	{
		perror("posix_spawn");
		return 1;
	}
	usleep(200000);
	if (start_of(child, &child_start) != 0)
		fail("proc_pid_rusage of the child failed", 0, 0);
	else if (child_start <= self_start)
		fail("the child did not start after this process", child_start, self_start);
	else if (child_start + 1000000000ULL / 20 < before)
		// 50 ms leeway: Linux keeps the start time in clock ticks
		fail("the child's start time is before it was spawned", child_start, before);
	else if (child_start > mach_absolute_time())
		fail("the child's start time is in the future", child_start, mach_absolute_time());
	kill(child, SIGKILL);
	waitpid(child, NULL, 0);

	// CPU time through PROC_PIDTASKINFO in mach absolute time units
	spin_ms(300);
	struct rusage ru;
	struct proc_taskinfo ti;
	getrusage(RUSAGE_SELF, &ru);
	if (proc_pidinfo(getpid(), PROC_PIDTASKINFO, 0, &ti, sizeof(ti)) != sizeof(ti))
	{
		perror("proc_pidinfo");
		return 1;
	}
	uint64_t ru_user_ns = ru.ru_utime.tv_sec * 1000000000ULL + ru.ru_utime.tv_usec * 1000ULL;
	uint64_t ti_user_ns = abs_to_ns(ti.pti_total_user);
	// both count the same CPU time; allow for clock-tick granularity
	if (ti_user_ns + 50000000ULL < ru_user_ns || ti_user_ns > ru_user_ns + 50000000ULL)
		fail("pti_total_user does not match getrusage (ns)", ti_user_ns, ru_user_ns);

	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
