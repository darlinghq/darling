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

#ifndef HITOOLBOX_MENUS_INTERNAL_H
#define HITOOLBOX_MENUS_INTERNAL_H

// The interface between the Menu Manager objects (Menus.c) and the code that shows and tracks them
// (MenuTracking.c). Not installed.

#include <HIToolbox/Menus.h>
#include <HIToolbox/CarbonEventsCore.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

struct HIMenuItemInfo
{
	CFStringRef title;
	MenuCommand command;
	MenuItemAttributes attributes;
	UInt8 modifiers;
	UInt16 commandKey;
	SInt16 glyph;
	UInt16 mark;
	MenuRef submenu;
	UInt32 indent;
	UInt8 style;
	SInt16 iconID;          // SetItemIcon()
	UInt8 iconType;         // SetMenuItemIconHandle()
	Handle icon;
	UInt8 formCode;         // $1C to $1F in the place of the command key (SetItemCmd), or 0
};

UInt8 _HIMenuItemFormCode(MenuRef menu, MenuItemIndex index);
CFTypeID _HIMenuGetTypeID(void);
// Pascal text of items in the item's text encoding (the 32-bit calls SetMenuItemText and GetMenuItemText)
void _HIMenuItemSetPascalText(MenuRef menu, MenuItemIndex index, ConstStr255Param text);
void _HIMenuItemGetPascalText(MenuRef menu, MenuItemIndex index, Str255 text);
#if !__LP64__
struct OpaqueControlRef* _HIMenuContentView(MenuRef menu);
void _HISetMenuContentView(MenuRef menu, struct OpaqueControlRef* view);
void _HIClearMenuViewOwner(struct OpaqueControlRef* view);
#endif
bool _HIIsMenu(MenuRef menu);
void _HILockMenus(void);
void _HIUnlockMenus(void);
ItemCount _HIMenuItemCount(MenuRef menu);
void _HIMenuStandardSize(MenuRef menu, SInt16* width, SInt16* height);
void _HIMenuGetItem(MenuRef menu, MenuItemIndex index, struct HIMenuItemInfo* info);
CFStringRef _HIMenuTitle(MenuRef menu);
// The title's width that _HIClassicScreenSetMenuTitleWidth() has set, or 0, and the place of the first title
SInt16 _HIMenuClassicTitleWidth(MenuRef menu);
SInt16 _HIClassicScreenMenuBarStart(void);
Boolean _HIMenuIsEnabled(MenuRef menu);
MenuAttributes _HIMenuAttributes(MenuRef menu);
void _HISetMenuID(MenuRef menu, MenuID menuID);
void _HISetMenuSize(MenuRef menu, SInt16 width, SInt16 height);
bool _HIMenuContains(MenuRef menu, MenuRef inner);
MenuID _HIHilitedMenuID(void);
#if !__LP64__
// The menu definition function of the application that draws the menu (SetMenuDefinition), NULL for the standard one
MenuDefUPP _HIMenuDefinition(MenuRef menu);

// The menu color information table (MenusClassic.c): a new table (ClearMenuBar, GetNewMBar), the entries of a deleted
// menu, the color of a part of a menu (enum MCTablePart of MenuColorTable.h; false for the standard color), and for
// the classic environment the entries (the last one included) and a number that changes with them
void _HIResetMenuColors(void);
void _HIDeleteMenuColors(MenuID menuID);
bool _HIMenuColor(MenuID menuID, MenuItemIndex item, int part, RGBColor* color);
UInt32 _HIMenuColorsSeed(void);
size_t _HIMenuColorsCopy(void* entries, size_t capacity);
void _HIMenuColorsReplace(const void* entries, size_t count);
// What MenuChoice returns, set as the pointer moves over the menus
void _HISetMenuChoice(MenuID menuID, MenuItemIndex item);
#endif
// ClearMenuBar() without the menu color table
void _HIRemoveMenuBarMenus(void);

// The menu bar menus, retained; the caller releases every one and frees the array
ItemCount _HICopyMenuBarMenus(MenuRef** outMenus);
// The inserted menus that are not in the menu bar (submenus and pop-up menus), retained in the same way
ItemCount _HICopyHierarchicalMenus(MenuRef** outMenus);

// The menu events and the command of an item
OSStatus _HISendMenuEvent(UInt32 kind, MenuRef menu, MenuItemIndex item, bool forKeyEvent, bool firstOpen);
void _HIUpdateMenuItems(MenuRef menu, bool forKeyEvent);
OSStatus _HIProcessMenuCommand(MenuRef menu, MenuItemIndex item);
OSStatus _HIHandleKeyEquivalent(EventRef event);

// The handle of a menu list that holds the menus (their references move to it)
Handle _HINewMenuListHandle(MenuRef* menus, ItemCount count);

// Called when the menu bar list or a menu changed: what is on screen is brought up to date by the
// next DrawMenuBar(), as in the Menu Manager of old
void _HIMenuBarChanged(void);
// Brings the menu bar window, if one is shown, up to date (the visibility or the highlight changed)
void _HIRedrawMenuBar(void);
// FlashMenuBar of the classic screen's menu bar (MenuTracking.m); false when the classic screen is off
bool _HIFlashMenuBarOnScreen(MenuID menuID);
OSStatus _HIHandleMenuBarMouseDown(EventRef event);

// The menu bar drawn as a strip inside the windows that can carry one (see MenuTracking.m). Whether the
// strips are wanted now: the policy is the one of AppKit (DarlingMenuBarStyle), the menu bar has been drawn and
// is visible, and has menus.
bool _HIMenuStripsWanted(void);
// Whether only the main window carries the strip (DarlingMenuBarStyle other than window), rather than each window
// that can carry one
bool _HIMenuStripsMainWindowOnly(void);
// With the strip in the main window only: whether the Window Manager has a window for it (the main window, or the
// last main window while it is still shown), and whether that window was just made main. True when the strip goes
// to it, false when it goes to a window of another framework of the process (AppKit), whose window was made main
// more recently.
bool _HIMenuStripGoesToMainWindow(bool haveWindow, bool madeMain);
// The windows made or shown, hidden or ended, or the menu bar changed: the windows take or give up their strips and
// the menu bar window follows.
void _HIMenuStripsChanged(void);
// The application became the active one: it owns the menu bar from now on
void _HIMenuBarActivated(void);
void _HIMenuChanged(MenuRef menu);
#if !__LP64__
void _HIRedrawTrackingMenu(MenuRef menu);
#endif
// The menu is a Window menu: the list of the application's windows is kept at the end of it (or after the
// list markers of the standard Window menu), made when the menu opens
void _HIMenuMakeWindowMenu(MenuRef menu);

#ifdef __cplusplus
}
#endif

#if !__LP64__
enum { kHIMenuBalloonCreator = 'DrHM', kHIMenuBalloonStatesTag = 'blns' };
#endif

#endif
