// Copyright (C) 2026 Lubos Dolezel
//
// Thread Manager (Threads.h): cooperative threads. Expectations are the observed behaviour of macOS 10.14.4 (i386):
// threads run one at a time and switch in the yield calls, new threads are scheduled behind the running one, a
// finished thread disappears, and the error codes of invalid requests.
#include <CoreServices/CoreServices.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)
#define CHECK_ERR(call, err) do { OSErr e__ = (call); if (e__ != (err)) { printf("FAIL line %d: %s = %d, expected %d\n", __LINE__, #call, e__, (err)); g_failures++; } } while (0)

static char g_log[256];
static void logc(const char* s) { strlcat(g_log, s, sizeof g_log); }
static pthread_t g_mainPthread;
static int g_samePthread = -1;
static ThreadID g_t1, g_t2, g_t3;

static void* entry(void* param)
{
	char buf[8];
	snprintf(buf, sizeof buf, "s%ld ", (long) param);
	logc(buf);
	if (g_samePthread < 0)
		g_samePthread = pthread_equal(pthread_self(), g_mainPthread);
	YieldToAnyThread();
	snprintf(buf, sizeof buf, "e%ld ", (long) param);
	logc(buf);
	return (void*) (100 + (long) param);
}

static void switched(ThreadID t, void* param) { char b[16]; snprintf(b, sizeof b, "%s%ld ", (char*) param, (long) (t == g_t1)); logc(b); }
static void terminated(ThreadID t, void* param) { logc((char*) param); }

static ThreadID g_schedulerMain;
static UInt32 g_schedulerSize;
static int g_schedulerCalls;
static ThreadID scheduler(SchedulerInfoRecPtr info)
{
	if (g_schedulerCalls++ == 0)
	{
		g_schedulerSize = info->InfoRecSize;
		g_schedulerMain = info->CurrentThreadID;
	}
	return kNoThreadID;
}

static void* blockedEntry(void* param)
{
	ThreadBeginCritical();
	CHECK_ERR(YieldToAnyThread(), threadProtocolErr);
	CHECK_ERR(ThreadEndCritical(), noErr);
	return NULL;
}

