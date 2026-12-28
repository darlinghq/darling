/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
*/

#include <DrawSprocket/DrawSprocket.h>
#include <HIToolbox/MacWindows.h>
#include <HIToolbox/Menus.h>
#include <CoreGraphics/CGWindow.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;

#define CHECK(condition, message) do { \
	if (!(condition)) { fprintf(stderr, "FAIL: %s\n", message); failures++; } \
} while (0)

// Whether the window system has the window on the screen: a window of its width (no two windows here have the same) of this process
static Boolean onScreen(WindowRef window)
{
	CFArrayRef list = CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly, kCGNullWindowID);
	Boolean found = false;

	for (CFIndex i = 0; list && i < CFArrayGetCount(list); i++) {
		CFDictionaryRef info = CFArrayGetValueAtIndex(list, i);
		CFNumberRef owner = CFDictionaryGetValue(info, kCGWindowOwnerPID);
		CFDictionaryRef dictionary = CFDictionaryGetValue(info, kCGWindowBounds);
		CGRect frame;
		Rect content;
		SInt32 pid = 0;

		GetWindowBounds(window, kWindowContentRgn, &content);
		if (owner && CFNumberGetValue(owner, kCFNumberSInt32Type, &pid) && pid == getpid() && dictionary &&
			CGRectMakeWithDictionaryRepresentation(dictionary, &frame) && frame.size.width == content.right - content.left)
			found = true;
	}
	if (list)
		CFRelease(list);
	return found;
}

