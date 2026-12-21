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

// InvokeMenuDefUPP (Macintosh Toolbox Essentials, Menu Manager, "The Menu Definition Procedure"; Inside Macintosh: PowerPC
// System Software, Mixed Mode Manager) must run a program's UPP through the Mixed Mode converter: a PowerPC program's UPP is
// a transition vector, not code. The UPP here is a token only the converter maps to a function, so a direct call jumps into the
// token's bytes. The menu definition API exists for 32-bit programs only. Hand-run under Darling: no CI builds tests/src.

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
static short g_message;
static short *g_item;

static void definition(short message, MenuRef menu, Rect *menuRect, Point hitPt, short *whichItem)
{
	g_calls++;
	g_message = message;
	g_item = whichItem;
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
	Rect rect = { 0, 0, 0, 0 };
	Point hit = { 0, 0 };
	short item = 0;
	struct MixedModeCallableHook hook = { (void *) definition, convert };
	int failures = 0;

	_MixedModeSetCallableHook(&hook);
	InvokeMenuDefUPP(kMenuSizeMsg, NULL, &rect, hit, &item, (MenuDefUPP) g_token);
	if (g_conversions != 1 || g_calls != 1 || g_message != kMenuSizeMsg || g_item != &item)
	{
		printf("FAIL token UPP: conversions %d, calls %d\n", g_conversions, g_calls);
		failures++;
	}

	// A plain function pointer is its own callable pointer
	InvokeMenuDefUPP(kMenuDrawMsg, NULL, &rect, hit, &item, NewMenuDefUPP(definition));
	if (g_calls != 2 || g_message != kMenuDrawMsg)
	{
		printf("FAIL plain UPP: calls %d\n", g_calls);
		failures++;
	}

	// NULL is not called
	InvokeMenuDefUPP(kMenuSizeMsg, NULL, &rect, hit, &item, NULL);
	if (g_calls != 2)
	{
		printf("FAIL NULL UPP was called\n");
		failures++;
	}

	_MixedModeSetCallableHook(NULL);
	if (failures)
		return 1;
	printf("PASS menu_def_invoke\n");
	return 0;
}
#else
int main(void)
{
	printf("SKIP menu_def_invoke (32-bit only API)\n");
	return 77;
}
#endif