int main(void)
{
	OSErr e;
	ThreadID mainID = 0;
	ThreadState state = 99;
	Size stack = 0;
	SInt16 count = 77;
	void* result = NULL;
	UInt32 space = 0;

	setbuf(stdout, NULL);
	g_mainPthread = pthread_self();

	// the application thread
	CHECK_ERR(GetCurrentThread(&mainID), noErr);
	CHECK(mainID != kNoThreadID && mainID != kCurrentThreadID && mainID != kApplicationThreadID);
	CHECK_ERR(GetThreadState(mainID, &state), noErr); CHECK(state == kRunningThreadState);
	CHECK_ERR(GetThreadState(kCurrentThreadID, &state), noErr); CHECK(state == kRunningThreadState);
	CHECK_ERR(GetThreadState(kApplicationThreadID, &state), noErr); CHECK(state == kRunningThreadState);
	CHECK_ERR(GetThreadState(kNoThreadID, &state), threadNotFoundErr);
	CHECK_ERR(GetThreadState(12345, &state), threadNotFoundErr);
	CHECK_ERR(GetDefaultThreadStackSize(kCooperativeThread, &stack), noErr); CHECK(stack == 524288);
	CHECK_ERR(ThreadCurrentStackSpace(mainID, &space), noErr); CHECK(space != 0);
	// QUIRK pins: the pool counts are not available
	count = 77; CHECK_ERR(GetFreeThreadCount(kCooperativeThread, &count), paramErr); CHECK(count == 0);
	count = 77; CHECK_ERR(GetSpecificFreeThreadCount(kCooperativeThread, 0, &count), paramErr); CHECK(count == 0);
	CHECK_ERR(CreateThreadPool(kCooperativeThread, 3, 0), noErr);
	count = 77; CHECK_ERR(GetFreeThreadCount(kCooperativeThread, &count), paramErr);

	// yields with no other thread
	CHECK_ERR(YieldToAnyThread(), noErr);
	CHECK_ERR(YieldToThread(12345), threadNotFoundErr);
	CHECK_ERR(YieldToThread(mainID), noErr);

	// critical sections nest and must be balanced (QUIRK: unbalanced end is threadProtocolErr)
	CHECK_ERR(ThreadBeginCritical(), noErr);
	CHECK_ERR(ThreadBeginCritical(), noErr);
	CHECK_ERR(ThreadEndCritical(), noErr);
	CHECK_ERR(ThreadEndCritical(), noErr);
	CHECK_ERR(ThreadEndCritical(), threadProtocolErr);

	// NewThread parameter errors (QUIRK pins: styles)
	CHECK_ERR(NewThread(kPreemptiveThread, entry, NULL, 0, 0, NULL, &g_t3), paramErr);
	CHECK_ERR(NewThread(kCooperativeThread | kPreemptiveThread, entry, NULL, 0, 0, NULL, &g_t3), paramErr);
	CHECK_ERR(NewThread(kCooperativeThread, NULL, NULL, 0, 0, NULL, &g_t3), paramErr);

	// two threads, round robin through the application thread
	CHECK_ERR(NewThread(kCooperativeThread, entry, (void*) 1, 0, 0, &result, &g_t1), noErr);
	CHECK_ERR(NewThread(kCooperativeThread, entry, (void*) 2, 0, 0, NULL, &g_t2), noErr);
	CHECK(g_t1 != g_t2 && g_t1 != mainID);
	CHECK_ERR(GetThreadState(g_t1, &state), noErr); CHECK(state == kReadyThreadState);
	CHECK_ERR(SetThreadSwitcher(g_t1, switched, "in", true), noErr);
	CHECK_ERR(SetThreadSwitcher(g_t1, switched, "out", false), noErr);
	CHECK_ERR(SetThreadTerminator(g_t1, terminated, "term "), noErr);
	g_log[0] = 0;
	CHECK_ERR(YieldToAnyThread(), noErr);
	CHECK(strcmp(g_log, "in1 s1 out1 s2 ") == 0);
	CHECK(g_samePthread == 0); // a cooperative thread runs on a thread of its own
	g_log[0] = 0;
	CHECK_ERR(YieldToAnyThread(), noErr);
	CHECK(strcmp(g_log, "in1 e1 term e2 ") == 0);
	CHECK(result == (void*) 101); // the entry's value is stored when the thread ends
	CHECK_ERR(GetThreadState(g_t1, &state), threadNotFoundErr); // an ended thread is gone
	CHECK_ERR(DisposeThread(g_t1, NULL, false), threadNotFoundErr);
	CHECK_ERR(DisposeThread(mainID, NULL, false), threadProtocolErr);
	CHECK_ERR(DisposeThread(kNoThreadID, NULL, false), threadNotFoundErr);

	// a thread made stopped does not run until it is made ready
	CHECK_ERR(NewThread(kCooperativeThread, entry, (void*) 3, 65536, kNewSuspend, NULL, &g_t3), noErr);
	CHECK_ERR(GetThreadState(g_t3, &state), noErr); CHECK(state == kStoppedThreadState);
	g_log[0] = 0;
	CHECK_ERR(YieldToAnyThread(), noErr);
	CHECK_ERR(YieldToThread(g_t3), noErr);
	CHECK(g_log[0] == 0);
	CHECK_ERR(SetThreadState(g_t3, kReadyThreadState, kNoThreadID), noErr);
	CHECK_ERR(GetThreadState(g_t3, &state), noErr); CHECK(state == kReadyThreadState);
	CHECK_ERR(YieldToThread(g_t3), noErr);
	CHECK(strcmp(g_log, "s3 ") == 0);
	CHECK_ERR(YieldToThread(g_t3), noErr);
	CHECK(strcmp(g_log, "s3 e3 ") == 0);
	CHECK_ERR(GetThreadState(g_t3, &state), threadNotFoundErr);

	// the scheduler is asked with a record of 16 bytes
	CHECK_ERR(NewThread(kCooperativeThread, entry, (void*) 4, 0, 0, NULL, &g_t3), noErr);
	CHECK_ERR(SetThreadScheduler(scheduler), noErr);
	CHECK_ERR(YieldToAnyThread(), noErr);
	CHECK(g_schedulerCalls > 0 && g_schedulerSize == 16 && g_schedulerMain == mainID);
	CHECK_ERR(SetThreadScheduler(NULL), noErr);
	CHECK_ERR(YieldToAnyThread(), noErr);

	// a critical section forbids switching
	CHECK_ERR(NewThread(kCooperativeThread, blockedEntry, NULL, 0, 0, NULL, &g_t3), noErr);
	CHECK_ERR(YieldToAnyThread(), noErr);
	CHECK_ERR(YieldToAnyThread(), noErr);

	// a thread disposed before it runs never runs
	g_log[0] = 0;
	CHECK_ERR(NewThread(kCooperativeThread, entry, (void*) 5, 0, 0, &result, &g_t3), noErr);
	CHECK_ERR(DisposeThread(g_t3, (void*) 7, false), noErr);
	CHECK(result == (void*) 7);
	CHECK_ERR(YieldToAnyThread(), noErr);
	CHECK(g_log[0] == 0);
	CHECK_ERR(DisposeThread(g_t3, NULL, false), threadNotFoundErr);

	printf(g_failures ? "FAILED %d checks\n" : "PASS thread_manager\n", g_failures);
	return g_failures != 0;
}
