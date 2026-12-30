/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include <QD/Quickdraw.h>
#include <CoreGraphics/CoreGraphicsPrivate.h>
#include <limits.h>
#include <math.h>
#include <string.h>

static ComponentInstance gCursorComponent;
static CFRunLoopTimerRef gCursorTimer;
static Boolean gHasPosition;
static Point gPosition;
static CFAbsoluteTime gNextFrame;
static CFTimeInterval gFrameInterval;

static OSErr callCursor(ComponentInstance ci, SInt16 selector, const long *argument)
{
	if (!ci)
		return paramErr;
	struct {
		ComponentParameters call;
		long instance;
	} request = {0};
	request.call.what = selector;
	if (argument) {
		request.call.paramSize = sizeof(*argument);
		request.call.params[0] = *argument;
		request.instance = (long) ci;
	} else {
		request.call.params[0] = (long) ci;
	}
	return (OSErr) CallComponentDispatch(&request.call);
}

static short coordinate(CGFloat value)
{
	return (short) fmax(SHRT_MIN, fmin(SHRT_MAX, round(value)));
}

static void cursorTimer(CFRunLoopTimerRef timer, void *context)
{
	ComponentInstance cursor = gCursorComponent;
	if (!cursor)
		return;
	CGPoint position;
	if (CGSGetCurrentCursorLocation(CGSMainConnectionID(), &position) == noErr) {
		Point point = {coordinate(position.y), coordinate(position.x)};
		if (!gHasPosition || point.h != gPosition.h || point.v != gPosition.v) {
			gPosition = point;
			gHasPosition = true;
			long packed;
			memcpy(&packed, &point, sizeof(point));
			callCursor(cursor, kCursorComponentMove, &packed);
		}
	}
	CFAbsoluteTime now = CFAbsoluteTimeGetCurrent();
	if (cursor == gCursorComponent && gFrameInterval > 0 && now >= gNextFrame) {
		gNextFrame = now + gFrameInterval;
		callCursor(cursor, kCursorComponentAnimate, NULL);
	}
}

static void updateCursorTimer(ComponentInstance cursor, const CursorInfo *info)
{
	if (gCursorTimer) {
		CFRunLoopTimerInvalidate(gCursorTimer);
		CFRelease(gCursorTimer);
		gCursorTimer = NULL;
	}
	gHasPosition = false;
	gFrameInterval = 0;
	if (!cursor)
		return;
	// GUESS: the animation interval is expressed in TickCount units.
	if ((info->capabilities & cursorDoesAnimate) && info->animateDuration > 0)
		gFrameInterval = info->animateDuration / 60.0;
	CFAbsoluteTime now = CFAbsoluteTimeGetCurrent();
	gNextFrame = now + gFrameInterval;
	gCursorTimer = CFRunLoopTimerCreate(NULL, now, 1.0 / 60, 0, 0, cursorTimer, NULL);
	if (gCursorTimer)
		CFRunLoopAddTimer(CFRunLoopGetMain(), gCursorTimer, kCFRunLoopCommonModes);
}

OSErr OpenCursorComponent(Component c, ComponentInstance *ci)
{
	if (!c || !ci)
		return paramErr;
	*ci = NULL;
	ComponentDescription description;
	OSErr status = GetComponentInfo(c, &description, NULL, NULL, NULL);
	if (status != noErr)
		return status;
	if (description.componentType != kCursorComponentType)
		return paramErr;
	ComponentInstance instance;
	status = OpenAComponent(c, &instance);
	if (status != noErr)
		return status;
	status = callCursor(instance, kCursorComponentInit, NULL);
	if (status != noErr)
		CloseComponent(instance);
	else
		*ci = instance;
	return status;
}

OSErr CloseCursorComponent(ComponentInstance ci)
{
	if (!ci)
		return paramErr;
	if (ci == gCursorComponent) {
		OSErr status = SetCursorComponent(NULL);
		if (status != noErr)
			return status;
	}
	return CloseComponent(ci);
}

OSErr SetCursorComponent(ComponentInstance ci)
{
	if (ci == gCursorComponent)
		return noErr;
	CursorInfo info = { .version = kCursorComponentsVersion };
	if (ci) {
		long destination = (long) &info;
		OSErr status = callCursor(ci, kCursorComponentGetInfo, &destination);
		if (status != noErr)
			return status;
		long mode = kRenderCursorInSoftware;
		status = callCursor(ci, kCursorComponentSetOutputMode, &mode);
		if (status != noErr)
			return status;
	}
	ComponentInstance old = gCursorComponent;
	if (old) {
		OSErr status = callCursor(old, kCursorComponentErase, NULL);
		if (status != noErr)
			return status;
	}
	if (ci) {
		OSErr status = callCursor(ci, kCursorComponentDraw, NULL);
		if (status != noErr) {
			if (old)
				callCursor(old, kCursorComponentDraw, NULL);
			return status;
		}
	}
	gCursorComponent = ci;
	updateCursorTimer(ci, &info);
	return noErr;
}

OSErr CursorComponentChanged(ComponentInstance ci)
{
	OSErr status = callCursor(ci, kCursorComponentReconfigure, NULL);
	if (status == noErr && ci == gCursorComponent) {
		CursorInfo info = { .version = kCursorComponentsVersion };
		long destination = (long) &info;
		status = callCursor(ci, kCursorComponentGetInfo, &destination);
		if (status == noErr) {
			updateCursorTimer(ci, &info);
			status = callCursor(ci, kCursorComponentDraw, NULL);
		}
	}
	return status;
}

OSErr CursorComponentSetData(ComponentInstance ci, long data)
{
	return callCursor(ci, kCursorComponentSetData, &data);
}
#endif