int main(void)
{
	DSpContextAttributes wanted, actual;
	DSpContextReference context = NULL;
	DSpContextState state = kDSpContextState_Inactive;
	DisplayIDType display = 0;
	CGrafPtr front = NULL;
	Boolean busy = true;

	// The final release 2.0.3, as on Mac OS X 10.14.4
	NumVersion version = DSpGetVersion();
	CHECK(version.majorRev == 2 && version.minorAndBugRev == 0x03 && version.stage == finalStage && version.nonRelRev == 0,
		"DrawSprocket is version 2.0.3");

	CHECK(DSpContext_FadeGamma(kDSpEveryContext, 100, NULL) == noErr,
		"fade can apply to every context");

	memset(&wanted, 0, sizeof(wanted));
	wanted.displayWidth = 320;
	wanted.displayHeight = 240;
	wanted.displayDepthMask = kDSpDepthMask_32;
	wanted.backBufferDepthMask = kDSpDepthMask_32;

	CHECK(DSpStartup() == noErr, "startup");
	CHECK(DSpFindBestContextOnDisplayID(&wanted, &context, 7) == noErr, "find context");
	CHECK(context != NULL, "find returns a context");
	if (context) {
		CHECK(DSpContext_Reserve(context, &wanted) == noErr, "reserve context");
		CHECK(DSpContext_SetState(context, kDSpContextState_Active) == noErr, "activate context");
		memset(&actual, 0, sizeof(actual));
		CHECK(DSpContext_GetAttributes(context, &actual) == noErr, "get attributes");
		CHECK(actual.displayWidth == 320 && actual.displayHeight == 240, "attributes preserve dimensions");
		CHECK(DSpContext_GetDisplayID(context, &display) == noErr && display == 7, "get display ID");
		CHECK(DSpContext_GetState(context, &state) == noErr && state == kDSpContextState_Active, "get active state");
		CHECK(DSpContext_IsBusy(context, &busy) == noErr && !busy, "get busy state");
		CHECK(DSpContext_GetFrontBuffer(context, &front) == noErr && front != NULL, "get front buffer");
		CHECK(front && GetWindowFromPort(front) != NULL, "front buffer is a window port");

		// The context covers the displays like a window in front of what was there; what the program opens afterwards is in front of it,
		// an alert too
		Rect bounds = { 40, 60, 140, 260 };
		WindowRef own = NULL, alert = NULL;
		Point sprocket = { -1, -1 }, global = { -2, -2 };
		CGrafPtr port;
		GDHandle device;
		WindowRef cover = GetWindowFromPort(front);

		CHECK(CreateNewWindow(kDocumentWindowClass, kWindowNoAttributes, &bounds, &own) == noErr, "create a window");
		ShowWindow(own);
		BringToFront(own);
		CHECK(IsWindowVisible(own) && FrontWindow() == own && GetNextWindow(own) == cover, "the program's window is the front one");
		CHECK(onScreen(own) && onScreen(cover), "and is shown over the context");
		// drawing into the back buffer and swapping leaves the window where it is
		CHECK(DSpContext_SwapBuffers(context, NULL, NULL) == noErr && onScreen(own) && FrontWindow() == own,
			"a swap with a window open");
		SelectWindow(cover);
		CHECK(!onScreen(own) && onScreen(cover), "the context brought to the front hides it");
		SelectWindow(own);
		CHECK(onScreen(own), "and it comes back when brought to the front");
		SelectWindow(cover);
		bounds.right += 20;
		CHECK(CreateNewWindow(kMovableAlertWindowClass, kWindowNoAttributes, &bounds, &alert) == noErr, "create an alert");
		ShowWindow(alert);
		CHECK(onScreen(alert) && onScreen(cover) && !onScreen(own), "an alert is in front of the context");
		DisposeWindow(alert);

		// The context's window has no updates for the program; one that comes all the same is DrawSprocket's
		EventRecord update = { 0 };
		Rect all = { 0, 0, 10, 10 };

		CHECK(!CheckUpdate(&update) || (WindowRef)update.message == own, "the context asks for no update");
		// CheckUpdate() reports the frontmost window that has an update: the program's own, which has not been drawn yet, must be done with
		BeginUpdate(own);
		EndUpdate(own);
		InvalWindowRect(GetWindowFromPort(front), &all);
		busy = false;
		CHECK(CheckUpdate(&update) && (WindowRef)update.message == GetWindowFromPort(front), "an invalid part of the context");
		CHECK(DSpProcessEvent(&update, &busy) == noErr && busy, "DrawSprocket processes the update of its window");
		CHECK(!CheckUpdate(&update) || (WindowRef)update.message == own, "the update is done");
		update.what = updateEvt;
		update.message = (UInt32)own;
		busy = true;
		CHECK(DSpProcessEvent(&update, &busy) == noErr && !busy, "an update of the program's window is the program's");
		CHECK(DSpProcessEvent(NULL, &busy) == paramErr && DSpProcessEvent(&update, NULL) == paramErr, "DSpProcessEvent without an argument");

		// DSpGetMouse is in global coordinates, also with the port of a window that is not at the origin
		GetGWorld(&port, &device);
		SetPortWindowPort(own);
		GetGlobalMouse(&global);
		CHECK(DSpGetMouse(&sprocket) == noErr && sprocket.h == global.h && sprocket.v == global.v, "the mouse is in global coordinates");
		SetGWorld(port, device);
		CHECK(DSpContext_SetState(context, kDSpContextState_Inactive) == noErr, "make the context inactive");
		CHECK(onScreen(own) && !onScreen(cover), "the display is the program's windows' again");
		CHECK(FrontWindow() == own, "the program's window is in front once the context is inactive");
		DisposeWindow(own);
		CHECK(DSpContext_Release(context) == noErr, "release context");
		CHECK(DSpContext_Dispose(context) == noErr, "dispose context");
	}
	// An active context's display has the depth the context asks for, so the program can write its pixels into the back buffer
	{
		GDHandle main = GetMainDevice();
		short before = (*(*main)->gdPMap)->pixelSize;
		CGrafPtr back = NULL;

		context = NULL;
		wanted.displayDepthMask = wanted.backBufferDepthMask = kDSpDepthMask_16;
		wanted.displayBestDepth = wanted.backBufferBestDepth = 16;
		CHECK(DSpFindBestContext(&wanted, &context) == noErr && context, "find a 16-bit context");
		if (context) {
			CHECK(DSpContext_Reserve(context, &wanted) == noErr, "reserve a 16-bit context");
			CHECK(DSpContext_SetState(context, kDSpContextState_Active) == noErr, "activate it");
			CHECK(DSpContext_GetBackBuffer(context, kDSpBufferKind_Normal, &back) == noErr && back &&
				(*GetPortPixMap(back))->pixelSize == 16, "the back buffer has 16-bit pixels");
			CHECK((*(*main)->gdPMap)->pixelSize == 16, "the display has the context's depth");
			CHECK(!IsMenuBarVisible(), "the menu bar is hidden");
			CHECK(DSpContext_SetState(context, kDSpContextState_Inactive) == noErr, "make it inactive");
			CHECK((*(*main)->gdPMap)->pixelSize == before, "the display has its depth again");
			CHECK(IsMenuBarVisible(), "the menu bar is shown again");
			CHECK(DSpContext_SetState(context, kDSpContextState_Active) == noErr, "activate it again");
			CHECK(DSpContext_Dispose(context) == noErr, "dispose the active context");
			CHECK((*(*main)->gdPMap)->pixelSize == before, "disposing restores the depth");
		}
	}
	// A window from before the context became active stays covered; one opened afterwards is shown
	{
		Rect bounds = { 40, 60, 140, 260 }, later = { 60, 80, 160, 300 };
		WindowRef before = NULL, after = NULL;
		CGrafPtr front = NULL;

		CHECK(CreateNewWindow(kDocumentWindowClass, kWindowNoAttributes, &bounds, &before) == noErr, "a window before the context");
		ShowWindow(before);
		context = NULL;
		wanted.displayDepthMask = wanted.backBufferDepthMask = kDSpDepthMask_32;
		wanted.displayBestDepth = wanted.backBufferBestDepth = 32;
		CHECK(DSpFindBestContext(&wanted, &context) == noErr && context, "find a context");
		if (context) {
			CHECK(DSpContext_Reserve(context, &wanted) == noErr, "reserve it");
			CHECK(DSpContext_SetState(context, kDSpContextState_Active) == noErr, "activate it");
			CHECK(DSpContext_GetFrontBuffer(context, &front) == noErr && !onScreen(before), "the earlier window is covered");
			CHECK(CreateNewWindow(kPlainWindowClass, kWindowNoAttributes, &later, &after) == noErr, "a window while active");
			ShowWindow(after);
			CHECK(onScreen(after) && !onScreen(before), "the later window is shown, the earlier one is not");
			CHECK(DSpContext_Dispose(context) == noErr, "dispose the context");
			CHECK(onScreen(before) && onScreen(after), "both are shown afterwards");
			DisposeWindow(after);
		}
		DisposeWindow(before);
	}
	CHECK(DSpShutdown() == noErr, "shutdown");
	return failures ? 1 : 0;
}
