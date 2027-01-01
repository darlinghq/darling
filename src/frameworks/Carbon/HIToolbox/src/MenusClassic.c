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

// The Menu Manager calls of the 32-bit interface: menus made from Pascal strings, MENU and MBAR
// resources, the menu list handle, MenuKey and the contextual menu. They are built on the menu
// objects of Menus.c and exist only where the 32-bit Menu Manager does.

#include <HIToolbox/Menus.h>
#include "HIToolboxPrivate.h"

#if !__LP64__

#include <HIToolbox/CarbonEventsCore.h>
#include <HIToolbox/Events.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MacMemory.h>
#include <CarbonCore/Resources.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include "MenusInternal.h"
#include "MenuColorTable.h"

enum {
	kMenuResourceType = 'MENU',
	kMenuBarResourceType = 'MBAR',
	kMenuColorResourceType = 'mctb',
};

// The contents of the handle of a menu list: the menus it holds a reference to
struct MenuList
{
	UInt32 count;
	MenuRef menus[1];
};

static CFStringRef copyString(ConstStr255Param string)
{
	if (!string)
		return CFStringCreateWithCString(NULL, "", kCFStringEncodingUTF8);
	return CFStringCreateWithPascalString(NULL, string, kCFStringEncodingMacRoman);
}

// A menu title can be an icon instead of text: five bytes, the number 1 followed by a handle of an icon suite (Inside Macintosh:
// Macintosh Toolbox Essentials, "Menu Manager"). The handle is not text; the icon is not drawn here.
static bool isIconTitle(ConstStr255Param title)
{
	return title && title[0] == 5 && title[1] == 1;
}

static void pascalFromString(CFStringRef string, Str255 out)
{
	if (!CFStringGetPascalString(string, out, 256, kCFStringEncodingMacRoman))
		out[0] = 0;
}

MenuRef NewMenu(MenuID menuID, ConstStr255Param menuTitle)
{
	MenuRef menu = NULL;
	CFStringRef title = copyString(isIconTitle(menuTitle) ? NULL : menuTitle);

	CreateNewMenu(menuID, 0, &menu);
	if (menu)
		SetMenuTitleWithCFString(menu, title);
	CFRelease(title);
	return menu;
}

void DisposeMenu(MenuRef theMenu)
{
	// A menu is disposed of by dropping the reference the creator holds
	if (theMenu)
		CFRelease((CFTypeRef) theMenu);
}

void SetMenuID(MenuRef menu, MenuID menuID)
{
	if (_HIIsMenu(menu))
	{
		// The menu may be in the list of the inserted menus, which finds menus by ID: the ID is
		// the menu's own
		_HILockMenus();
		_HISetMenuID(menu, menuID);
		_HIUnlockMenus();
	}
}

void SetMenuWidth(MenuRef menu, SInt16 width)
{
	if (_HIIsMenu(menu))
		_HISetMenuSize(menu, width, -1);
}

void SetMenuHeight(MenuRef menu, SInt16 height)
{
	if (_HIIsMenu(menu))
		_HISetMenuSize(menu, -1, height);
}

void GetMenuTitle(MenuRef menu, Str255 title)
{
	CFStringRef text = NULL;

	title[0] = 0;
	if (CopyMenuTitleAsCFString(menu, &text) == noErr && text)
	{
		pascalFromString(text, title);
		CFRelease(text);
	}
}

void SetMenuTitle(MenuRef menu, ConstStr255Param title)
{
	// QUIRK: setting an icon title leaves the title text of a menu as it is. Not documented. Evidence: black-box observation on
	// Mac OS X 10.14.4 (tier 2): GetMenuTitle() and CopyMenuTitleAsCFString() give the previous text, and an empty one after
	// NewMenu() with an icon title. Test: tests/src/carbon_menus.c, test_quirk_icon_title
	if (isIconTitle(title))
		return;

	CFStringRef text = copyString(title);

	SetMenuTitleWithCFString(menu, text);
	CFRelease(text);
}

