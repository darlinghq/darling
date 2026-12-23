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

#ifndef HITOOLBOX_MENU_COLOR_TABLE_H
#define HITOOLBOX_MENU_COLOR_TABLE_H

// The menu color information table (Inside Macintosh: Macintosh Toolbox Essentials, Menu Manager, "The Menu Color
// Information Table Record"): an array of MCEntry records that ends with an entry whose menu ID is -99. This is the
// logic on the array, without the handle that holds it, so that it can be tested on its own. All fields are in the
// byte order of the host. Not installed.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum {
	kMCTableLastID = -99,
	kMCTableAllItems = -98,
	// more entries than a table of a program has: the limit of a walk that looks for the last entry
	kMCTableMaxEntries = 8192,
};

// The layout of MCEntry
struct MCTableEntry
{
	int16_t id, item;
	uint16_t rgb[4][3];
	int16_t reserved;
};
_Static_assert(sizeof(struct MCTableEntry) == 30, "an MCEntry is 30 bytes");

// The parts of a menu that have a color
enum MCTablePart {
	kMCPartTitle,       // a menu's title in the menu bar
	kMCPartBar,         // the menu bar
	kMCPartMenu,        // the background of a menu
	kMCPartMark,
	kMCPartText,
	kMCPartKey,
};

// The entries before the last one
static inline size_t mcTableCount(const struct MCTableEntry* table)
{
	size_t count = 0;

	while (count < kMCTableMaxEntries && table[count].id != kMCTableLastID)
		count++;
	return count;
}

static inline void mcTableTerminate(struct MCTableEntry* table, size_t count)
{
	memset(&table[count], 0, sizeof(table[count]));
	table[count].id = kMCTableLastID;
}

static inline struct MCTableEntry* mcTableFind(struct MCTableEntry* table, int16_t id, int16_t item)
{
	for (size_t i = 0; i < kMCTableMaxEntries && table[i].id != kMCTableLastID; i++)
		if (table[i].id == id && table[i].item == item)
			return &table[i];
	return NULL;
}

// Adds the entry, or updates the one with the same menu ID and item. The table has room for *count + 2 entries (the
// added one and the last). An entry with the ID of the last entry is not an entry.
static inline void mcTableSet(struct MCTableEntry* table, size_t* count, struct MCTableEntry entry)
{
	if (entry.id == kMCTableLastID)
		return;
	const struct MCTableEntry* bar = mcTableFind(table, 0, 0);

	// "Menu Color Information Table Record": the menu bar color of a title entry is that of the menu bar entry if
	// there is one, and the menu background of an item entry is that of the title entry, else of the menu bar entry
	if (entry.id != 0 && entry.item == 0 && bar)
		memcpy(entry.rgb[1], bar->rgb[3], sizeof(entry.rgb[1]));
	else if (entry.id != 0 && entry.item != 0)
	{
		const struct MCTableEntry* title = mcTableFind(table, entry.id, 0);

		if (title)
			memcpy(entry.rgb[3], title->rgb[3], sizeof(entry.rgb[3]));
		else if (bar)
			memcpy(entry.rgb[3], bar->rgb[1], sizeof(entry.rgb[3]));
	}

	struct MCTableEntry* at = mcTableFind(table, entry.id, entry.item);

	if (at)
	{
		*at = entry;
		return;
	}
	table[*count] = entry;
	mcTableTerminate(table, ++*count);
}

static inline void mcTableRemoveAt(struct MCTableEntry* table, size_t* count, size_t at)
{
	// the last entry moves down with the ones after the removed entry
	memmove(&table[at], &table[at + 1], (*count - at) * sizeof(*table));
	--*count;
}

// DeleteMCEntries: one entry, or with the item -98 all item entries of the menu
static inline void mcTableDelete(struct MCTableEntry* table, size_t* count, int16_t id, int16_t item)
{
	for (size_t i = 0; i < *count;)
	{
		if (table[i].id == id && (item == kMCTableAllItems ? table[i].item != 0 : table[i].item == item))
			mcTableRemoveAt(table, count, i);
		else
			i++;
	}
}

// DeleteMenu: the title entry and the item entries of the menu
static inline void mcTableDeleteMenu(struct MCTableEntry* table, size_t* count, int16_t id)
{
	for (size_t i = 0; i < *count;)
	{
		if (id != 0 && table[i].id == id)
			mcTableRemoveAt(table, count, i);
		else
			i++;
	}
}

// The color the table gives for a part of a menu (item is 0 for the title, the bar and the menu), false for the
// standard color
static inline bool mcTableColor(struct MCTableEntry* table, int16_t id, int16_t item, enum MCTablePart part, uint16_t rgb[3])
{
	const struct MCTableEntry* bar = mcTableFind(table, 0, 0);
	const struct MCTableEntry* title = id != 0 ? mcTableFind(table, id, 0) : NULL;
	const struct MCTableEntry* entry = item != 0 ? mcTableFind(table, id, item) : NULL;
	const uint16_t* color = NULL;

	switch (part)
	{
		case kMCPartTitle:
			color = title ? title->rgb[0] : bar ? bar->rgb[0] : NULL;
			break;
		case kMCPartBar:
			if (bar)
				color = bar->rgb[3];
			for (size_t i = 0; !color && i < kMCTableMaxEntries && table[i].id != kMCTableLastID; i++)
				if (table[i].id != 0 && table[i].item == 0)
					color = table[i].rgb[1];
			break;
		case kMCPartMenu:
			color = title ? title->rgb[3] : bar ? bar->rgb[1] : entry ? entry->rgb[3] : NULL;
			break;
		case kMCPartMark:
		case kMCPartText:
		case kMCPartKey:
			if (entry)
				color = entry->rgb[part - kMCPartMark];
			else
				color = title ? title->rgb[2] : bar ? bar->rgb[2] : NULL;
			break;
	}
	if (!color)
		return false;
	memcpy(rgb, color, 3 * sizeof(*rgb));
	return true;
}

#endif
