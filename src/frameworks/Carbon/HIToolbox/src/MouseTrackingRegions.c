/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#if !__LP64__
#include <HIToolbox/CarbonEvents.h>
#include <HIToolbox/MacWindows.h>
#include <CarbonCore/MacErrors.h>
#include <stdlib.h>
#include "HIToolboxInternal.h"

struct OpaqueMouseTrackingRef {
	MouseTrackingRef next;
	WindowRef window;
	RgnHandle region, clip;
	MouseTrackingOptions options;
	MouseTrackingRegionID id;
	void* refCon;
	EventTargetRef notify;
	unsigned references;
	bool inside, enabled;
};

// Tracking regions, like their windows, are used by the UI thread.
static MouseTrackingRef regions;

static bool isRegion(MouseTrackingRef region)
{
	for (MouseTrackingRef current = regions; current; current = current->next)
	{
		if (current == region)
			return true;
	}
	return false;
}

static RgnHandle copyRegion(RgnHandle original)
{
	if (!original)
		return NULL;
	RgnHandle copy = NewRgn();
	if (copy)
		CopyRgn(original, copy);
	return copy;
}

OSStatus CreateMouseTrackingRegion(WindowRef inWindow, RgnHandle inRegion, RgnHandle inClip, MouseTrackingOptions inOptions,
	MouseTrackingRegionID inID, void* inRefCon, EventTargetRef inTargetToNotify, MouseTrackingRef* outTrackingRef)
{
	if (!outTrackingRef)
		return paramErr;
	*outTrackingRef = NULL;
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	if (!inRegion || (inOptions & ~kMouseTrackingOptionsGlobalClip))
		return paramErr;

	MouseTrackingRef tracking = calloc(1, sizeof(*tracking));
	if (!tracking)
		return memFullErr;

	tracking->region = copyRegion(inRegion);
	tracking->clip = copyRegion(inClip);
	if (!tracking->region || (inClip && !tracking->clip))
	{
		if (tracking->region)
			DisposeRgn(tracking->region);
		if (tracking->clip)
			DisposeRgn(tracking->clip);
		free(tracking);
		return memFullErr;
	}
	tracking->window = inWindow;
	tracking->options = inOptions;
	tracking->id = inID;
	tracking->refCon = inRefCon;
	tracking->notify = inTargetToNotify;
	tracking->references = 1;
	// GUESS: begin tracking on the next pointer event, initially outside.
	tracking->enabled = true;
	tracking->next = regions;
	regions = tracking;
	*outTrackingRef = tracking;
	return noErr;
}

OSStatus RetainMouseTrackingRegion(MouseTrackingRef inMouseRef)
{
	if (!isRegion(inMouseRef))
		return paramErr;
	inMouseRef->references++;
	return noErr;
}

static void releaseRegion(MouseTrackingRef* link)
{
	MouseTrackingRef region = *link;
	if (--region->references)
		return;
	*link = region->next;
	DisposeRgn(region->region);
	if (region->clip)
		DisposeRgn(region->clip);
	free(region);
}

OSStatus ReleaseMouseTrackingRegion(MouseTrackingRef inMouseRef)
{
	for (MouseTrackingRef* link = &regions; *link; link = &(*link)->next)
	{
		if (*link == inMouseRef)
		{
			releaseRegion(link);
			return noErr;
		}
	}
	return paramErr;
}

static void replaceClip(MouseTrackingRef tracking, RgnHandle clip)
{
	if (tracking->clip)
		DisposeRgn(tracking->clip);
	tracking->clip = clip;
}

OSStatus ChangeMouseTrackingRegion(MouseTrackingRef inMouseRef, RgnHandle inRegion, RgnHandle inClip)
{
	if (!isRegion(inMouseRef) || !inRegion)
		return paramErr;
	RgnHandle clip = copyRegion(inClip);
	if (inClip && !clip)
		return memFullErr;
	CopyRgn(inRegion, inMouseRef->region);
	replaceClip(inMouseRef, clip);
	return noErr;
}

OSStatus ClipMouseTrackingRegion(MouseTrackingRef inMouseRef, RgnHandle inRegion)
{
	if (!isRegion(inMouseRef))
		return paramErr;
	RgnHandle clip = copyRegion(inRegion);
	if (inRegion && !clip)
		return memFullErr;
	replaceClip(inMouseRef, clip);
	return noErr;
}

OSStatus GetMouseTrackingRegionID(MouseTrackingRef inMouseRef, MouseTrackingRegionID* outID)
{
	if (!isRegion(inMouseRef) || !outID)
		return paramErr;
	*outID = inMouseRef->id;
	return noErr;
}

OSStatus GetMouseTrackingRegionRefCon(MouseTrackingRef inMouseRef, void** outRefCon)
{
	if (!isRegion(inMouseRef) || !outRefCon)
		return paramErr;
	*outRefCon = inMouseRef->refCon;
	return noErr;
}

