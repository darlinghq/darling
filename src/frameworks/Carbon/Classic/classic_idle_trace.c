/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <inttypes.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "classic_idle_trace.h"

enum { POLLS = 10, WNE_NOW = 8, WNE_SLEEP = 9, BOUNDS = 8, OWN_BOUNDS = 5 };
static const char *const poll_names[POLLS] = { "GetNextEvent", "EventAvail", "Button", "StillDown", "WaitMouseUp", "GetMouse", "GetKeys",
	"TickCount", "WaitNextEvent(0)", "WaitNextEvent(sleep)" };
static const char *const count_names[CLASSIC_IDLE_COUNTS] = { "direct-write", "screen-check", "port-flush", "between-polls", "event", "waited",
	"streak", "own-work", "after-wait" };
/* upper bounds in us of the program's own time between two traps; the last bucket is the rest */
static const uint32_t bounds[BOUNDS] = { 10, 30, 100, 150, 300, 1000, 5000, 20000 };
static const uint32_t own_bounds[OWN_BOUNDS] = { 100, 300, 1000, 2000, 5000 };

static struct {
	uint64_t polls[POLLS], counts[CLASSIC_IDLE_COUNTS], gaps[BOUNDS + 1], own[OWN_BOUNDS + 1];
} seen;
static uint64_t since, last_exit;  /* last_exit is 0 while no trap has ended since the last one began */
static pthread_t app_thread;
int classic_idle_traced;

static uint64_t now_ns(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64_t)ts.tv_sec * 1000000000u + (uint64_t)ts.tv_nsec;
}

void classic_idle_trace_init(void)
{
	classic_idle_traced = getenv("DARLING_CLASSIC_IDLE_TRACE") != NULL;
	app_thread = pthread_self();
	memset(&seen, 0, sizeof seen);
	last_exit = 0;
	since = now_ns();
}

static void report(uint64_t now)
{
	unsigned i;

	fprintf(stderr, "classic-idle: interval-ms=%" PRIu64 "\nclassic-idle: polls", (now - since) / 1000000u);
	for (i = 0; i < POLLS; i++)
		fprintf(stderr, " %s=%" PRIu64, poll_names[i], seen.polls[i]);
	fputs("\nclassic-idle: idle-wait", stderr);
	for (i = 0; i < CLASSIC_IDLE_COUNTS; i++)
		fprintf(stderr, " %s=%" PRIu64, count_names[i], seen.counts[i]);
	fputs("\nclassic-idle: gap-us", stderr);
	for (i = 0; i < BOUNDS; i++)
		fprintf(stderr, " <%u=%" PRIu64, bounds[i], seen.gaps[i]);
	fprintf(stderr, " more=%" PRIu64 "\nclassic-idle: own-us", seen.gaps[BOUNDS]);
	for (i = 0; i < OWN_BOUNDS; i++)
		fprintf(stderr, " <%u=%" PRIu64, own_bounds[i], seen.own[i]);
	fprintf(stderr, " more=%" PRIu64 "\n", seen.own[OWN_BOUNDS]);
	memset(&seen, 0, sizeof seen);
	since = now;
}

void classic_idle_trace_end(void)
{
	report(now_ns());
}

void classic_idle_trace_enter(const char *name)
{
	uint64_t now = now_ns();
	unsigned i;

	if (now - since >= 5000000000u)
		report(now);
	if (last_exit != 0) {
		for (i = 0; i < BOUNDS && now - last_exit >= (uint64_t)bounds[i] * 1000u; i++)
			;
		seen.gaps[i]++;
		last_exit = 0;
	}
	for (i = 0; name != NULL && i < WNE_NOW; i++)
		if (strcmp(name, poll_names[i]) == 0) {
			seen.polls[i]++;
			return;
		}
}

void classic_idle_trace_exit(void)
{
	last_exit = now_ns();
}

void classic_idle_trace_wne(int32_t sleep)
{
	if (pthread_equal(pthread_self(), app_thread))
		seen.polls[sleep == 0 ? WNE_NOW : WNE_SLEEP]++;
}

void classic_idle_trace_own(uint64_t ns)
{
	unsigned i;

	if (!pthread_equal(pthread_self(), app_thread))
		return;
	for (i = 0; i < OWN_BOUNDS && ns >= (uint64_t)own_bounds[i] * 1000u; i++)
		;
	seen.own[i]++;
}

void classic_idle_trace_count(enum classic_idle_count which)
{
	if (pthread_equal(pthread_self(), app_thread))
		seen.counts[which]++;
}
