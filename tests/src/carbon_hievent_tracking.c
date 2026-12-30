/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "carbon_hiview_check.h"

int main(void)
{
	CFArrayRef keys = NULL;
	CHECK(CopyServicesMenuCommandKeys(&keys) == noErr && keys && CFGetTypeID(keys) == CFArrayGetTypeID());
	CFRelease(keys);
	Rect bounds = { 0, 0, 60, 90 };
	WindowRef window = NULL;
	CHECK(CreateNewWindow(kDocumentWindowClass, kWindowCompositingAttribute, &bounds, &window) == noErr);
	RgnHandle area = NewRgn(), clip = NewRgn();
	CHECK(area && clip);
	SetRectRgn(area, 0, 0, 20, 20);
	SetRectRgn(clip, 3, 5, 21, 22);

	MouseTrackingRef tracking = NULL;
	MouseTrackingRegionID id = { 'tstR', 1 }, returned;
	int data = 7;
	CHECK(CreateMouseTrackingRegion(window, area, clip, kMouseTrackingOptionsLocalClip, id, &data,
		GetWindowEventTarget(window), &tracking) == noErr && tracking);
	CHECK(RetainMouseTrackingRegion(tracking) == noErr);
	CHECK(GetMouseTrackingRegionID(tracking, &returned) == noErr && id.signature == returned.signature && id.id == returned.id);
	void* refCon = NULL;
	CHECK(GetMouseTrackingRegionRefCon(tracking, &refCon) == noErr && refCon == &data);
	CHECK(ChangeMouseTrackingRegion(tracking, area, NULL) == noErr);
	CHECK(ClipMouseTrackingRegion(tracking, clip) == noErr);
	CHECK(MoveMouseTrackingRegion(tracking, 2, -2, NULL) == noErr);
	CHECK(SetMouseTrackingRegionEnabled(tracking, false) == noErr);
	CHECK(ClipWindowMouseTrackingRegions(window, id.signature, clip) == noErr);
	CHECK(MoveWindowMouseTrackingRegions(window, id.signature, -2, 2, NULL) == noErr);
	CHECK(SetWindowMouseTrackingRegionsEnabled(window, id.signature, true) == noErr);
	CHECK(ReleaseMouseTrackingRegion(tracking) == noErr);
	CHECK(ReleaseWindowMouseTrackingRegions(window, id.signature) == noErr);

	EventRef event = NULL;
	EventTime before = GetLastUserEventTime();
	CHECK(CreateEvent(NULL, kEventClassMouse, kEventMouseUp, 0, kEventAttributeUserEvent, &event) == noErr);
	HIPoint location = CGPointMake(6, 8);
	UInt32 modifiers = 0;
	CHECK(SetEventParameter(event, kEventParamMouseLocation, typeHIPoint, sizeof(location), &location) == noErr);
	CHECK(SetEventParameter(event, kEventParamKeyModifiers, typeUInt32, sizeof(modifiers), &modifiers) == noErr);
	CHECK(IsEventInMask(event, mUpMask) && !IsEventInMask(event, keyDownMask));

	FlushEventQueue(GetCurrentEventQueue());
	CHECK(PostEventToQueue(GetCurrentEventQueue(), event, kEventPriorityHigh) == noErr);
	Boolean wasInside = true;
	MouseTrackingResult result;
	CHECK(TrackMouseRegion((GrafPtr) -1, area, &wasInside, &result) == noErr);
	CHECK(result == kMouseTrackingMouseUp && GetLastUserEventTime() >= before);
	ReleaseEvent(event);
	DisposeRgn(clip);
	DisposeRgn(area);
	DisposeWindow(window);
	return 0;
}
