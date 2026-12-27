// Copyright (C) 2026 Lubos Dolezel
//
// The boot time in the commpage (mach_boottime_usec(), which reads
// _COMM_PAGE_BOOTTIME_USEC) is the one kern.boottime reports, and Libc's
// CLOCK_MONOTONIC, the wall-clock time minus that boot time, never goes back.
// With an argument, also prints the cost of a CLOCK_MONOTONIC read.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/sysctl.h>
#include <sys/time.h>
#include <time.h>

extern uint64_t mach_boottime_usec(void);

static int failures;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

static int64_t monotonic_ns(void)
{
	struct timespec ts;
	if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
		return -1;
	return (int64_t)ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

int main(int argc, char** argv)
{
	struct timeval boot = {0};
	size_t size = sizeof(boot);
	const uint64_t commpage = mach_boottime_usec();

	check(sysctlbyname("kern.boottime", &boot, &size, NULL, 0) == 0 && size == sizeof(boot), "kern.boottime");
	const uint64_t sysctl_usec = (uint64_t)boot.tv_sec * 1000000ULL + (uint64_t)boot.tv_usec;
	check(commpage != 0, "the commpage has a boot time");
	check(commpage == sysctl_usec, "the commpage boot time is kern.boottime");
	if (commpage != sysctl_usec)
		printf("commpage %llu, kern.boottime %llu\n", (unsigned long long)commpage, (unsigned long long)sysctl_usec);

	// CLOCK_MONOTONIC is the time since boot: the wall-clock time minus the boot time.
	struct timeval now;
	gettimeofday(&now, NULL);
	const int64_t mono = monotonic_ns();
	const int64_t expected = ((int64_t)now.tv_sec * 1000000LL + now.tv_usec - (int64_t)sysctl_usec) * 1000LL;
	check(mono > 0 && mono - expected >= 0 && mono - expected < 100000000LL,
		"CLOCK_MONOTONIC is the wall-clock time minus kern.boottime");
	check(clock_gettime_nsec_np(CLOCK_MONOTONIC) / 1000000000ULL - (uint64_t)mono / 1000000000ULL <= 1,
		"clock_gettime_nsec_np(CLOCK_MONOTONIC) agrees");

	// Across several wall-clock seconds (each new second checks the commpage).
	int64_t previous = monotonic_ns(), backwards = 0;
	const int64_t start = previous;
	while (previous - start < 2200000000LL) {
		const int64_t t = monotonic_ns();
		if (t < previous)
			backwards++;
		previous = t;
	}
	check(backwards == 0, "CLOCK_MONOTONIC never goes back");
	check(mach_boottime_usec() == commpage, "the boot time stays the same");

	if (argc > 1) {
		const int n = atoi(argv[1]) > 0 ? atoi(argv[1]) : 1000000;
		const uint64_t t0 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
		for (int i = 0; i < n; i++)
			(void)monotonic_ns();
		const uint64_t t1 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
		printf("clock_gettime(CLOCK_MONOTONIC): %.1f ns per call\n", (double)(t1 - t0) / n);
	}
	return failures ? 1 : 0;
}
