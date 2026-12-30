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

// Classic Mac OS programs: applications and stand-alone desk-accessory files. Internal to LaunchServices.
#ifndef _LS_CLASSIC_H_
#define _LS_CLASSIC_H_

#include <CoreFoundation/CoreFoundation.h>

#ifdef __cplusplus
extern "C" {
#endif

// The classic launcher, which runs both 68k (CODE) and PEF (CFM) applications.
#define LS_CLASSIC_LAUNCHER "/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp"

// Whether the file URL names a classic application: a regular file whose Finder type is 'APPL' and that has
// something to run, a PEF container as its data fork or a CODE, cfrg or DRVR resource in its resource fork.
Boolean _LSIsClassicApplicationURL(CFURLRef url);

// Whether the classic application receives high-level events (isHighLevelEventAware in its 'SIZE' resource), or is a
// Carbon application, which always does.
Boolean _LSClassicTakesAppleEvents(CFURLRef url);

// The same without the Finder type: a regular file with a PEF data fork or CODE, cfrg or DRVR resources is launchable.
Boolean _LSIsClassicProgramURL(CFURLRef url);

#ifdef __cplusplus
}
#endif

#endif
