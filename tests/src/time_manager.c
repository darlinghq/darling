// Copyright (C) 2026 Lubos Dolezel
//
// The Time Manager: a primed task runs once on another thread; priming an active task changes nothing, and removing an
// active task leaves the remaining time as negative microseconds (quirks). The values are those observed on macOS 10.14.4 (i386).
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <pthread.h>

static int g_failures;
static volatile int g_line;
static void onAlarm(int sig)
{
	char text[64] = "TIMEOUT after line ";
	int n = (int) strlen(text), v = g_line, digits = 0, t = v;
	do { digits++; t /= 10; } while (t);
	for (int i = digits - 1; i >= 0; i--) { text[n + i] = '0' + v % 10; v /= 10; }
	text[n + digits] = '\n';
	write(1, text, n + digits + 1);
	_exit(2);
}
#define CHECK(cond) do { g_line = __LINE__; if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("SKIP time_manager (32-bit only)\n");
	return 0;
}
#else
static volatile int g_fired;
static pthread_t g_mainThread;
static volatile int g_firedOnMainThread;
static void timerRoutine(TMTaskPtr task) { g_fired++; g_firedOnMainThread = pthread_equal(pthread_self(), g_mainThread); }

int main(void)
{
	setbuf(stdout, NULL);
	signal(SIGALRM, onAlarm);
	alarm(90);
	g_mainThread = pthread_self();

// ---- Time Manager: a primed task runs once on another thread; a primed task that is primed again is
	// left alone (quirk); removing an active task leaves the remaining time as negative microseconds (quirk)
	TMTask t;
	memset(&t, 0, sizeof(t));
	t.tmAddr = NewTimerUPP(timerRoutine);
	t.qType = 0x1234;
	InsTime((QElemPtr) &t);
	CHECK(t.qType == 0x1234);
	PrimeTime((QElemPtr) &t, 60);
	CHECK((t.qType & kTMTaskActive) != 0 && t.tmCount == 60);
	PrimeTime((QElemPtr) &t, 5);   // time_manager_quirk_prime_active_task_is_ignored
	usleep(30000);
	CHECK(g_fired == 0);
	usleep(120000);
	CHECK(g_fired == 1 && !g_firedOnMainThread && (t.qType & kTMTaskActive) == 0 && t.tmCount == 60);
	g_fired = 0;
	PrimeTime((QElemPtr) &t, 500);
	usleep(50000);
	RmvTime((QElemPtr) &t);        // time_manager_quirk_remove_leaves_remaining_time
	CHECK(t.tmCount < -300000 && t.tmCount > -500000 && (t.qType & kTMTaskActive) == 0);
	usleep(100000);
	CHECK(g_fired == 0);
	PrimeTime((QElemPtr) &t, -20000);
	usleep(120000);
	CHECK(g_fired == 1);
	g_fired = 0;
	PrimeTime((QElemPtr) &t, 0);
	usleep(50000);
	CHECK(g_fired == 1);
	TMTask x;
	memset(&x, 0, sizeof(x));
	x.tmAddr = timerRoutine;
	InsXTime((QElemPtr) &x);
	CHECK(x.qType == 0x4000);
	CHECK(InstallTimeTask((QElemPtr) &x) == noErr && PrimeTimeTask((QElemPtr) &x, 10) == noErr && RemoveTimeTask((QElemPtr) &x) == noErr);

		printf(g_failures ? "FAILED %d checks\n" : "PASS time_manager\n", g_failures);
	return g_failures != 0;
}
#endif