// The item strings of AppendMenu() and InsertMenuItem(): items are separated by a semicolon or a
// return; after the text of an item may come the meta characters ^n (an icon), !c (the mark
// character c), <X (a style: B, I, U, O or S), /c (the command key c) and (, as the first
// character, disables the item. An item with the text "-" is a separator.
struct ParsedItem
{
	CFStringRef text;
	bool disabled;
	bool separator;
	UInt16 mark;
	UInt8 style;
	UInt16 commandKey;
	UInt8 icon;
};

static ItemCount parseItemStrings(ConstStr255Param data, struct ParsedItem* items, ItemCount capacity)
{
	if (!data)
		return 0;

	const unsigned char* bytes = data + 1;
	size_t length = data[0], position = 0;
	ItemCount count = 0;

	while (position <= length && count < capacity)
	{
		struct ParsedItem item;
		char text[256];
		size_t textLength = 0;
		bool started = true;

		memset(&item, 0, sizeof(item));
		while (position < length && bytes[position] != ';' && bytes[position] != '\r')
		{
			unsigned char c = bytes[position];

			if (c == '(' && started && textLength == 0)
			{
				item.disabled = true;
				position++;
				started = false;
				continue;
			}
			started = false;
			if (c == '^' || c == '!' || c == '<' || c == '/')
			{
				// A meta character takes the character after it
				if (position + 1 >= length)
					break;
				unsigned char argument = bytes[position + 1];

				switch (c)
				{
					case '!': item.mark = argument; break;
					case '^': item.icon = (UInt8) (argument - '0'); break;
					case '/': item.commandKey = argument; break;
					case '<':
						switch (argument)
						{
							case 'B': item.style |= 1; break;
							case 'I': item.style |= 2; break;
							case 'U': item.style |= 4; break;
							case 'O': item.style |= 8; break;
							case 'S': item.style |= 16; break;
							default: break;
						}
						break;
					default: break;
				}
				position += 2;
				continue;
			}
			text[textLength++] = (char) c;
			position++;
		}
		item.text = CFStringCreateWithBytes(NULL, (const UInt8*) text, textLength, kCFStringEncodingMacRoman, false);
		item.separator = textLength == 1 && text[0] == '-';
		items[count++] = item;
		position++;   // the separator character
		if (position > length)
			break;
	}
	return count;
}

static void insertParsed(MenuRef menu, const struct ParsedItem* parsed, ItemCount afterItem)
{
	MenuItemAttributes attributes = 0;

	if (parsed->separator)
		attributes |= kMenuItemAttrSeparator;
	if (parsed->disabled)
		attributes |= kMenuItemAttrDisabled;
	InsertMenuItemTextWithCFString(menu, parsed->text, (MenuItemIndex) afterItem, attributes, 0);
	if (afterItem >= CountMenuItems(menu))
		afterItem = CountMenuItems(menu) - 1;
	MenuItemIndex index = (MenuItemIndex) (afterItem + 1);

	if (parsed->mark)
		SetItemMark(menu, index, parsed->mark);
	if (parsed->style)
		SetItemStyle(menu, index, parsed->style);
	if (parsed->icon)
		SetItemIcon(menu, index, parsed->icon);
	if (parsed->commandKey)
		SetMenuItemCommandKey(menu, index, false, parsed->commandKey);
}

void AppendMenu(MenuRef menu, ConstStr255Param data)
{
	struct ParsedItem items[64];
	ItemCount count = parseItemStrings(data, items, 64);

	for (ItemCount i = 0; i < count; i++)
	{
		insertParsed(menu, &items[i], CountMenuItems(menu));
		CFRelease(items[i].text);
	}
}

void InsertMenuItem(MenuRef theMenu, ConstStr255Param itemString, MenuItemIndex afterItem)
{
	struct ParsedItem items[64];
	ItemCount count = parseItemStrings(itemString, items, 64);
	ItemCount after = afterItem > CountMenuItems(theMenu) ? CountMenuItems(theMenu) : afterItem;

	// QUIRK: the items of the string are inserted one after the other right after the item, so they end up
	// in the reverse order: "A;B" after item 1 gives item 1, B, A. Not documented. Evidence: black-box
	// observation on macOS 10.14.4 (i386) (tier 2).
	// Test: test_quirk_insert_menu_item_reverses_items in tests/src/carbon_menus.c
	for (ItemCount i = 0; i < count; i++)
	{
		insertParsed(theMenu, &items[i], after);
		CFRelease(items[i].text);
	}
}

