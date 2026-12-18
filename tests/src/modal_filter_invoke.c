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

// InvokeModalFilterUPP (Macintosh Toolbox Essentials, Dialog Manager, "ModalDialog" filter; Inside Macintosh: PowerPC System
// Software, Mixed Mode Manager) must run a program's UPP through the Mixed Mode converter: a PowerPC program's UPP is a
// transition vector, not code. The UPP here is a token only the converter maps to a function, so a direct call jumps into the
// token's bytes. Hand-run under Darling: no CI builds tests/src.

struct MixedModeCallableHook
{
	void *ctx;
	void *(*callable)(void *ctx, void *proc);
};
void _MixedModeSetCallableHook(const struct MixedModeCallableHook *hook);

static char g_token[16];
static int g_conversions;
static int g_calls;
static DialogRef g_seen;

static Boolean filter(DialogRef dialog, EventRecord *event, DialogItemIndex *itemHit)
{
	g_calls++;
	g_seen = dialog;
	*itemHit = 7;
	return true;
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
	EventRecord event = { 0 };
	DialogItemIndex item = 0;
	DialogRef dialog = (DialogRef) &event;
	struct MixedModeCallableHook hook = { (void *) filter, convert };
	int failures = 0;

	_MixedModeSetCallableHook(&hook);
	if (!InvokeModalFilterUPP(dialog, &event, &item, (ModalFilterUPP) g_token) || g_conversions != 1 || g_calls != 1 || g_seen != dialog || item != 7)
	{
		printf("FAIL token UPP: conversions %d, calls %d, item %d\n", g_conversions, g_calls, (int) item);
		failures++;
	}

	// A plain function pointer is its own callable pointer
	item = 0;
	if (!InvokeModalFilterUPP(dialog, &event, &item, NewModalFilterUPP(filter)) || g_calls != 2 || item != 7)
	{
		printf("FAIL plain UPP: calls %d\n", g_calls);
		failures++;
	}

	// NULL is not called and does not handle the event
	if (InvokeModalFilterUPP(dialog, &event, &item, NULL) || g_calls != 2)
	{
		printf("FAIL NULL UPP: calls %d\n", g_calls);
		failures++;
	}

	_MixedModeSetCallableHook(NULL);
	if (failures)
		return 1;
	printf("PASS modal_filter_invoke\n");
	return 0;
}
