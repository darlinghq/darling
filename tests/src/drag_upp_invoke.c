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

// InvokeDragTrackingHandlerUPP, InvokeDragReceiveHandlerUPP, InvokeDragSendDataUPP, InvokeDragInputUPP, InvokeDragDrawingUPP
// (Macintosh Toolbox Essentials, Drag Manager)
// must run a program's UPP through the Mixed Mode converter: a PowerPC program's UPP is a transition vector, not code
// (Inside Macintosh: PowerPC System Software, Mixed Mode Manager). The token UPP here is mapped to a function only by the
// converter, so a direct call jumps into the token's bytes. Hand-run under Darling: no CI builds tests/src.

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

static OSErr tracking(DragTrackingMessage m, WindowRef w, void *r, DragRef d) { g_calls++; return 11; }
static OSErr receive(WindowRef w, void *r, DragRef d) { g_calls++; return 12; }
static OSErr sendData(FlavorType t, void *r, DragItemRef i, DragRef d) { g_calls++; return 13; }
static OSErr input(Point *m, SInt16 *mod, void *r, DragRef d) { g_calls++; return 14; }
static OSErr drawing(DragRegionMessage m, RgnHandle s, Point so, RgnHandle h, Point ho, void *r, DragRef d) { g_calls++; return 15; }

int main(void)
{
	Point pt = { 0, 0 };
	SInt16 mod = 0;

	CHECK("tracking", tracking, InvokeDragTrackingHandlerUPP(kDragTrackingEnterWindow, NULL, NULL, NULL, (DragTrackingHandlerUPP) g_token),
		InvokeDragTrackingHandlerUPP(kDragTrackingEnterWindow, NULL, NULL, NULL, NewDragTrackingHandlerUPP(tracking)), 11);
	CHECK("receive", receive, InvokeDragReceiveHandlerUPP(NULL, NULL, NULL, (DragReceiveHandlerUPP) g_token),
		InvokeDragReceiveHandlerUPP(NULL, NULL, NULL, NewDragReceiveHandlerUPP(receive)), 12);
	CHECK("send data", sendData, InvokeDragSendDataUPP(0, NULL, 0, NULL, (DragSendDataUPP) g_token),
		InvokeDragSendDataUPP(0, NULL, 0, NULL, NewDragSendDataUPP(sendData)), 13);
	CHECK("input", input, InvokeDragInputUPP(&pt, &mod, NULL, NULL, (DragInputUPP) g_token),
		InvokeDragInputUPP(&pt, &mod, NULL, NULL, NewDragInputUPP(input)), 14);
	CHECK("drawing", drawing, InvokeDragDrawingUPP(0, NULL, pt, NULL, pt, NULL, NULL, (DragDrawingUPP) g_token),
		InvokeDragDrawingUPP(0, NULL, pt, NULL, pt, NULL, NULL, NewDragDrawingUPP(drawing)), 15);

	_MixedModeSetCallableHook(NULL);
	if (g_failures)
		return 1;
	printf("PASS drag_upp_invoke\n");
	return 0;
}