OSStatus AppendMenuItemText(MenuRef menu, ConstStr255Param inString)
{
	CFStringRef text = copyString(inString);
	MenuItemIndex index = 0;
	OSStatus status = AppendMenuItemTextWithCFString(menu, text, 0, 0, &index);

	CFRelease(text);
	if (status == noErr)
		_HIMenuItemSetPascalText(menu, index, inString);
	return status;
}

OSStatus InsertMenuItemText(MenuRef menu, ConstStr255Param inString, MenuItemIndex afterItem)
{
	CFStringRef text = copyString(inString);
	ItemCount after = afterItem > CountMenuItems(menu) ? CountMenuItems(menu) : afterItem;
	OSStatus status = InsertMenuItemTextWithCFString(menu, text, afterItem, 0, 0);

	CFRelease(text);
	if (status == noErr)
		_HIMenuItemSetPascalText(menu, (MenuItemIndex) (after + 1), inString);
	return status;
}

void SetMenuItemText(MenuRef theMenu, MenuItemIndex item, ConstStr255Param itemString)
{
	_HIMenuItemSetPascalText(theMenu, item, itemString);
}

void GetMenuItemText(MenuRef theMenu, MenuItemIndex item, Str255 itemString)
{
	_HIMenuItemGetPascalText(theMenu, item, itemString);
}

void SetItemCmd(MenuRef theMenu, MenuItemIndex item, CharParameter cmdChar)
{
	SetMenuItemCommandKey(theMenu, item, false, (UInt16) (cmdChar & 0xff));
}

void GetItemCmd(MenuRef theMenu, MenuItemIndex item, CharParameter* cmdChar)
{
	UInt16 key = 0;

	if (cmdChar && GetMenuItemCommandKey(theMenu, item, false, &key) == noErr)
	{
		UInt8 form = _HIMenuItemFormCode(theMenu, item);

		*cmdChar = (CharParameter) (_HIMenuItemHasSubmenuByMark(theMenu, item) ? hMenuCmd : form ? form : key);
	}
}

UInt32 MenuKey(CharParameter ch)
{
	struct EventRecord event;

	memset(&event, 0, sizeof(event));
	event.what = keyDown;
	event.message = (unsigned long) (ch & charCodeMask);
	event.modifiers = cmdKey;

	UInt32 choice = MenuEvent(&event);

	// The title of the menu is highlighted until the application takes the highlight off
	if (choice)
		HiliteMenu((MenuID) (choice >> 16));
	return choice;
}

OSStatus ContextualMenuSelect(MenuRef inMenu, Point inGlobalLocation, Boolean inReserved, UInt32 inHelpType, ConstStr255Param inHelpItemString, const void* inSelection, UInt32* outUserSelectionType, SInt16* outMenuID, UInt16* outMenuItem)
{
	enum { kCMNothingSelected = 1, kCMMenuItemSelected = 2 };

	if (!_HIIsMenu(inMenu))
		return paramErr;

	UInt32 choice = PopUpMenuSelect(inMenu, inGlobalLocation.v, inGlobalLocation.h, 0);

	if (outUserSelectionType)
		*outUserSelectionType = choice ? kCMMenuItemSelected : kCMNothingSelected;
	if (outMenuID)
		*outMenuID = choice ? (SInt16) (choice >> 16) : 0;
	if (outMenuItem)
		*outMenuItem = choice ? (UInt16) (choice & 0xffff) : 0;
	return noErr;
}

// ---------------------------------------------------------------------------------------
// Menu bars made of resources
// ---------------------------------------------------------------------------------------

#ifndef __LP64__
// RegisterMenuDefinition() binds the ID of an 'MDEF' resource to a menu definition function, for the menus that GetMenu() makes from a
// 'MENU' resource naming that ID (the reference: Mac OS X does not keep custom definitions in resources)
static struct { SInt16 resourceID; MenuDefUPP proc; } *g_definitions;
static size_t g_definitionCount;
static pthread_mutex_t g_definitionLock = PTHREAD_MUTEX_INITIALIZER;

