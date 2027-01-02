/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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


#ifndef _ATS_H_
#define _ATS_H_

#include <MacTypes.h>
#include <stdint.h>
#include <CoreFoundation/CoreFoundation.h>

/* ATSUnicode declares the Carbon text layout API, whose functions take a
   Rect * -- MacTypes' struct Rect. That is unusable from a C++ translation unit
   which also has a Rect of its own in scope through a using-directive, and
   WebCore is exactly that: it declares WebCore::Rect, its unified sources put
   `using namespace WebCore` in scope, and it reaches this header through
   CoreText's CTFont.h, which includes ATS/ATS.h for ATSFontRef alone. The
   reference is then ambiguous and WebCore does not compile.

   The umbrella is kept for C, where no such ambiguity exists -- the one caller
   of the ATSU API is matplotlib's _macosx.m, which is Objective-C. C++ callers
   that genuinely want the layout API can include <ATS/ATSUnicode.h> directly
   and deal with Rect themselves. */
#ifndef __cplusplus
#include <ATS/ATSUnicode.h>
#endif

#include <ATS/ATSTypes.h>
#include <ATS/ATSLayoutTypes.h>
typedef uint32_t ATSFontRef;
/* A font family: the family number of the Font Manager (FMFontFamily) */
typedef uint32_t ATSFontFamilyRef;
typedef OptionBits ATSOptionFlags;
typedef UInt32 ATSGeneration;

enum {
	kATSFontRefUnspecified = 0
};

enum {
	kATSOptionFlagsDefault = kNilOptions,
	kATSOptionFlagsComposeFontPostScriptName = 1 << 0
};

/* Result codes of Apple Type Services for Fonts */
enum {
	kATSIterationCompleted = -980,
	kATSInvalidFontFamilyAccess = -981,
	kATSInvalidFontAccess = -982,
	kATSIterationScopeModified = -983,
	kATSInvalidFontTableAccess = -984,
	kATSInvalidFontContainerAccess = -985,
	kATSInvalidGlyphAccess = -986
};

typedef struct ATSFontNotificationInfoRef_ *ATSFontNotificationInfoRef;
typedef struct ATSFontNotificationRef_ *ATSFontNotificationRef;
typedef void (*ATSNotificationCallback)(ATSFontNotificationInfoRef info, void *iRefCon);

enum {
	kATSFontNotifyOptionDefault = 0,
	kATSFontNotifyOptionReceiveWhileSuspended = 1L << 0
};
typedef UInt32 ATSFontNotifyOption;

/* The metrics of a font, in points for a size of 1 (multiplied by the point size they are those of the size) */
struct ATSFontMetrics {
	UInt32 version;
	Float32 ascent;
	Float32 descent;
	Float32 leading;
	Float32 avgAdvanceWidth;
	Float32 maxAdvanceWidth;
	Float32 minLeftSideBearing;
	Float32 minRightSideBearing;
	Float32 stemWidth;
	Float32 stemHeight;
	Float32 capHeight;
	Float32 xHeight;
	Float32 italicAngle;
	Float32 underlinePosition;
	Float32 underlineThickness;
};
typedef struct ATSFontMetrics ATSFontMetrics;

enum {
	kATSFontMetricsCurrentVersion = 0x00010000
};

#ifdef __cplusplus
extern "C" {
#endif

ATSFontRef ATSFontFindFromName(CFStringRef iName, ATSOptionFlags iOptions);
OSStatus ATSFontGetHorizontalMetrics(ATSFontRef iFont, ATSOptionFlags iOptions, ATSFontMetrics *oMetrics);
ATSFontRef ATSFontFindFromPostScriptName(CFStringRef iName, ATSOptionFlags iOptions);
ATSFontFamilyRef ATSFontFamilyFindFromName(CFStringRef iName, ATSOptionFlags iOptions);
OSStatus ATSFontFamilyGetName(ATSFontFamilyRef iFamily, ATSOptionFlags iOptions, CFStringRef *oName);
OSStatus ATSFontGetPostScriptName(ATSFontRef iFont, ATSOptionFlags iOptions, CFStringRef *oName);
OSStatus ATSFontGetTable(ATSFontRef iFont, FourCharCode iTag, ByteOffset iOffset, ByteCount iBufferSize, void *ioBuffer, ByteCount *oSize);
ATSGeneration ATSGetGeneration(void);
OSStatus ATSFontNotificationSubscribe(ATSNotificationCallback callback, ATSFontNotifyOption options, void *iRefcon, ATSFontNotificationRef *oNotificationRef);
OSStatus ATSFontNotificationUnsubscribe(ATSFontNotificationRef notificationRef);

#ifdef __cplusplus
}
#endif

#include <ATS/ATSFont.h>

#endif
