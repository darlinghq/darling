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

#endif