OSStatus RegisterMenuDefinition(SInt16 inResID, MenuDefSpecPtr inDefSpec)
{
	OSStatus status = noErr;

	if (inDefSpec && inDefSpec->defType != kMenuDefProcPtr)
		return unimpErr;
	pthread_mutex_lock(&g_definitionLock);
	size_t at = 0;

	while (at < g_definitionCount && g_definitions[at].resourceID != inResID)
		at++;
	if (!inDefSpec || !inDefSpec->u.defProc)
	{
		if (at < g_definitionCount)
			g_definitions[at] = g_definitions[--g_definitionCount];
	}
	else if (at < g_definitionCount)
		g_definitions[at].proc = inDefSpec->u.defProc;
	else
	{
		void* grown = realloc(g_definitions, (g_definitionCount + 1) * sizeof(*g_definitions));

		if (!grown)
			status = memFullErr;
		else
		{
			g_definitions = grown;
			g_definitions[g_definitionCount].resourceID = inResID;
			g_definitions[g_definitionCount++].proc = inDefSpec->u.defProc;
		}
	}
	pthread_mutex_unlock(&g_definitionLock);
	return status;
}

static MenuDefUPP registeredDefinition(SInt16 resourceID)
{
	MenuDefUPP proc = NULL;

	pthread_mutex_lock(&g_definitionLock);
	for (size_t i = 0; i < g_definitionCount; i++)
	{
		if (g_definitions[i].resourceID == resourceID)
			proc = g_definitions[i].proc;
	}
	pthread_mutex_unlock(&g_definitionLock);
	return proc;
}
#endif

static bool readInt16(const UInt8* data, size_t size, size_t offset, SInt16* out)
{
	if (offset + 2 > size)
		return false;
	*out = (SInt16) ((data[offset] << 8) | data[offset + 1]);
	return true;
}

// ---------------------------------------------------------------------------------------
// The menu color information table (MenuColorTable.h) and MenuChoice
// ---------------------------------------------------------------------------------------

_Static_assert(sizeof(MCEntry) == sizeof(struct MCTableEntry), "MCEntry and the table's entry are the same record");

// The application's table: made at the first use, as InitMenus makes it, with the entries of 'mctb' 0
static Handle g_colors;
static UInt32 g_colorsSeed = 1;
static pthread_mutex_t g_colorsLock = PTHREAD_MUTEX_INITIALIZER;
static SInt16 g_menuBarProc;
static SInt32 g_menuChoice;

static struct MCTableEntry* tableEntries(void)
{
	return (struct MCTableEntry*) *g_colors;
}

// Room for count entries and the last one
static bool resizeColors(size_t count)
{
	SetHandleSize(g_colors, (Size) ((count + 1) * sizeof(struct MCTableEntry)));
	return MemError() == noErr;
}

static void setEntry(const struct MCTableEntry* entry)
{
	size_t count = mcTableCount(tableEntries());

	if (count + 1 >= kMCTableMaxEntries || !resizeColors(count + 1))
		return;
	mcTableSet(tableEntries(), &count, *entry);
	resizeColors(count);
	g_colorsSeed++;
}

// An 'mctb' resource: the count, then the entries, big-endian
static void addColorResource(SInt16 resourceID)
{
	Handle resource = GetResource(kMenuColorResourceType, resourceID);

	if (!resource)
		return;

	long size = GetHandleSize(resource);
	SInt16 count = 0;

	if (size >= 2 && readInt16((const UInt8*) *resource, (size_t) size, 0, &count))
	{
		for (SInt16 i = 0; i < count; i++)
		{
			SInt16 words[sizeof(struct MCTableEntry) / 2];
			size_t at = 2 + (size_t) i * sizeof(words);
			bool complete = true;

			for (size_t w = 0; w < sizeof(words) / 2; w++)
				complete = complete && readInt16((const UInt8*) *resource, (size_t) size, at + 2 * w, &words[w]);
			if (!complete)
				break;
			struct MCTableEntry entry;

			memcpy(&entry, words, sizeof(entry));
			setEntry(&entry);
		}
	}
	ReleaseResource(resource);
}

