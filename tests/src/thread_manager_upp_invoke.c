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

#include <Carbon/Carbon.h>
#include <stdio.h>

// The Thread Manager's UPP calls (Inside Macintosh: Processes, "Thread Manager"; Inside Macintosh: PowerPC System Software,
// "Mixed Mode Manager") must run a program's UPP through the Mixed Mode converter: a PowerPC program's UPP is a transition
// vector, not code. Each UPP here is a token only the converter maps to a function, so a direct call jumps into the token's
// bytes.
// Hand-run under Darling: no CI builds tests/src.

struct MixedModeCallableHook
{
	void *ctx;
	void *(*callable)(void *ctx, void *proc);
};
void _MixedModeSetCallableHook(const struct MixedModeCallableHook *hook);

enum { kEntry, kScheduler, kSwitchOut, kSwitchIn, kTerminate, kNew, kDispose, kDbgScheduler, kTokens };

static char g_token[kTokens];
static void *g_target[kTokens];
static int g_calls[kTokens];

static void *convert(void *ctx, void *proc)
{
	int i;
	(void) ctx;
	for (i = 0; i < kTokens; i++)
	{
		if (proc == (void *) &g_token[i])
		{
			return g_target[i];
		}
	}
	return proc;
}

static void *entryFn(void *param)
{
	g_calls[kEntry]++;
	return param;
}

static ThreadID schedulerFn(SchedulerInfoRecPtr info)
{
	g_calls[kScheduler]++;
	return info->SuggestedThreadID;
}

static void switchOutFn(ThreadID t, void *param)
{
	(void) t;
	(void) param;
	g_calls[kSwitchOut]++;
}

static void switchInFn(ThreadID t, void *param)
{
	(void) t;
	(void) param;
	g_calls[kSwitchIn]++;
}

static void terminateFn(ThreadID t, void *param)
{
	(void) t;
	(void) param;
	g_calls[kTerminate]++;
}

static void newFn(ThreadID t)
{
	(void) t;
	g_calls[kNew]++;
}

static void disposeFn(ThreadID t)
{
	(void) t;
	g_calls[kDispose]++;
}

static ThreadID dbgSchedulerFn(SchedulerInfoRecPtr info)
{
	g_calls[kDbgScheduler]++;
	return info->CurrentThreadID;
}

static int failures;

static void expect(const char *what, int index, int want)
{
	if (g_calls[index] != want)
	{
		printf("FAIL %s: %d calls, want %d\n", what, g_calls[index], want);
		failures++;
	}
}

int main(void)
{
	struct MixedModeCallableHook hook = { NULL, convert };
	SchedulerInfoRec info = { sizeof(SchedulerInfoRec), 1, 2, 0 };
	ThreadID app, worker, parked;
	void *result = NULL;

	g_target[kEntry] = (void *) entryFn;
	g_target[kScheduler] = (void *) schedulerFn;
	g_target[kSwitchOut] = (void *) switchOutFn;
	g_target[kSwitchIn] = (void *) switchInFn;
	g_target[kTerminate] = (void *) terminateFn;
	g_target[kNew] = (void *) newFn;
	g_target[kDispose] = (void *) disposeFn;
	g_target[kDbgScheduler] = (void *) dbgSchedulerFn;
	_MixedModeSetCallableHook(&hook);

	// The direct Invoke functions
	if (InvokeThreadEntryUPP((void *) 0x77, (ThreadEntryUPP) &g_token[kEntry]) != (void *) 0x77)
	{
		printf("FAIL entry result\n");
		failures++;
	}
	if (InvokeThreadSchedulerUPP(&info, (ThreadSchedulerUPP) &g_token[kScheduler]) != 2)
	{
		printf("FAIL scheduler result\n");
		failures++;
	}
	InvokeThreadSwitchUPP(1, NULL, (ThreadSwitchUPP) &g_token[kSwitchOut]);
	InvokeThreadTerminationUPP(1, NULL, (ThreadTerminationUPP) &g_token[kTerminate]);
	InvokeDebuggerNewThreadUPP(1, (DebuggerNewThreadUPP) &g_token[kNew]);
	InvokeDebuggerDisposeThreadUPP(1, (DebuggerDisposeThreadUPP) &g_token[kDispose]);
	if (InvokeDebuggerThreadSchedulerUPP(&info, (DebuggerThreadSchedulerUPP) &g_token[kDbgScheduler]) != 1)
	{
		printf("FAIL debugger scheduler result\n");
		failures++;
	}
	expect("InvokeThreadEntryUPP", kEntry, 1);
	expect("InvokeThreadSchedulerUPP", kScheduler, 1);
	expect("InvokeThreadSwitchUPP", kSwitchOut, 1);
	expect("InvokeThreadTerminationUPP", kTerminate, 1);
	expect("InvokeDebuggerNewThreadUPP", kNew, 1);
	expect("InvokeDebuggerDisposeThreadUPP", kDispose, 1);
	expect("InvokeDebuggerThreadSchedulerUPP", kDbgScheduler, 1);

	// A plain function pointer is its own callable pointer
	InvokeThreadSwitchUPP(1, NULL, switchOutFn);
	expect("plain UPP", kSwitchOut, 2);

	// The Thread Manager's own calls: NewThread, YieldToThread and the procs set on the threads
	GetCurrentThread(&app);
	SetThreadScheduler((ThreadSchedulerUPP) &g_token[kScheduler]);
	SetThreadSwitcher(app, (ThreadSwitchUPP) &g_token[kSwitchOut], NULL, false);
	SetDebuggerNotificationProcs((DebuggerNewThreadUPP) &g_token[kNew], (DebuggerDisposeThreadUPP) &g_token[kDispose], NULL);
	if (NewThread(kCooperativeThread, (ThreadEntryUPP) &g_token[kEntry], (void *) 0x55, 0, kCreateIfNeeded, &result, &worker) != noErr)
	{
		printf("FAIL NewThread\n");
		return 1;
	}
	SetThreadSwitcher(worker, (ThreadSwitchUPP) &g_token[kSwitchIn], NULL, true);
	SetThreadTerminator(worker, (ThreadTerminationUPP) &g_token[kTerminate], NULL);
	if (YieldToThread(worker) != noErr)
	{
		printf("FAIL YieldToThread\n");
		failures++;
	}
	if (result != (void *) 0x55)
	{
		printf("FAIL thread result %p\n", result);
		failures++;
	}
	expect("NewThread notification", kNew, 2);
	expect("YieldToThread scheduler", kScheduler, 2);
	expect("thread entry", kEntry, 2);
	expect("switch out", kSwitchOut, 3);
	expect("switch in", kSwitchIn, 1);
	expect("termination", kTerminate, 2);

	// DisposeThread of a thread that never ran
	NewThread(kCooperativeThread, entryFn, NULL, 0, kNewSuspend, NULL, &parked);
	DisposeThread(parked, NULL, false);
	expect("DisposeThread notification", kDispose, 2);

	SetThreadScheduler(NULL);
	SetDebuggerNotificationProcs(NULL, NULL, NULL);
	_MixedModeSetCallableHook(NULL);
	if (failures)
		return 1;
	printf("PASS thread_manager_upp_invoke\n");
	return 0;
}
