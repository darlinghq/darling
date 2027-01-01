// Copyright (C) 2026 Lubos Dolezel

#include <HIToolbox/Menus.h>

#if !__LP64__
MenuRef MacGetMenu(short resourceID)
{
	return GetMenu(resourceID);
}

void MacAppendMenu(MenuRef menu, ConstStr255Param data)
{
	AppendMenu(menu, data);
}

void MacInsertMenuItem(MenuRef theMenu, ConstStr255Param itemString, MenuItemIndex afterItem)
{
	InsertMenuItem(theMenu, itemString, afterItem);
}

void MacDrawMenuBar(void)
{
	DrawMenuBar();
}

void MacInsertMenu(MenuRef theMenu, MenuID beforeID)
{
	InsertMenu(theMenu, beforeID);
}

void MacDeleteMenu(MenuID menuID)
{
	DeleteMenu(menuID);
}

void MacCheckMenuItem(MenuRef theMenu, MenuItemIndex item, Boolean checked)
{
	CheckMenuItem(theMenu, item, checked);
}

void MacEnableMenuItem(MenuRef theMenu, MenuItemIndex item)
{
	EnableMenuItem(theMenu, item);
}
#endif
