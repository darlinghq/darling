/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Lubos Dolezel */
/* See CursorDevices.h. */
#ifndef __LP64__

#include <HIToolbox/CursorDevices.h>

#include <CoreGraphics/CGDirectDisplay.h>
#include <CoreGraphics/CGRemoteOperation.h>

/* the one device: the pointer of the window system. A program holds the pointer and gives it back; it reads none of its fields. */
struct CursorDevice {
	long reserved[4];
};

static CursorDevice g_pointer;

OSErr CrsrDevNextDevice(CursorDevicePtr* ourDevice)
{
	if (!ourDevice)
		return paramErr;
	*ourDevice = *ourDevice == NULL ? &g_pointer : NULL;
	return noErr;
}

OSErr CrsrDevMoveTo(CursorDevicePtr ourDevice, long absX, long absY)
{
	if (ourDevice != &g_pointer)
		return paramErr;
	return CGWarpMouseCursorPosition(CGPointMake((CGFloat) absX, (CGFloat) absY)) == kCGErrorSuccess ? noErr : paramErr;
}

#endif