// Called with g_colorsLock held
static bool haveColors(void)
{
	if (g_colors)
		return true;
	g_colors = NewHandle((Size) sizeof(struct MCTableEntry));
	if (!g_colors)
		return false;
	mcTableTerminate(tableEntries(), 0);
	addColorResource(0);
	return true;
}

// The entries of the table up to the last one replace the application's table
static void replaceColors(const struct MCTableEntry* entries, size_t count)
{
	if (!haveColors() || !resizeColors(count))
		return;
	memmove(tableEntries(), entries, count * sizeof(*entries));
	mcTableTerminate(tableEntries(), count);
	g_colorsSeed++;
}

void _HIResetMenuColors(void)
{
	pthread_mutex_lock(&g_colorsLock);
	if (haveColors())
	{
		replaceColors(tableEntries(), 0);
		addColorResource(0);
	}
	pthread_mutex_unlock(&g_colorsLock);
}

void _HIDeleteMenuColors(MenuID menuID)
{
	pthread_mutex_lock(&g_colorsLock);
	if (g_colors)
	{
		size_t count = mcTableCount(tableEntries()), before = count;

		mcTableDeleteMenu(tableEntries(), &count, menuID);
		if (count != before)
		{
			resizeColors(count);
			g_colorsSeed++;
		}
	}
	pthread_mutex_unlock(&g_colorsLock);
}

bool _HIMenuColor(MenuID menuID, MenuItemIndex item, int part, RGBColor* color)
{
	uint16_t rgb[3];
	bool found = false;

	pthread_mutex_lock(&g_colorsLock);
	if (haveColors())
		found = mcTableColor(tableEntries(), menuID, (int16_t) item, (enum MCTablePart) part, rgb);
	pthread_mutex_unlock(&g_colorsLock);
	if (found)
	{
		color->red = rgb[0];
		color->green = rgb[1];
		color->blue = rgb[2];
	}
	return found;
}

UInt32 _HIMenuColorsSeed(void)
{
	return g_colorsSeed;
}

// The entries of the table and the last one, at most capacity of them; the number there are
size_t _HIMenuColorsCopy(void* entries, size_t capacity)
{
	size_t count = 0;

	pthread_mutex_lock(&g_colorsLock);
	if (haveColors())
	{
		count = mcTableCount(tableEntries()) + 1;
		if (entries && capacity)
			memcpy(entries, tableEntries(), (count < capacity ? count : capacity) * sizeof(struct MCTableEntry));
	}
	pthread_mutex_unlock(&g_colorsLock);
	return count;
}

void _HIMenuColorsReplace(const void* entries, size_t count)
{
	pthread_mutex_lock(&g_colorsLock);
	replaceColors((const struct MCTableEntry*) entries, count);
	pthread_mutex_unlock(&g_colorsLock);
}

MCTableHandle GetMCInfo(void)
{
	Handle copy = NULL;

	pthread_mutex_lock(&g_colorsLock);
	if (haveColors())
	{
		copy = g_colors;
		if (HandToHand(&copy) != noErr)
			copy = NULL;
	}
	pthread_mutex_unlock(&g_colorsLock);
	return (MCTableHandle) copy;
}

void SetMCInfo(MCTableHandle menuCTbl)
{
	if (!menuCTbl || !*menuCTbl)
		return;

	const struct MCTableEntry* entries = (const struct MCTableEntry*) *menuCTbl;
	size_t size = (size_t) GetHandleSize((Handle) menuCTbl) / sizeof(*entries);
	size_t count = 0;

	while (count < size && count + 1 < kMCTableMaxEntries && entries[count].id != kMCTableLastID)
		count++;
	pthread_mutex_lock(&g_colorsLock);
	replaceColors(entries, count);
	pthread_mutex_unlock(&g_colorsLock);
}

void DisposeMCInfo(MCTableHandle menuCTbl)
{
	if (menuCTbl)
		DisposeHandle((Handle) menuCTbl);
}

