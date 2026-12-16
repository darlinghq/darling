/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The Time Manager of the ppc slice: a task primed with a negative count (microseconds) runs about every 16.7 ms
 * when it primes itself again from its routine, and when the program primes it from its main loop; the program polls
 * a counter the routine increments; a task whose qType holds a stale active bit runs all the same. Built by build.sh in this directory; run it in the guest:
 * `darling shell <output>/ppc_time_manager` prints a line for each check and "PASS".
 */

#include <CarbonCore/CarbonCore.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(cond, ...) do { \
		int passed_ = (cond); \
		printf("%s: ", passed_ ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
		if (!passed_) failures++; \
	} while (0)

static volatile int runs;
static volatile int primeAgain;
static volatile int staleRuns;

static void staleRoutine(TMTaskPtr task)
{
	staleRuns++;
}

static void routine(TMTaskPtr task)
{
	runs++;
	if (primeAgain)
		PrimeTime((QElemPtr) task, -16666);
}

// The microseconds the loop polls for, with the counter read each time round
static int runsDuring(TMTask* task, UInt32 seconds, int primeFromLoop)
{
	UnsignedWide start, now;
	int before = runs;

	Microseconds(&start);
	do
	{
		if (primeFromLoop)
			PrimeTime((QElemPtr) task, -16666);
		Microseconds(&now);
	} while ((now.lo - start.lo) < seconds * 1000000);
	return runs - before;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);

	TMTask task;
	memset(&task, 0, sizeof(task));
	task.tmAddr = NewTimerUPP(routine);
	InsXTime((QElemPtr) &task);
	CHECK((task.qType & 0x4000) != 0, "InsXTime marks an extended task (qType 0x%x)", (unsigned) task.qType);

	// the routine primes the task again: about 60 runs a second
	primeAgain = 1;
	PrimeTime((QElemPtr) &task, -16666);
	CHECK((task.qType & kTMTaskActive) != 0 && task.tmCount == -16666, "a primed task is active, tmCount %ld", (long) task.tmCount);
	int n = runsDuring(&task, 1, 0);
	CHECK(n >= 45 && n <= 75, "the routine primes itself again: %d runs in a second", n);
	primeAgain = 0;
	for (int i = 0; i < 10 && (task.qType & kTMTaskActive); i++)
		runsDuring(&task, 0, 0), usleep(30000);

	// the program primes the task from its loop on every pass, as it would each frame
	n = runsDuring(&task, 1, 1);
	CHECK(n >= 45 && n <= 75, "the loop primes the task on every pass: %d runs in a second", n);

	// the program owns the task record and does not clear qType before InsTime: the kTMTaskActive bit it finds there is
	// stale, and the task must run all the same
	TMTask stale;
	memset(&stale, 0xff, sizeof(stale));
	stale.tmWakeUp = 0;
	stale.tmReserved = 0;
	stale.tmAddr = NewTimerUPP(staleRoutine);
	InsTime((QElemPtr) &stale);
	PrimeTime((QElemPtr) &stale, -16666);
	usleep(200000);
	CHECK(staleRuns == 1, "a task with a stale active bit in qType runs once after PrimeTime (%d runs)", staleRuns);

	if (failures == 0)
		printf("PASS\n");
	else
		printf("FAIL (%d failures)\n", failures);
	return failures != 0;
}
