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

/*
 Helpers for scripting components: the storage type trailer at the end of
 generic storage data, which names the component that owns the data.
 Sources: Apple's Open Scripting Architecture Reference (2007,
 https://leopard-adc.pepas.com/documentation/Carbon/Reference/Open_Scripti_Architecture/)
 and Inside Macintosh: Interapplication Communication, chapter 10 (1993,
 https://developer.apple.com/library/archive/documentation/mac/IAC/IAC-422.html).
*/

#ifndef __OPENSCRIPTING_OSACOMP_H__
#define __OPENSCRIPTING_OSACOMP_H__

#include <CoreServices/CoreServices.h>

#ifdef __cplusplus
extern "C" {
#endif

OSErr OSAGetStorageType(AEDataStorage scriptData, DescType* dscType);
OSErr OSAAddStorageType(AEDataStorage scriptData, DescType dscType);
OSErr OSARemoveStorageType(AEDataStorage scriptData);

#ifdef __cplusplus
}
#endif

#endif
