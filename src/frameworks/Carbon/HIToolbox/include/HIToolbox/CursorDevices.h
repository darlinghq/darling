/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Cursor Device Manager (Inside Macintosh: Devices, "Cursor Device Manager"): the pointing devices that move the cursor. Darling has one,
   the pointer of the window system; CrsrDevNextDevice walks the list of it and CrsrDevMoveTo moves the cursor as that device does. 32-bit only. */
#ifndef HITOOLBOX_CURSORDEVICES_H
#define HITOOLBOX_CURSORDEVICES_H

#include <CoreServices/CoreServices.h>

#ifdef __cplusplus
extern "C" {
#endif

#if !__LP64__
struct CursorDevice;
typedef struct CursorDevice CursorDevice;
typedef CursorDevice* CursorDevicePtr;

/* the device after *ourDevice in the list, or the first when *ourDevice is NIL; NIL at the end */
OSErr CrsrDevNextDevice(CursorDevicePtr* ourDevice);
/* the cursor goes to the global coordinates (absX, absY) */
OSErr CrsrDevMoveTo(CursorDevicePtr ourDevice, long absX, long absY);
#endif

#ifdef __cplusplus
}
#endif

#endif