OSStatus MoveMouseTrackingRegion(MouseTrackingRef inMouseRef, SInt16 deltaH, SInt16 deltaV, RgnHandle inClip)
{
	if (!isRegion(inMouseRef))
		return paramErr;
	RgnHandle clip = copyRegion(inClip);
	if (inClip && !clip)
		return memFullErr;
	OffsetRgn(inMouseRef->region, deltaH, deltaV);
	if (inClip)
		replaceClip(inMouseRef, clip);
	return noErr;
}

OSStatus SetMouseTrackingRegionEnabled(MouseTrackingRef inMouseRef, Boolean inEnabled)
{
	if (!isRegion(inMouseRef))
		return paramErr;
	inMouseRef->enabled = inEnabled != 0;
	if (!inEnabled)
		inMouseRef->inside = false;
	return noErr;
}

static bool matchesWindow(MouseTrackingRef region, WindowRef window, OSType signature)
{
	return region->window == window && region->id.signature == signature;
}

OSStatus ClipWindowMouseTrackingRegions(WindowRef inWindow, OSType inSignature, RgnHandle inClip)
{
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	for (MouseTrackingRef region = regions; region; region = region->next)
	{
		if (!matchesWindow(region, inWindow, inSignature))
			continue;
		OSStatus status = ClipMouseTrackingRegion(region, inClip);
		if (status != noErr)
			return status;
	}
	return noErr;
}

OSStatus MoveWindowMouseTrackingRegions(WindowRef inWindow, OSType inSignature, SInt16 deltaH, SInt16 deltaV, RgnHandle inClip)
{
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	for (MouseTrackingRef region = regions; region; region = region->next)
	{
		if (!matchesWindow(region, inWindow, inSignature))
			continue;
		OSStatus status = MoveMouseTrackingRegion(region, deltaH, deltaV, inClip);
		if (status != noErr)
			return status;
	}
	return noErr;
}

OSStatus SetWindowMouseTrackingRegionsEnabled(WindowRef inWindow, OSType inSignature, Boolean inEnabled)
{
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	for (MouseTrackingRef region = regions; region; region = region->next)
	{
		if (matchesWindow(region, inWindow, inSignature))
			SetMouseTrackingRegionEnabled(region, inEnabled);
	}
	return noErr;
}

OSStatus ReleaseWindowMouseTrackingRegions(WindowRef inWindow, OSType inSignature)
{
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	for (MouseTrackingRef* link = &regions; *link;)
	{
		MouseTrackingRef region = *link;
		if (matchesWindow(region, inWindow, inSignature))
			releaseRegion(link);
		if (*link == region)
			link = &region->next;
	}
	return noErr;
}

void _HIForgetMouseRegions(WindowRef window)
{
	for (MouseTrackingRef* link = &regions; *link;)
	{
		MouseTrackingRef region = *link;
		if (region->window == window)
		{
			region->window = NULL;
			region->inside = region->enabled = false;
			releaseRegion(link);
		}
		if (*link == region)
			link = &region->next;
	}
}

void _HITrackMouseRegions(WindowRef window, HIPoint global, EventTime time)
{
	if (!regions)
		return;
	Rect content;
	if (window && GetWindowBounds(window, kWindowContentRgn, &content) != noErr)
		window = NULL;
	Point screen = { (short) global.y, (short) global.x };
	Point local = window ? (Point) { screen.v - content.top, screen.h - content.left } : (Point) { 0, 0 };
	CFMutableArrayRef changed = CFArrayCreateMutable(NULL, 0, NULL);
	if (!changed)
		return;

	for (MouseTrackingRef region = regions; region; region = region->next)
	{
		Point clipPoint = region->options & kMouseTrackingOptionsGlobalClip ? screen : local;
		bool inside = window && region->window == window && region->enabled && PtInRgn(local, region->region) &&
			(!region->clip || PtInRgn(clipPoint, region->clip));
		if (inside != region->inside)
		{
			region->inside = inside;
			region->references++;
			CFArrayAppendValue(changed, region);
		}
	}
	for (CFIndex i = 0; i < CFArrayGetCount(changed); i++)
	{
		MouseTrackingRef region = (MouseTrackingRef) CFArrayGetValueAtIndex(changed, i);
		WindowRef owner = region->window;
		EventRef event;
		if (owner && region->enabled && CreateEvent(NULL, kEventClassMouse,
			region->inside ? kEventMouseEntered : kEventMouseExited, time, 0, &event) == noErr)
		{
			SetEventParameter(event, kEventParamMouseTrackingRef, typeMouseTrackingRef, sizeof(region), &region);
			SetEventParameter(event, kEventParamWindowRef, typeWindowRef, sizeof(owner), &owner);
			SetEventParameter(event, kEventParamMouseLocation, typeHIPoint, sizeof(global), &global);
			EventTargetRef target = region->notify ? region->notify : GetWindowEventTarget(owner);
			SendEventToEventTarget(event, target);
			ReleaseEvent(event);
		}
		ReleaseMouseTrackingRegion(region);
	}
	CFRelease(changed);
}
#endif
