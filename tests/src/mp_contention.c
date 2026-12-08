// Copyright (C) 2026 Lubos Dolezel
//
// Multiprocessing Services objects used by several tasks at once: a semaphore with the maximum 1 is a lock, a
// critical region has one owner at a time, and a message of a queue goes to one task only. Programs build their locks
// on these (a sound mixer that guards its list of sounds with a semaphore, for one), so a wait that returns must
// have taken what it waited for, and nothing else may have taken it in the meantime.
//
// Four tasks (the calling one included) take the semaphore, the critical region and the messages of a queue, a few
// thousand times each (the arguments are the number of rounds and of messages). Documented behaviour only: a wait on
// a semaphore returns after decrementing its value, a signal beyond the maximum fails, a critical region has one owner.
// Prints a line for each failed check, and PASS at the end.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define TASKS 3
// The counts of the rounds and of the messages, which the arguments change (a slow processor takes fewer)
static int ROUNDS = 4000;
static int MESSAGES = 3000;

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static MPSemaphoreID g_lock, g_done;
static MPCriticalRegionID g_region;
static MPQueueID g_queue;
// How many tasks are inside the guarded part now, and how many times two or more were
static volatile int g_inSemaphore, g_inRegion;
static volatile int g_overlapsSemaphore, g_overlapsRegion;
static volatile int g_received, g_terminated;

static void enterGuarded(volatile int* inside, volatile int* overlaps)
{
	if (__sync_fetch_and_add(inside, 1) != 0)
		__sync_fetch_and_add(overlaps, 1);
	// long enough for a task that was let in by mistake to be seen, short enough not to slow the test down
	for (volatile int i = 0; i < 20; i++)
		;
	__sync_fetch_and_sub(inside, 1);
}

static void lockWork(void)
{
	for (int i = 0; i < ROUNDS; i++)
	{
		if (MPWaitOnSemaphore(g_lock, kDurationForever) != noErr)
			continue;
		enterGuarded(&g_inSemaphore, &g_overlapsSemaphore);
		MPSignalSemaphore(g_lock);

		if (MPEnterCriticalRegion(g_region, kDurationForever) != noErr)
			continue;
		enterGuarded(&g_inRegion, &g_overlapsRegion);
		MPExitCriticalRegion(g_region);
	}
}

static OSStatus lockTask(void* parameter)
{
	MPCurrentTaskID();
	lockWork();
	MPSignalSemaphore(g_done);
	return noErr;
}

// Takes messages until the sentinel (a null first parameter) comes
static OSStatus consumerTask(void* parameter)
{
	void *a, *b, *c;

	while (MPWaitOnQueue(g_queue, &a, &b, &c, kDurationForever) == noErr && a != NULL)
		__sync_fetch_and_add(&g_received, 1);
	MPSignalSemaphore(g_done);
	return noErr;
}

int main(int argc, char** argv)
{
	setbuf(stdout, NULL);
	if (argc > 1)
		ROUNDS = atoi(argv[1]);
	if (argc > 2)
		MESSAGES = atoi(argv[2]);
	MPCurrentTaskID();

	CHECK(MPCreateSemaphore(1, 1, &g_lock) == noErr);
	CHECK(MPCreateSemaphore(TASKS * 2, 0, &g_done) == noErr);
	CHECK(MPCreateCriticalRegion(&g_region) == noErr);

	MPTaskID task;
	for (int i = 0; i < TASKS; i++)
		CHECK(MPCreateTask(lockTask, NULL, 0, NULL, NULL, NULL, 0, &task) == noErr);
	lockWork();
	for (int i = 0; i < TASKS; i++)
		CHECK(MPWaitOnSemaphore(g_done, 60000) == noErr);

	CHECK(g_overlapsSemaphore == 0);
	CHECK(g_overlapsRegion == 0);
	// The semaphore is free again, with a value of 1: one wait takes it, the next one finds nothing
	CHECK(MPWaitOnSemaphore(g_lock, kDurationImmediate) == noErr);
	CHECK(MPWaitOnSemaphore(g_lock, kDurationImmediate) == kMPTimeoutErr);
	CHECK(MPSignalSemaphore(g_lock) == noErr);
	// and signalling past the maximum fails
	CHECK(MPSignalSemaphore(g_lock) == kMPInsufficientResourcesErr);

	// Two tasks take the messages that three of the main task are made of
	CHECK(MPCreateQueue(&g_queue) == noErr);
	for (int i = 0; i < 2; i++)
		CHECK(MPCreateTask(consumerTask, NULL, 0, NULL, NULL, NULL, 0, &task) == noErr);
	for (int i = 0; i < MESSAGES; i++)
		CHECK(MPNotifyQueue(g_queue, (void*) 1, (void*) 2, (void*) 3) == noErr);
	for (int i = 0; i < 2; i++)
		CHECK(MPNotifyQueue(g_queue, NULL, NULL, NULL) == noErr);
	for (int i = 0; i < 2; i++)
		CHECK(MPWaitOnSemaphore(g_done, 60000) == noErr);
	CHECK(g_received == MESSAGES);

	if (g_failures)
		printf("FAILED %d checks (semaphore overlaps %d, region overlaps %d, messages %d of %d)\n", g_failures,
			g_overlapsSemaphore, g_overlapsRegion, g_received, MESSAGES);
	else
		printf("PASS mp_contention\n");
	return g_failures != 0;
}
