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
#include <unistd.h>

// The Deferred Task Manager's calls (Inside Macintosh: Processes, "Deferred Task Manager"; Inside Macintosh: PowerPC System
// Software, "Mixed Mode Manager") must run a program's UPP through the Mixed Mode converter: a PowerPC program's UPP is a
// transition vector, not code. The UPP here is a token only the converter maps to a function, so a direct call jumps into the
// token's bytes.
// Hand-run under Darling: no CI builds tests/src.

struct MixedModeCallableHook
{
	void *ctx;
	void *(*callable)(void *ctx, void *proc);
};
void _MixedModeSetCallableHook(const struct MixedModeCallableHook *hook);

static char g_token[16];
static volatile int g_conversions;
static volatile int g_calls;
static volatile long g_param;

static void task(long param)
{
	g_param = param;
	g_calls++;
}

static void *convert(void *ctx, void *proc)
{
	if (proc != (void *) g_token)
		return proc;
	g_conversions++;
	return ctx;
}

int main(void)
{
	struct MixedModeCallableHook hook = { (void *) task, convert };
	int failures = 0;

	_MixedModeSetCallableHook(&hook);
	InvokeDeferredTaskUPP(7, (DeferredTaskUPP) g_token);
	if (g_conversions != 1 || g_calls != 1 || g_param != 7)
	{
		printf("FAIL InvokeDeferredTaskUPP: conversions %d, calls %d\n", g_conversions, g_calls);
		failures++;
	}

#if !__LP64__
	DeferredTask queued = { 0 };
	int waited;

	// An installed task runs on the Deferred Task Manager's thread (DTInstall is declared for 32-bit code only)
	queued.dtAddr = (DeferredTaskUPP) g_token;
	queued.dtParam = 42;
	if (DTInstall(&queued) != noErr)
	{
		printf("FAIL DTInstall\n");
		failures++;
	}
	for (waited = 0; waited < 200 && g_calls < 2; waited++)
		usleep(10000);
	if (g_conversions != 2 || g_calls != 2 || g_param != 42)
	{
		printf("FAIL installed task: conversions %d, calls %d, param %ld\n", g_conversions, g_calls, g_param);
		failures++;
	}
#else
	// DTInstall is declared for 32-bit code only; in 64-bit code it has C++ linkage, which a C program cannot link
	printf("SKIP installed task (LP64)\n");
#endif

	// A plain function pointer is its own callable pointer
	InvokeDeferredTaskUPP(9, NewDeferredTaskUPP(task));
	if (g_param != 9)
	{
		printf("FAIL plain UPP: param %ld\n", g_param);
		failures++;
	}

	_MixedModeSetCallableHook(NULL);
	if (failures)
		return 1;
	printf("PASS deferred_task_upp_invoke\n");
	return 0;
}
