/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The clocks of the ppc slice: mach_absolute_time() never goes back, on one thread or across threads, and its unit
 * (mach_timebase_info) agrees with CLOCK_MONOTONIC, gettimeofday() and nanosleep(); mach_wait_until() returns no
 * earlier than its deadline as mach_absolute_time() reads it; gettimeofday(), clock_gettime(CLOCK_REALTIME) and time()
 * tell the same time; mktime() and timegm() convert broken-down times back (time_t has 32 bits here). Prints PASS at the end.
 */
#include <mach/mach_time.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/time.h>
#include <time.h>

static unsigned failures;

static void check(int ok, const char* what)
{
	if (!ok) {
		failures++;
		printf("FAIL %s\n", what);
	}
}

static mach_timebase_info_data_t tb;

static uint64_t mach_ns(uint64_t t)
{
	return t * tb.numer / tb.denom;
}

static uint64_t monotonic_ns(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static uint64_t timeofday_us(void)
{
	struct timeval tv;
	gettimeofday(&tv, NULL);
	return (uint64_t)tv.tv_sec * 1000000ull + (uint64_t)tv.tv_usec;
}

static volatile int stop;
static volatile uint64_t shared_latest;
static unsigned backwards;

static void* reader(void* arg)
{
	(void)arg;
	uint64_t last = 0;
	while (!stop) {
		uint64_t seen = shared_latest;
		uint64_t now = mach_absolute_time();
		/* a time another thread read before this one cannot be later than this one's */
		if (now < last || now < seen)
			backwards++;
		last = now;
		shared_latest = now;
	}
	return NULL;
}

int main(void)
{
	check(mach_timebase_info(&tb) == KERN_SUCCESS && tb.numer != 0 && tb.denom != 0, "mach_timebase_info");

	/* never backwards on one thread, and it moves */
	uint64_t first = mach_absolute_time(), last = first;
	int went_back = 0;
	for (int i = 0; i < 2000000; i++) {
		uint64_t now = mach_absolute_time();
		went_back |= now < last;
		last = now;
	}
	check(!went_back, "mach_absolute_time is monotonic on one thread");
	check(last > first, "mach_absolute_time advances");

	/* nor across threads */
	pthread_t threads[3];
	for (int i = 0; i < 3; i++)
		pthread_create(&threads[i], NULL, reader, NULL);
	struct timespec quarter = { 0, 250000000 };
	nanosleep(&quarter, NULL);
	stop = 1;
	for (int i = 0; i < 3; i++)
		pthread_join(threads[i], NULL);
	check(backwards == 0, "mach_absolute_time is monotonic across threads");

	/* the unit: a sleep of 300 ms as mach time, CLOCK_MONOTONIC and gettimeofday */
	uint64_t m0 = mach_absolute_time(), c0 = monotonic_ns(), g0 = timeofday_us();
	struct timespec sleep_for = { 0, 300000000 };
	nanosleep(&sleep_for, NULL);
	uint64_t m1 = mach_absolute_time(), c1 = monotonic_ns(), g1 = timeofday_us();
	uint64_t dm = mach_ns(m1 - m0), dc = c1 - c0, dg = (g1 - g0) * 1000;
	printf("300 ms sleep: mach %llu ns, monotonic %llu ns, gettimeofday %llu ns\n",
		(unsigned long long)dm, (unsigned long long)dc, (unsigned long long)dg);
	check(dm >= 300000000ull && dm < 3000000000ull, "nanosleep(300 ms) lasts at least 300 ms of mach time");
	check(dm + 2000000 > dc && dc + 2000000 > dm, "mach time and CLOCK_MONOTONIC agree within 2 ms");
	check(dm + 5000000 > dg && dg + 5000000 > dm, "mach time and gettimeofday agree within 5 ms");

	/* mach_wait_until does not return before its deadline */
	int early = 0;
	for (int i = 0; i < 50; i++) {
		uint64_t deadline = mach_absolute_time() + (uint64_t)(1000000 + i * 37) * tb.denom / tb.numer;
		mach_wait_until(deadline);
		early |= mach_absolute_time() < deadline;
	}
	check(!early, "mach_wait_until returns at or after its deadline");

	/* the wall clock, three ways */
	struct timespec rt;
	clock_gettime(CLOCK_REALTIME, &rt);
	uint64_t tv = timeofday_us();
	time_t t = time(NULL);
	uint64_t rt_us = (uint64_t)rt.tv_sec * 1000000ull + (uint64_t)rt.tv_nsec / 1000;
	check(tv >= rt_us && tv - rt_us < 100000, "gettimeofday and clock_gettime(CLOCK_REALTIME) agree");
	check((uint64_t)t >= (uint64_t)rt.tv_sec && (uint64_t)t - (uint64_t)rt.tv_sec <= 1, "time and CLOCK_REALTIME agree");
	check(rt.tv_sec > 1700000000, "the wall clock is after 2023");

	/* broken-down time and back, at both ends of the range too */
	struct tm local, utc;
	localtime_r(&t, &local);
	check(mktime(&local) == t, "mktime gives back the time of localtime_r");
	gmtime_r(&t, &utc);
	check(timegm(&utc) == t, "timegm gives back the time of gmtime_r");
	static const struct { time_t time; const char* what; } known[] = {
		{ 946728000, "2000-01-01 12:00:00" },
		{ -3600, "1969-12-31 23:00:00" },
		{ 2147483647, "the largest time_t" },
		{ -2147483647, "one second after the smallest time_t" },
	};
	for (unsigned i = 0; i < sizeof(known) / sizeof(known[0]); i++) {
		gmtime_r(&known[i].time, &utc);
		check(timegm(&utc) == known[i].time, known[i].what);
	}
	struct tm beyond = { .tm_year = 200, .tm_mon = 0, .tm_mday = 1 };
	check(timegm(&beyond) == (time_t)-1, "a time beyond time_t is refused");

	if (failures != 0) {
		printf("%u failures\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
