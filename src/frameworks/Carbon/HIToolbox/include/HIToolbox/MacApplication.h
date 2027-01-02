/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#ifndef _HITOOLBOX_MACAPPLICATION_H_
#define _HITOOLBOX_MACAPPLICATION_H_

#include <CoreServices/CoreServices.h>
#include <HIToolbox/HIObject.h>
#include <CarbonCore/TextCommon.h>
#include <CoreGraphics/CoreGraphics.h>
#include <QD/QD.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef UInt32 SystemUIMode;
typedef OptionBits SystemUIOptions;

enum {
	kUIModeNormal = 0,
	kUIModeContentSuppressed = 1,
	kUIModeContentHidden = 2,
	kUIModeAllHidden = 3,
	kUIModeAllSuppressed = 4,
};

enum {
	kUIOptionAutoShowMenuBar = 1 << 0,
	kUIOptionDisableAppleMenu = 1 << 2,
	kUIOptionDisableProcessSwitch = 1 << 3,
	kUIOptionDisableForceQuit = 1 << 4,
	kUIOptionDisableSessionTerminate = 1 << 5,
	kUIOptionDisableHide = 1 << 6,
};

extern OSStatus SetSystemUIMode(SystemUIMode inMode, SystemUIOptions inOptions);
extern SystemUIMode GetSystemUIMode(SystemUIOptions* outOptions);

#if !__LP64__
HIObjectRef HIApplicationGetCurrent(void);
OSStatus SetApplicationDockTileImage(CGImageRef inImage);
OSStatus OverlayApplicationDockTileImage(CGImageRef inImage);
OSStatus RestoreApplicationDockTileImage(void);
CGContextRef BeginCGContextForApplicationDockTile(void);
void EndCGContextForApplicationDockTile(CGContextRef inContext);
CGrafPtr BeginQDContextForApplicationDockTile(void);
void EndQDContextForApplicationDockTile(CGrafPtr inContext);
OSStatus CreateCGImageFromPixMaps(PixMapHandle inImage, PixMapHandle inMask, CGImageRef* outImage);
ScriptCode GetApplicationScript(void);
#define kHIAboutBoxNameKey CFSTR("HIAboutBoxName")
#define kHIAboutBoxVersionKey CFSTR("HIAboutBoxVersion")
#define kHIAboutBoxCopyrightKey CFSTR("HIAboutBoxCopyright")
#define kHIAboutBoxDescriptionKey CFSTR("HIAboutBoxDescription")
#define kHIAboutBoxStringFileKey CFSTR("HIAboutBoxStringFile")

OSStatus HIAboutBox(CFDictionaryRef inOptions);
#endif

// Unlike the calls above, also part of the 64-bit API.
OSStatus HISearchWindowShow(CFStringRef inSearchString, OptionBits inFlags);

#ifdef __cplusplus
}
#endif

#endif