// The pointer is into the table: it is good until the table changes
MCEntryPtr GetMCEntry(MenuID menuID, SInt16 menuItem)
{
	MCEntryPtr entry = NULL;

	pthread_mutex_lock(&g_colorsLock);
	if (haveColors())
		entry = (MCEntryPtr) mcTableFind(tableEntries(), menuID, menuItem);
	pthread_mutex_unlock(&g_colorsLock);
	return entry;
}

void SetMCEntries(SInt16 numEntries, MCTablePtr menuCEntries)
{
	if (!menuCEntries)
		return;
	pthread_mutex_lock(&g_colorsLock);
	if (haveColors())
		for (SInt16 i = 0; i < numEntries; i++)
		{
			// (copied first: the record may be in the table, which moves as it grows)
			struct MCTableEntry entry;

			memcpy(&entry, &menuCEntries[i], sizeof(entry));
			setEntry(&entry);
		}
	pthread_mutex_unlock(&g_colorsLock);
}

void DeleteMCEntries(MenuID menuID, SInt16 menuItem)
{
	pthread_mutex_lock(&g_colorsLock);
	if (haveColors())
	{
		size_t count = mcTableCount(tableEntries());

		mcTableDelete(tableEntries(), &count, menuID, menuItem);
		resizeColors(count);
		g_colorsSeed++;
	}
	pthread_mutex_unlock(&g_colorsLock);
}

void _HISetMenuChoice(MenuID menuID, MenuItemIndex item)
{
	g_menuChoice = (SInt32) (((UInt32) (UInt16) menuID << 16) | item);
}

SInt32 MenuChoice(void)
{
	return g_menuChoice;
}

// The resource ID of the menu bar definition function, the 'MBDF' resource. The menu bar is drawn by Darling's own
// code whatever it is.
void InitProcMenu(SInt16 resID)
{
	g_menuBarProc = resID;
}

// A 'MENU' resource: the menu ID, the width and height, the definition procedure (ID and a filler),
// a 32-bit mask of the enabled items (bit 0 is the menu, bit n the item n), the title, then for
// each item its text, an icon number, the command key, the mark and the style; an empty text ends
// the list.
static MenuRef menuFromResourceData(const UInt8* data, size_t size)
{
	SInt16 id, width, height;
	size_t position = 14;

	if (!readInt16(data, size, 0, &id) || !readInt16(data, size, 2, &width) || !readInt16(data, size, 4, &height) || size < 15)
		return NULL;

	UInt32 enableFlags = ((UInt32) data[10] << 24) | ((UInt32) data[11] << 16) | ((UInt32) data[12] << 8) | data[13];
	size_t titleLength = data[position];

	if (position + 1 + titleLength > size)
		return NULL;

	Str255 title;

	memcpy(title, data + position, titleLength + 1);
	MenuRef menu = NewMenu(id, title);

	if (!menu)
		return NULL;
#ifndef __LP64__
	SInt16 definitionID;

	if (readInt16(data, size, 6, &definitionID) && definitionID != 0)
	{
		MenuDefUPP proc = registeredDefinition(definitionID);

		if (proc)
		{
			MenuDefSpec spec = { kMenuDefProcPtr, { proc } };

			SetMenuDefinition(menu, &spec);
		}
	}
#endif
	position += 1 + titleLength;
	if (!(enableFlags & 1))
		DisableMenuItem(menu, 0);
	for (MenuItemIndex item = 1; position < size && data[position] != 0; item++)
	{
		size_t length = data[position];

		if (position + 1 + length + 4 > size)
			break;

		Str255 text;
		UInt8 icon, key, mark, style;

		memcpy(text, data + position, length + 1);
		icon = data[position + 1 + length];
		key = data[position + 1 + length + 1];
		mark = data[position + 1 + length + 2];
		style = data[position + 1 + length + 3];
		position += 1 + length + 4;

		CFStringRef string = copyString(text);
		bool separator = length == 1 && text[1] == '-';

		AppendMenuItemTextWithCFString(menu, string, separator ? kMenuItemAttrSeparator : 0, 0, NULL);
		CFRelease(string);
		if (icon)
			SetItemIcon(menu, item, icon);
		if (key)
			SetMenuItemCommandKey(menu, item, false, key);
		if (mark)
			SetItemMark(menu, item, mark);
		if (style)
			SetItemStyle(menu, item, style);
		if (!separator && item < 32 && !(enableFlags & (1u << item)))
			DisableMenuItem(menu, item);
	}
	return menu;
}

