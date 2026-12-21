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

// InvokeNavEventUPP, InvokeNavPreviewUPP and InvokeNavObjectFilterUPP (Navigation Services Programming Guide, "Event, preview
// and filter callbacks"; Inside Macintosh: PowerPC System Software, Mixed Mode Manager) must run a program's UPP through the
// Mixed Mode converter: a PowerPC program's UPP is a transition vector, not code. The UPP here is a token only the converter
// maps to a function, so a direct call jumps into the token's bytes. The API exists for 32-bit programs only. Hand-run under
// Darling: no CI builds tests/src.

#if !__LP64__
struct MixedModeCallableHook
{
	void *ctx;
	void *(*callable)(void *ctx, void *proc);
};
void _MixedModeSetCallableHook(const struct MixedModeCallableHook *hook);

static char g_token[16];
static int g_conversions;
static int g_calls;

static void event_proc(NavEventCallbackMessage message, NavCBRecPtr parms, void *ud)
{
	g_calls++;
	*(int *) ud = (int) message;
}

static Boolean preview_proc(NavCBRecPtr parms, void *ud)
{
	g_calls++;
	*(int *) ud = 2;
	return true;
}

static Boolean filter_proc(AEDesc *item, void *info, void *ud, NavFilterModes mode)
{
	g_calls++;
	*(int *) ud = (int) mode;
	return true;
}

// The converter maps the token to the function in ctx; any other pointer is its own function
static void *convert(void *ctx, void *proc)
{
	if (proc != (void *) g_token)
		return proc;
	g_conversions++;
	return ctx;
}

static int expect(const char *what, int ok)
{
	if (!ok)
		printf("FAIL %s: conversions %d, calls %d\n", what, g_conversions, g_calls);
	return !ok;
}

int main(void)
{
	NavCBRec parms = { 0 };
	AEDesc item = { 0 };
	int seen = 0, failures = 0;
	struct MixedModeCallableHook hook;

	hook.callable = convert;

	hook.ctx = (void *) event_proc;
	_MixedModeSetCallableHook(&hook);
	InvokeNavEventUPP(kNavCBStart, &parms, &seen, (NavEventUPP) g_token);
	failures += expect("event token UPP", g_conversions == 1 && g_calls == 1 && seen == kNavCBStart);
	InvokeNavEventUPP(kNavCBTerminate, &parms, &seen, NewNavEventUPP(event_proc));
	failures += expect("event plain UPP", g_calls == 2 && seen == kNavCBTerminate);

	hook.ctx = (void *) preview_proc;
	_MixedModeSetCallableHook(&hook);
	seen = 0;
	failures += expect("preview token UPP", InvokeNavPreviewUPP(&parms, &seen, (NavPreviewUPP) g_token) && g_conversions == 2 && g_calls == 3 && seen == 2);
	seen = 0;
	failures += expect("preview plain UPP", InvokeNavPreviewUPP(&parms, &seen, NewNavPreviewUPP(preview_proc)) && g_calls == 4 && seen == 2);

	hook.ctx = (void *) filter_proc;
	_MixedModeSetCallableHook(&hook);
	seen = 0;
	failures += expect("filter token UPP", InvokeNavObjectFilterUPP(&item, NULL, &seen, kNavFilteringBrowserList, (NavObjectFilterUPP) g_token) && g_conversions == 3 && g_calls == 5 && seen == kNavFilteringBrowserList);
	seen = 0;
	failures += expect("filter plain UPP", InvokeNavObjectFilterUPP(&item, NULL, &seen, kNavFilteringBrowserList, NewNavObjectFilterUPP(filter_proc)) && g_calls == 6 && seen == kNavFilteringBrowserList);

	_MixedModeSetCallableHook(NULL);
	if (failures)
		return 1;
	printf("PASS navigation_upp_invoke\n");
	return 0;
}
#else
int main(void)
{
	printf("SKIP navigation_upp_invoke (32-bit only API)\n");
	return 77;
}
#endif
