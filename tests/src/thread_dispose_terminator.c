/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Darling Developers
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <signal.h>
#include <unistd.h>

// Inside Macintosh: Thread Manager, SetThreadTerminator: the termination procedure is called when the thread terminates,
// whether its entry returns or the thread is disposed with DisposeThread. It must run exactly once, with the thread's ID.
// Hand-run under Darling: no CI builds tests/src.

static int g_failures;
static int g_calls;
static ThreadID g_seen;
static void *g_seenParam;

static void terminated(ThreadID thread, void *param)
{
	g_calls++;
	g_seen = thread;
	g_seenParam = param;
}

// The procedure may call the Thread Manager, so it must run with the manager's lock released. A deadlock is caught by
// the alarm. It runs on the thread that disposed, so GetCurrentThread names that thread.
static ThreadID g_current;
static void reenteringTerminated(ThreadID thread, void *param)
{
	terminated(thread, param);
	GetCurrentThread(&g_current);
}

static void onAlarm(int sig)
{
	(void) sig;
	printf("FAIL timeout: a termination procedure that calls the Thread Manager hung\n");
	fflush(stdout);
	_exit(1);
}

static void disposingTerminated(ThreadID thread, void *param)
{
	terminated(thread, param);
	DisposeThread(kCurrentThreadID, NULL, false);
}

static void *yieldingEntry(void *param)
{
	(void) param;
	YieldToAnyThread();
	return NULL;
}

static void *returningEntry(void *param)
{
	(void) param;
	return NULL;
}

static void *selfDisposingEntry(void *param)
{
	(void) param;
	DisposeThread(kCurrentThreadID, NULL, false);
	return NULL;
}

static void expectOnce(const char *what, ThreadID id, int token)
{
	if (g_calls != 1 || g_seen != id || g_seenParam != (void *) (long) token)
	{
		printf("FAIL %s: calls %d, thread %ld (want %ld), param %p\n", what, g_calls, (long) g_seen, (long) id, g_seenParam);
		g_failures++;
	}
	g_calls = 0;
}

static ThreadID makeWith(ThreadEntryTPP entry, ThreadOptions options, int token, ThreadTerminationTPP proc);

static ThreadID make(ThreadEntryTPP entry, ThreadOptions options, int token)
{
	return makeWith(entry, options, token, terminated);
}

static ThreadID makeWith(ThreadEntryTPP entry, ThreadOptions options, int token, ThreadTerminationTPP proc)
{
	ThreadID id = kNoThreadID;
	if (NewThread(kCooperativeThread, entry, NULL, 0, options, NULL, &id) != noErr ||
		SetThreadTerminator(id, proc, (void *) (long) token) != noErr)
	{
		printf("FAIL setup %d\n", token);
		g_failures++;
	}
	return id;
}

int main(void)
{
	ThreadID id;

	signal(SIGALRM, onAlarm);
	alarm(20);

	// a thread that was never started
	id = make(returningEntry, kNewSuspend, 1);
	DisposeThread(id, NULL, false);
	expectOnce("never started", id, 1);

	// a started thread disposed by another thread, which then wakes and unwinds: no second call
	id = make(yieldingEntry, 0, 2);
	YieldToThread(id);
	DisposeThread(id, NULL, false);
	usleep(100000); // the disposed thread wakes on its own and unwinds
	expectOnce("started, disposed by another", id, 2);

	// a thread disposing itself
	id = make(selfDisposingEntry, 0, 3);
	YieldToThread(id);
	YieldToAnyThread();
	expectOnce("self dispose", id, 3);

	// a thread whose entry returns
	id = make(returningEntry, 0, 4);
	YieldToThread(id);
	YieldToAnyThread();
	expectOnce("entry returns", id, 4);

	// a termination procedure that disposes its own thread is not called again
	id = makeWith(returningEntry, 0, 5, disposingTerminated);
	YieldToThread(id);
	YieldToAnyThread();
	expectOnce("terminator disposes itself, entry returns", id, 5);

	id = makeWith(selfDisposingEntry, 0, 6, disposingTerminated);
	YieldToThread(id);
	YieldToAnyThread();
	expectOnce("terminator disposes itself, self dispose", id, 6);

	// a procedure that calls the Thread Manager does not deadlock
	id = makeWith(returningEntry, kNewSuspend, 7, reenteringTerminated);
	DisposeThread(id, NULL, false);
	expectOnce("never started, procedure calls the manager", id, 7);

	id = makeWith(yieldingEntry, 0, 8, reenteringTerminated);
	YieldToThread(id);
	DisposeThread(id, NULL, false);
	usleep(100000);
	expectOnce("started, procedure calls the manager", id, 8);

	if (g_failures)
		return 1;
	printf("PASS\n");
	return 0;
}
