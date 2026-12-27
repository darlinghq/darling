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

// What an IconRef shows, for the layers above LaunchServices that draw and convert icons (HIServices).

#ifndef _LS_ICONSCOREPRIV_H
#define _LS_ICONSCOREPRIV_H

#include <LaunchServices/IconsCore.h>

#ifdef __cplusplus
extern "C" {
#endif

// The content of an icon after its override is applied. Exactly one of these holds:
//  - *family is a copy of the icns data of the icon;
//  - *background and *foreground are set: the icon is composed of two icons (the caller releases nothing);
//  - neither: the icon is a standard one and *standardType is the standard icon type that selects its built-in artwork
//    (0 for the icon of an unknown kind).
// A NULL IconRef stands for the icon of an unknown kind.
extern OSStatus _LSIconRefCopyContent(IconRef icon, CFDataRef *family, OSType *standardType, IconRef *background, IconRef *foreground);

// The icon that a file of the classic Mac OS brings in its resource fork (its own icon, or the one its bundle resources
// name for its type) as icns data, or NULL if it has none. The caller releases it.
extern CFDataRef _LSCopyClassicIconData(const char *path);

#ifdef __cplusplus
}
#endif

#endif
