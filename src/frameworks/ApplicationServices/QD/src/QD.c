/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <QD/QD.h>
#ifndef __LP64__
#include "QDPortPrivate.h"
#endif
#include <ATS/ATS.h>
#include <stdlib.h>
#include <stdio.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CGDirectDisplay.h>
#include <CoreGraphics/CGSCursor.h>
#include <CoreGraphics/CGEvent.h>
#include <pthread.h>
#include <stdbool.h>

static int verbose = 0;

__attribute__((constructor))
static void initme(void) {
    verbose = getenv("STUB_VERBOSE") != NULL;
}

// Cursor visibility is a level: every HideCursor, and every ShieldCursor, is balanced by a ShowCursor. The levels that
// hid the cursor of the display (CGDisplayHideCursor) are kept in the order they were made, so that a ShowCursor undoes
// the last of them as macOS does; a ShieldCursor that the cursor was not in leaves the cursor visible and is a level
// that hid nothing (it only asks for the cursor to go away when the mouse moves, see ShieldCursor).
enum { kCursorLevels = 256 };
static pthread_mutex_t gCursorLock = PTHREAD_MUTEX_INITIALIZER;
static unsigned char gCursorHidesDisplay[kCursorLevels];
static int gCursorLevel;       // the levels not yet balanced, those beyond kCursorLevels count as hiding the display

static void pushCursorLevel(bool hidesDisplay)
{
    pthread_mutex_lock(&gCursorLock);
    if (gCursorLevel < kCursorLevels)
        gCursorHidesDisplay[gCursorLevel] = hidesDisplay;
    gCursorLevel++;
    pthread_mutex_unlock(&gCursorLock);
}

// Takes the last level off; whether it hid the display's cursor. Without a level the answer is yes, as the display
// call has always been made.
static bool popCursorLevel(void)
{
    bool hid = true;
    pthread_mutex_lock(&gCursorLock);
    if (gCursorLevel > 0) {
        gCursorLevel--;
        hid = gCursorLevel >= kCursorLevels || gCursorHidesDisplay[gCursorLevel];
    }
    pthread_mutex_unlock(&gCursorLock);
    return hid;
}

void HideCursor(void)
{
    pushCursorLevel(true);
    CGDisplayHideCursor(CGMainDisplayID());
}

void ShowCursor(void)
{
    if (popCursorLevel())
        CGDisplayShowCursor(CGMainDisplayID());
}

// Resets the hide level to zero, so the cursor is visible again however many HideCursor calls
// were outstanding, and makes the cursor the arrow again.
void InitCursor(void)
{
#ifndef __LP64__
    QDSelectCursor(NULL, NULL, (Point) {0, 0});
#else
    CGSCursorSetCurrent(NULL);
#endif
    while (true) {
        pthread_mutex_lock(&gCursorLock);
        bool more = gCursorLevel > 0;
        pthread_mutex_unlock(&gCursorLock);
        if (!more)
            break;
        if (popCursorLevel())
            CGDisplayShowCursor(CGMainDisplayID());
    }
}

#ifndef __LP64__
// Hides the cursor while it is in the rectangle (32-bit only, as on macOS). The rectangle is in the coordinates of a
// port whose boundary rectangle has its upper left corner at offsetPt, or in global ones with (0, 0), so it is moved by
// -offsetPt as LocalToGlobal does. The call is one level of cursor hiding, which ShowCursor balances. A cursor that is not in
// the rectangle stays visible while the mouse does not move and goes away when it moves (as ObscureCursor).
// What this does for the mouse not moving and a rectangle that the cursor leaves later, which macOS keeps checking, is
// not done: the position is looked at once, at the call.
void ShieldCursor(const Rect *shieldRect, Point offsetPt)
{
    if (!shieldRect)
        return;
    Rect global = *shieldRect;
    OffsetRect(&global, (short) -offsetPt.h, (short) -offsetPt.v);
    bool inside = false;
    CGEventRef event = CGEventCreate(NULL);
    if (event) {
        CGPoint where = CGEventGetLocation(event);
        CFRelease(event);
        Point mouse = {(short) where.y, (short) where.x};
        inside = PtInRect(mouse, &global);
    }
    if (inside) {
        HideCursor();
    } else {
        pushCursorLevel(false);
        ObscureCursor();
    }
}
#endif

#ifdef __LP64__
// QuickDraw's devices are 32-bit only; QDDevices.c has the real ones.
static uint32_t gFakeScreenDevice;

GDHandle DMGetFirstScreenDevice(Boolean a)
{
    if (verbose) puts("STUB: DMGetFirstScreenDevice called");
	return (GDHandle)&gFakeScreenDevice;
}

GDHandle DMGetNextScreenDevice (GDHandle a, Boolean b)
{
    if (verbose) puts("STUB: DMGetNextScreenDevice called");
	return (GDHandle)0;
}

GDHandle GetMainDevice()
{
    if (verbose) puts("STUB: GetMainDevice called");
	return (GDHandle)0;
}

CGDirectDisplayID QDGetCGDirectDisplayID(GDHandle a)
{
    if (verbose) puts("STUB: QDGetCGDirectDisplayID called");
	return (CGDirectDisplayID)(uintptr_t) a;
}
#endif

// The Font Manager's font numbers and the ATS font references are the same numbers: the fonts are those of ATS (the font
// registry of ATSFonts.c), which Font Manager calls refer to.
FMFont FMGetFontFromATSFontRef(ATSFontRef a)
{
	return (FMFont) a;
}

ATSFontRef FMGetATSFontRefFromFont(FMFont a)
{
	return (ATSFontRef) a;
}