MenuRef GetMenu(SInt16 resourceID)
{
	Handle resource = GetResource(kMenuResourceType, resourceID);

	if (!resource)
		return NULL;

	long size = GetHandleSize(resource);
	MenuRef menu = size > 0 ? menuFromResourceData((const UInt8*) *resource, (size_t) size) : NULL;

	ReleaseResource(resource);
	if (menu)
	{
		// GetMenu adds the entries of the 'mctb' resource with the menu's resource ID
		pthread_mutex_lock(&g_colorsLock);
		if (haveColors())
			addColorResource(resourceID);
		pthread_mutex_unlock(&g_colorsLock);
	}
	return menu;
}

Boolean IsShowContextualMenuEvent(EventRef inEvent)
{
	if (!inEvent || GetEventClass(inEvent) != kEventClassMouse || GetEventKind(inEvent) != kEventMouseDown)
		return false;

	EventMouseButton button = kEventMouseButtonPrimary;
	UInt32 modifiers = 0;

	GetEventParameter(inEvent, kEventParamMouseButton, typeMouseButton, NULL, sizeof(button), NULL, &button);
	GetEventParameter(inEvent, kEventParamKeyModifiers, typeUInt32, NULL, sizeof(modifiers), NULL, &modifiers);
	return button == kEventMouseButtonSecondary || (button == kEventMouseButtonPrimary && (modifiers & controlKey));
}

Handle _HINewMenuListHandle(MenuRef* menus, ItemCount count)
{
	Handle list = NewHandle((long) (sizeof(UInt32) + count * sizeof(MenuRef)));

	if (!list)
		return NULL;
	struct MenuList* contents = (struct MenuList*) *list;

	contents->count = (UInt32) count;
	for (ItemCount i = 0; i < count; i++)
		contents->menus[i] = menus[i];
	return list;
}

Handle GetNewMBar(SInt16 menuBarID)
{
	Handle resource = GetResource(kMenuBarResourceType, menuBarID);

	if (!resource)
		return NULL;

	long size = GetHandleSize(resource);
	SInt16 count = 0;
	Handle list = NULL;

	if (size >= 2 && readInt16((const UInt8*) *resource, (size_t) size, 0, &count) && count >= 0)
	{
		// The new menu list comes with a new color table
		_HIResetMenuColors();
		MenuRef* menus = calloc((size_t) count + 1, sizeof(MenuRef));
		ItemCount made = 0;

		for (SInt16 i = 0; menus && i < count; i++)
		{
			SInt16 id;

			if (!readInt16((const UInt8*) *resource, (size_t) size, 2 + 2 * (size_t) i, &id))
				break;
			MenuRef menu = GetMenu(id);

			if (menu)
				menus[made++] = menu;
		}
		list = _HINewMenuListHandle(menus, made);
		free(menus);
	}
	ReleaseResource(resource);
	return list;
}

Handle GetMenuBar(void)
{
	MenuRef* menus;
	ItemCount count = _HICopyMenuBarMenus(&menus);
	Handle list = _HINewMenuListHandle(menus, count);

	// The menus' references move to the list.
	if (!list)
	{
		for (ItemCount i = 0; i < count; i++)
			ReleaseMenu(menus[i]);
	}
	free(menus);
	return list;
}

static struct MenuList* menuListOf(MenuBarHandle list)
{
	if (!list || !*list)
		return NULL;

	Size length = GetHandleSize(list);
	struct MenuList* contents = (struct MenuList*) *list;

	if (length < (Size) offsetof(struct MenuList, menus) ||
		contents->count > (length - offsetof(struct MenuList, menus)) / sizeof(MenuRef))
		return NULL;
	return contents;
}

