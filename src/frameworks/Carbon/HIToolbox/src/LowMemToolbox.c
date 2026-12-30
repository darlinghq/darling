/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

// The low-memory globals of the Toolbox that Carbon keeps as functions (LowMem.h), for the state that HIToolbox holds
#include <Carbon/Carbon.h>
#include "MenusInternal.h"

#ifndef __LP64__

// TheMenu: the ID of the highlighted menu of the menu bar, 0 when none is (Inside Macintosh: Macintosh Toolbox Essentials,
// "Menu Manager", HiliteMenu)
MenuID LMGetTheMenu(void)
{
	return _HIHilitedMenuID();
}

UInt8 LMGetCursorNew(void);
void LMSetCursorNew(UInt8 value);
Handle LMGetQDColors(void);
void LMSetQDColors(Handle value);
SInt16 LMGetScrHRes(void);
void LMSetScrHRes(SInt16 value);
SInt16 LMGetScrVRes(void);
void LMSetScrVRes(SInt16 value);
UInt8 LMGetFractEnable(void);
void LMSetFractEnable(UInt8 value);
extern UInt8 _QDGetFractEnable(void);
extern void _QDSetFractEnable(UInt8 value);
Handle LMGetLastFOND(void);
void LMSetLastFOND(Handle value);
SInt32 LMGetLastSPExtra(void);
void LMSetLastSPExtra(SInt32 value);
Handle LMGetWidthListHand(void);
void LMSetWidthListHand(Handle value);
Ptr LMGetWidthPtr(void);
void LMSetWidthPtr(Ptr value);
Handle LMGetWidthTabHandle(void);
void LMSetWidthTabHandle(Handle value);
UInt8 LMGetWordRedraw(void);
void LMSetWordRedraw(UInt8 value);
SInt16 LMGetKeyThresh(void);
void LMSetKeyThresh(SInt16 value);
SInt16 LMGetKeyRepThresh(void);
void LMSetKeyRepThresh(SInt16 value);
GDHandle LMGetMainDevice(void);
GDHandle LMGetDeviceList(void);
void LMSetTheGDevice(GDHandle value);
UInt32 LMGetCaretTime(void);

// Globals of QuickDraw, the Font Manager and the Event Manager that nothing here reads: each keeps what was set. CursorNew says
// that the cursor changed and is to be drawn again, which the host does by itself. The screen resolution is the 72 dpi of the
// classic screen; the key repeat values are those Mac OS X 10.14.4 answers on a default account.
static UInt8 g_lmCursorNew = 0;
UInt8 LMGetCursorNew(void) { return g_lmCursorNew; }
void LMSetCursorNew(UInt8 value) { g_lmCursorNew = value; }
static Handle g_lmQDColors = NULL;
Handle LMGetQDColors(void) { return g_lmQDColors; }
void LMSetQDColors(Handle value) { g_lmQDColors = value; }
static SInt16 g_lmScrHRes = 72;
SInt16 LMGetScrHRes(void) { return g_lmScrHRes; }
void LMSetScrHRes(SInt16 value) { g_lmScrHRes = value; }
static SInt16 g_lmScrVRes = 72;
SInt16 LMGetScrVRes(void) { return g_lmScrVRes; }
void LMSetScrVRes(SInt16 value) { g_lmScrVRes = value; }
UInt8 LMGetFractEnable(void) { return _QDGetFractEnable(); }
void LMSetFractEnable(UInt8 value) { _QDSetFractEnable(value); }
static Handle g_lmLastFOND = NULL;
Handle LMGetLastFOND(void) { return g_lmLastFOND; }
void LMSetLastFOND(Handle value) { g_lmLastFOND = value; }
static SInt32 g_lmLastSPExtra = 0;
SInt32 LMGetLastSPExtra(void) { return g_lmLastSPExtra; }
void LMSetLastSPExtra(SInt32 value) { g_lmLastSPExtra = value; }
static Handle g_lmWidthListHand = NULL;
Handle LMGetWidthListHand(void) { return g_lmWidthListHand; }
void LMSetWidthListHand(Handle value) { g_lmWidthListHand = value; }
static Ptr g_lmWidthPtr = NULL;
Ptr LMGetWidthPtr(void) { return g_lmWidthPtr; }
void LMSetWidthPtr(Ptr value) { g_lmWidthPtr = value; }
static Handle g_lmWidthTabHandle = NULL;
Handle LMGetWidthTabHandle(void) { return g_lmWidthTabHandle; }
void LMSetWidthTabHandle(Handle value) { g_lmWidthTabHandle = value; }
static UInt8 g_lmWordRedraw = 0;
UInt8 LMGetWordRedraw(void) { return g_lmWordRedraw; }
void LMSetWordRedraw(UInt8 value) { g_lmWordRedraw = value; }
static SInt16 g_lmKeyThresh = 30;
SInt16 LMGetKeyThresh(void) { return g_lmKeyThresh; }
void LMSetKeyThresh(SInt16 value) { g_lmKeyThresh = value; }
static SInt16 g_lmKeyRepThresh = 5;
SInt16 LMGetKeyRepThresh(void) { return g_lmKeyRepThresh; }
void LMSetKeyRepThresh(SInt16 value) { g_lmKeyRepThresh = value; }

GDHandle LMGetMainDevice(void) { return GetMainDevice(); }
GDHandle LMGetDeviceList(void) { return GetDeviceList(); }
void LMSetTheGDevice(GDHandle value) { SetGDevice(value); }
UInt32 LMGetCaretTime(void) { return GetCaretTime(); }

#endif
