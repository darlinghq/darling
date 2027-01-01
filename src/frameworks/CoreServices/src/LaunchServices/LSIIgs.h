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

// Applications of the Apple IIgs, which are single files too. Internal to LaunchServices.
#ifndef _LS_IIGS_H_
#define _LS_IIGS_H_

#include <CoreFoundation/CoreFoundation.h>

#ifdef __cplusplus
extern "C" {
#endif

// LaunchIIgsApp [--print] <application> [document...]. A Darling without i386 does not have it.
#define LS_IIGS_LAUNCHER "/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchIIgsApp"

// Whether the file URL names an application of the Apple IIgs that can be launched here: a regular file of the ProDOS type
// S16 ($B3) whose data fork begins as a load file does, with the launcher installed. The type is the one that the icons and the IIgs file
// layer go by: the ProDOS entry of the file's AppleDouble companion, the end ",ttaaaa" of its name, its Finder information.
Boolean _LSIsIIgsApplicationURL(CFURLRef url);

// Whether the file URL names an application that is a single file: one of the classic Mac OS or of the Apple IIgs.
Boolean _LSIsSingleFileApplicationURL(CFURLRef url);

#ifdef __cplusplus
}
#endif

#endif
