// Copyright (C) 2026 Lubos Dolezel
//
// The Deferred Task Manager: an installed task runs once on a thread of its own.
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
	printf("SKIP deferred_task (32-bit only)\n");
	return 0;
}
#else
static volatile long g_deferredParam;
static void deferredRoutine(long param) { g_deferredParam = param; }

int main(void)
{
	setbuf(stdout, NULL);
	signal(SIGALRM, onAlarm);
	alarm(90);

// ---- Deferred Task Manager
	DeferredTask dt;
	memset(&dt, 0, sizeof(dt));
	dt.dtAddr = NewDeferredTaskUPP(deferredRoutine);
	dt.dtParam = 4711;
	CHECK(DTInstall(&dt) == noErr);
	for (int i = 0; i < 100 && g_deferredParam == 0; i++)
		usleep(10000);
	CHECK(g_deferredParam == 4711);

		printf(g_failures ? "FAILED %d checks\n" : "PASS deferred_task\n", g_failures);
	return g_failures != 0;
}
#endif
