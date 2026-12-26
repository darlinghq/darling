/*
 Copyright (C) 2026 Lubos Dolezel

 This file is part of Darling.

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

#include <CoreFoundation/CFDictionary.h>
#include <stdint.h>

// Returns a hardware display info dictionary for display, or NULL when none is
// available. Darling has no such information, so the result is always NULL.
// Display 0 and unknown displays give NULL on macOS too (clean-room probe).
CF_EXPORT CFDictionaryRef CoreDisplay_DisplayCreateInfoDictionary(uint32_t display)
{
    (void)display;
    return NULL;
}
