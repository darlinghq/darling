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

// InvokeNMUPP (Inside Macintosh: Processes, "Notification Manager"; Inside Macintosh: PowerPC System Software, "Mixed Mode
// Manager") must run a program's UPP through the Mixed Mode converter: a PowerPC program's UPP is a transition vector, not
// code. The UPP here is a token only the converter maps to a function, so a direct call jumps into the token's bytes.
// Hand-run under Darling: no CI builds tests/src.

struct MixedModeCallableHook
{
	void *ctx;
	void *(*callable)(void *ctx, void *proc);
};
void _MixedModeSetCallableHook(const struct MixedModeCallableHook *hook);

static char g_token[16];
static int g_conversions;
static int g_calls;
static NMRecPtr g_seen;

static void response(NMRecPtr request)
{
	g_calls++;
	g_seen = request;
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
	NMRec request = { 0 };
	struct MixedModeCallableHook hook = { (void *) response, convert };
	int failures = 0;

	_MixedModeSetCallableHook(&hook);
	InvokeNMUPP(&request, (NMUPP) g_token);
	if (g_conversions != 1 || g_calls != 1 || g_seen != &request)
	{
		printf("FAIL token UPP: conversions %d, calls %d\n", g_conversions, g_calls);
		failures++;
	}

	// A plain function pointer is its own callable pointer
	InvokeNMUPP(&request, NewNMUPP(response));
	if (g_calls != 2)
	{
		printf("FAIL plain UPP: calls %d\n", g_calls);
		failures++;
	}

	// NULL is not called
	InvokeNMUPP(&request, NULL);
	if (g_calls != 2)
	{
		printf("FAIL NULL UPP was called\n");
		failures++;
	}

	_MixedModeSetCallableHook(NULL);
	if (failures)
		return 1;
	printf("PASS notification_manager_invoke\n");
	return 0;
}
