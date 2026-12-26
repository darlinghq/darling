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

#ifndef _OSSERVICES_POWER_H
#define _OSSERVICES_POWER_H
#include <CoreServices/MacTypes.h>

#ifdef __cplusplus
extern "C" {
#endif

// Types of activity UpdateSystemActivity can be told about (deprecated API).
enum {
	OverallAct = 0,
	UsrActivity = 1,
	NetActivity = 2,
	HDActivity = 3,
	IdleActivity = 4
};

OSErr UpdateSystemActivity(UInt8 activity);
void AutoSleepControl(Boolean enableSleep);
#ifndef __LP64__
short PMSelectorCount(void);
#endif

#ifdef __cplusplus
}
#endif

#endif
