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
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(condition, message) do { \
	if (!(condition)) { fprintf(stderr, "FAIL: %s\n", message); failures++; } \
} while (0)

int main(void)
{
	DSpContextAttributes wanted, actual;
	DSpContextReference context = NULL;
	DSpContextState state = kDSpContextState_Inactive;
	DisplayIDType display = 0;
	CGrafPtr front = NULL;
	Boolean busy = true;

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
		CHECK(DSpContext_Release(context) == noErr, "release context");
		CHECK(DSpContext_Dispose(context) == noErr, "dispose context");
	}
	CHECK(DSpShutdown() == noErr, "shutdown");
	return failures ? 1 : 0;
}
