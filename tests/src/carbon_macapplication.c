/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "carbon_hiview_check.h"

int main(void)
{
	HIObjectRef application = HIApplicationGetCurrent();
	CHECK(application && HIApplicationGetCurrent() == application);
	CHECK(HIObjectGetEventTarget(application) == GetApplicationEventTarget());
	CHECK(GetApplicationScript() == (ScriptCode) GetScriptManagerVariable(smSysScript));
	Rect bounds = { 0, 0, 4, 4 };
	GWorldPtr world = NULL;
	CHECK(NewGWorld(&world, 32, &bounds, NULL, NULL, 0) == noErr);
	CGImageRef fromPixmap = NULL;
	CHECK(CreateCGImageFromPixMaps(GetGWorldPixMap(world), NULL, &fromPixmap) == noErr && fromPixmap);
	CHECK(CGImageGetWidth(fromPixmap) == 4 && CGImageGetHeight(fromPixmap) == 4);
	CFRelease(fromPixmap);
	DisposeGWorld(world);
#if defined(DARLING)
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, 4, 4, 8, 16, space, (CGBitmapInfo) kCGImageAlphaPremultipliedLast);
	CGColorSpaceRelease(space);
	CHECK(context);
	CGImageRef image = CGBitmapContextCreateImage(context);
	CHECK(image);
	CHECK(SetApplicationDockTileImage(image) == unimpErr);
	CHECK(OverlayApplicationDockTileImage(image) == unimpErr);
	CHECK(RestoreApplicationDockTileImage() == unimpErr);
	CGContextRef dockContext = BeginCGContextForApplicationDockTile();
	CGrafPtr dockPort = BeginQDContextForApplicationDockTile();
	CHECK(!dockContext && !dockPort);
	EndCGContextForApplicationDockTile(dockContext);
	EndQDContextForApplicationDockTile(dockPort);
	CHECK(HISearchWindowShow(CFSTR("test"), 0) == unimpErr);
	CGImageRelease(image);
	CGContextRelease(context);
#endif
	CHECK(HIAboutBox(NULL) == noErr);
	return 0;
}