OSStatus DuplicateMenuBar(MenuBarHandle inMbar, MenuBarHandle* outMbar)
{
	if (!outMbar)
		return paramErr;
	*outMbar = NULL;

	struct MenuList* contents = menuListOf(inMbar);

	if (!contents)
		return paramErr;
	MenuBarHandle copy = _HINewMenuListHandle(contents->menus, contents->count);

	if (!copy)
		return memFullErr;
	for (UInt32 i = 0; i < contents->count; i++)
		RetainMenu(contents->menus[i]);
	*outMbar = copy;
	return noErr;
}

OSStatus DisposeMenuBar(MenuBarHandle inMbar)
{
	struct MenuList* contents = menuListOf(inMbar);

	if (!contents)
		return paramErr;
	for (UInt32 i = 0; i < contents->count; i++)
		ReleaseMenu(contents->menus[i]);
	DisposeHandle(inMbar);
	return noErr;
}

void SetMenuBar(Handle menuList)
{
	if (!menuList)
		return;

	struct MenuList* contents = (struct MenuList*) *menuList;
	UInt32 count = contents->count;

	// (not ClearMenuBar(), which also empties the color table that GetNewMBar made for these menus)
	_HIRemoveMenuBarMenus();
	for (UInt32 i = 0; i < count; i++)
		InsertMenu(contents->menus[i], 0);
}

#endif

// ---------------------------------------------------------------------------------------
// The standard menu definition's drawing, for a classic program that calls 'MDEF' 0 (Classic/classic_menus.c): into the
// current port, from the items of a menu record (per item: the text as a Pascal string, the icon number, the keyboard
// equivalent, the mark and the style; a zero byte after the last one)
// ---------------------------------------------------------------------------------------

#ifndef __LP64__
enum { kStandardRow = 16 };

static Rect standardRow(const Rect* menu, short item)
{
	short top = (short) (menu->top + (item - 1) * kStandardRow);

	return (Rect) { top, menu->left, (short) (top + kStandardRow), menu->right };
}

void _HIStandardMenuInvertItem(const Rect* menu, short item)
{
	Rect row = standardRow(menu, item);

	InvertRect(&row);
}

void _HIStandardMenuDrawItems(const UInt8* items, size_t length, UInt32 enableFlags, const Rect* menu)
{
	static const Pattern gray = { { 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55 } };
	const UInt8 *p = items, *end = items + length;
	GrafPtr port;
	PenState pen;

	GetPort(&port);
	short font = GetPortTextFont(port), size = GetPortTextSize(port), mode = GetPortTextMode(port);
	Style face = GetPortTextFace(port);

	GetPenState(&pen);
	TextFont(0);
	TextSize(0);
	TextMode(srcOr);
	for (short n = 1; p < end && p[0] != 0 && p + 1 + p[0] + 4 <= end; n++, p += 1 + p[0] + 4)
	{
		const UInt8* q = p + 1 + p[0];
		UInt8 key = q[1], mark = q[2];
		Rect row = standardRow(menu, n);

		if (row.top >= menu->bottom)
			break;
		PenNormal();
		if (p[1] == '-')
		{
			PenPat(&gray);
			MoveTo(row.left, row.top + kStandardRow / 2);
			LineTo(row.right - 1, row.top + kStandardRow / 2);
			continue;
		}
		TextFace(0);
		// A keyboard equivalent of $1B to $1F is no character: a submenu or the script or icon form of the item
		if (mark && key != 0x1B)
		{
			MoveTo(row.left + 2, row.top + 12);
			DrawChar(mark);
		}
		if (key && (key < 0x1B || key > 0x1F))
		{
			MoveTo(row.right - 26, row.top + 12);
			DrawChar(0x11);	// the command symbol of the system font
			DrawChar(key);
		}
		TextFace(q[3]);
		MoveTo(row.left + 14, row.top + 12);
		DrawString(p);
		if (!(enableFlags & 1) || (n < 32 && !(enableFlags >> n & 1)))
		{
			PenPat(&gray);
			PenMode(patBic);
			PaintRect(&row);
		}
	}
	SetPenState(&pen);
	TextFont(font);
	TextSize(size);
	TextMode(mode);
	TextFace(face);
}
#endif
