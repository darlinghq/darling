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

// InvokeAEIdleUPP and InvokeAEFilterUPP (Inside Macintosh: Interapplication Communication, Apple Event Manager, AESend)
// must run a program's UPP through the Mixed Mode converter: a PowerPC program's UPP is a transition vector, not code
// (Inside Macintosh: PowerPC System Software, Mixed Mode Manager). The token UPP here is mapped to a function only by the
// converter, so a direct call jumps into the token's bytes. Hand-run under Darling: no CI builds tests/src.

#ifndef __LP64__
struct MixedModeCallableHook
{
	void *ctx;
	void *(*callable)(void *ctx, void *proc);
};
void _MixedModeSetCallableHook(const struct MixedModeCallableHook *hook);

static char g_token[16];
static int g_conversions;
static int g_calls;
static int g_failures;

static void *convert(void *ctx, void *proc)
{
	if (proc != (void *) g_token)
		return proc;
	g_conversions++;
	return ctx;
}

// The token UPP maps to fn through the converter exactly once and fn runs once; fn's own pointer is called without conversion
#define CHECK(name, fn, expr, plain, want) do { \
	struct MixedModeCallableHook chk_h = { (void *) (fn), convert }; \
	int chk_c = g_conversions, chk_k = g_calls; \
	_MixedModeSetCallableHook(&chk_h); \
	long chk_r = (long) (expr); \
	if (chk_r != (want) || g_conversions != chk_c + 1 || g_calls != chk_k + 1) \
	{ \
		printf("FAIL %s token: result %ld, conversions %d, calls %d\n", name, chk_r, g_conversions - chk_c, g_calls - chk_k); \
		g_failures++; \
	} \
	chk_c = g_conversions; chk_k = g_calls; \
	chk_r = (long) (plain); \
	if (chk_r != (want) || g_conversions != chk_c || g_calls != chk_k + 1) \
	{ \
		printf("FAIL %s plain: result %ld, conversions %d, calls %d\n", name, chk_r, g_conversions - chk_c, g_calls - chk_k); \
		g_failures++; \
	} \
} while (0)

static Boolean idle(EventRecord *e, SInt32 *sleep, void *rgn) { g_calls++; return true; }
static Boolean filter(EventRecord *e, SInt32 id, AETransactionID t, const AEAddressDesc *sender) { g_calls++; return true; }

int main(void)
{
	EventRecord event = { 0 };
	SInt32 sleep = 0;

	CHECK("idle", idle, InvokeAEIdleUPP(&event, &sleep, NULL, (AEIdleUPP) g_token), InvokeAEIdleUPP(&event, &sleep, NULL, NewAEIdleUPP(idle)), 1);
	CHECK("filter", filter, InvokeAEFilterUPP(&event, 0, 0, NULL, (AEFilterUPP) g_token), InvokeAEFilterUPP(&event, 0, 0, NULL, NewAEFilterUPP(filter)), 1);

	_MixedModeSetCallableHook(NULL);
	if (g_failures)
		return 1;
	printf("PASS ae_idle_filter_invoke\n");
	return 0;
}
#else
int main(void)
{
	printf("SKIP ae_idle_filter_invoke (ClassicEvents.c is 32-bit only in Darling)\n");
	return 77;
}
#endif
