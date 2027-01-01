/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The menu color information table (HIToolbox/src/MenuColorTable.h): SetMCEntries, GetMCEntry, DeleteMCEntries, the table's
   last entry and the color of each part of a menu (Inside Macintosh: Macintosh Toolbox Essentials, Menu Manager, "The Menu
   Color Information Table Record" and the table of the colors of the three kinds of entries there). */
#include "MenuColorTable.h"
#include "classic_test.h"

static struct MCTableEntry entry(int16_t id, int16_t item, uint16_t base)
{
	struct MCTableEntry e;

	memset(&e, 0, sizeof e);
	e.id = id;
	e.item = item;
	for (int i = 0; i < 4; i++)
		e.rgb[i][0] = (uint16_t)(base + i);
	return e;
}

int main(void)
{
	struct MCTableEntry table[16];
	size_t count = 0;
	uint16_t rgb[3];

	mcTableTerminate(table, 0);
	CHECK("a new table is the last entry only", mcTableCount(table) == 0 && table[0].id == -99);
	CHECK("the empty table gives the standard colors", !mcTableColor(table, 128, 1, kMCPartText, rgb)
		&& !mcTableColor(table, 0, 0, kMCPartBar, rgb) && !mcTableColor(table, 128, 0, kMCPartTitle, rgb));

	mcTableSet(table, &count, entry(128, 0, 0x1000));
	CHECK("a title entry is added before the last entry", count == 1 && mcTableCount(table) == 1 && table[1].id == -99);
	CHECK("GetMCEntry finds it, and nothing else", mcTableFind(table, 128, 0) == &table[0] && !mcTableFind(table, 128, 1)
		&& !mcTableFind(table, 0, 0));
	CHECK("the last entry is not found", !mcTableFind(table, -99, 0));
	CHECK("title, menu background and item colors of the title entry", mcTableColor(table, 128, 0, kMCPartTitle, rgb) && rgb[0] == 0x1000
		&& mcTableColor(table, 128, 0, kMCPartMenu, rgb) && rgb[0] == 0x1003 && mcTableColor(table, 128, 1, kMCPartText, rgb) && rgb[0] == 0x1002);
	CHECK("without a bar entry the bar color is the title entry's", mcTableColor(table, 0, 0, kMCPartBar, rgb) && rgb[0] == 0x1001);

	mcTableSet(table, &count, entry(128, 0, 0x2000));
	CHECK("setting an existing entry replaces it", count == 1 && mcTableFind(table, 128, 0)->rgb[0][0] == 0x2000);
	mcTableSet(table, &count, entry(-99, 0, 0x3000));
	CHECK("an entry with the menu ID of the last entry is not added", count == 1);

	mcTableSet(table, &count, entry(0, 0, 0x4000));
	mcTableSet(table, &count, entry(129, 0, 0x5000));
	CHECK("a title entry takes the bar color of the menu bar entry", mcTableFind(table, 129, 0)->rgb[1][0] == 0x4003);
	mcTableSet(table, &count, entry(128, 2, 0x6000));
	mcTableSet(table, &count, entry(128, 3, 0x7000));
	mcTableSet(table, &count, entry(130, 1, 0x7500));
	CHECK("an item entry takes the menu background of the title entry", mcTableFind(table, 128, 2)->rgb[3][0] == 0x2003);
	CHECK("or of the menu bar entry", mcTableFind(table, 130, 1)->rgb[3][0] == 0x4001);
	CHECK("an item's mark, text and keyboard equivalent", mcTableColor(table, 128, 2, kMCPartMark, rgb) && rgb[0] == 0x6000
		&& mcTableColor(table, 128, 2, kMCPartText, rgb) && rgb[0] == 0x6001 && mcTableColor(table, 128, 2, kMCPartKey, rgb) && rgb[0] == 0x6002);
	CHECK("an item without an entry has its menu's item color", mcTableColor(table, 128, 1, kMCPartText, rgb) && rgb[0] == 0x2002);
	CHECK("a menu without a title entry has the menu bar entry's colors", mcTableColor(table, 131, 0, kMCPartTitle, rgb) && rgb[0] == 0x4000
		&& mcTableColor(table, 131, 0, kMCPartMenu, rgb) && rgb[0] == 0x4001 && mcTableColor(table, 131, 1, kMCPartText, rgb) && rgb[0] == 0x4002
		&& mcTableColor(table, 0, 0, kMCPartBar, rgb) && rgb[0] == 0x4003);

	CHECK("six entries and the last one", count == 6 && mcTableCount(table) == 6);
	mcTableDelete(table, &count, 128, 2);
	CHECK("DeleteMCEntries deletes one item entry", count == 5 && !mcTableFind(table, 128, 2) && mcTableFind(table, 128, 3) && table[5].id == -99);
	mcTableDelete(table, &count, 128, 7);
	CHECK("an entry that is not there deletes nothing", count == 5);
	mcTableSet(table, &count, entry(128, 4, 0x7800));
	mcTableDelete(table, &count, 128, kMCTableAllItems);
	CHECK("mctAllItems deletes the menu's item entries and keeps its title", !mcTableFind(table, 128, 3) && !mcTableFind(table, 128, 4)
		&& mcTableFind(table, 128, 0) && mcTableFind(table, 130, 1) && mcTableCount(table) == count);
	mcTableSet(table, &count, entry(129, 1, 0x7900));
	mcTableDeleteMenu(table, &count, 129);
	CHECK("a deleted menu loses its title and item entries", !mcTableFind(table, 129, 0) && !mcTableFind(table, 129, 1)
		&& mcTableFind(table, 0, 0) && mcTableCount(table) == count);
	mcTableDelete(table, &count, 0, 0);
	CHECK("item 0 of menu 0 is the menu bar entry", !mcTableFind(table, 0, 0) && mcTableFind(table, 128, 0));
	mcTableDelete(table, &count, -99, 0);
	CHECK("the last entry stays", table[count].id == -99 && mcTableCount(table) == count);
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
