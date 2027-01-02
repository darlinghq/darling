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

// What a Carbon application calls to use WebKit. 32-bit only, as on macOS.

#ifndef __CarbonUtils__
#define __CarbonUtils__

#if !__LP64__

#include <ApplicationServices/ApplicationServices.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef __OBJC__
@class NSImage;
#endif

// Prepares WebKit for an application that runs a Carbon event loop: loads Cocoa and keeps an autorelease
// pool in place, emptied each time the main run loop goes to sleep. Call it once, before any other WebKit call.
extern void WebInitForCarbon(void);

#ifdef __OBJC__
// A new image with the contents of inImage, which the caller releases; NULL if inImage has no size.
extern CGImageRef WebConvertNSImageToCGImageRef(NSImage *inImage);
#endif

#ifdef __cplusplus
}
#endif

#endif // !__LP64__

#endif // __CarbonUtils__
