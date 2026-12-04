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

// The Icon Utilities of the Carbon API: color icons ('cicn'), black-and-white icons ('ICON', 'SICN'), icon suites
// (the 'ICN#', 'icl4', 'icl8', 'ics#', ... resources of one icon) and their caches, plotted into the current
// QuickDraw port. 32-bit (i386) only, as on macOS.

#ifndef _HISERVICES_ICONS_H_
#define _HISERVICES_ICONS_H_

#include <MacTypes.h>
#include <QD/QD.h>
#include <CoreServices/CoreServices.h>
#include <CoreGraphics/CoreGraphics.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
	kAlignNone = 0x00,
	kAlignVerticalCenter = 0x01,
	kAlignTop = 0x02,
	kAlignBottom = 0x03,
	kAlignHorizontalCenter = 0x04,
	kAlignAbsoluteCenter = kAlignVerticalCenter | kAlignHorizontalCenter,
	kAlignCenterTop = kAlignTop | kAlignHorizontalCenter,
	kAlignCenterBottom = kAlignBottom | kAlignHorizontalCenter,
	kAlignLeft = 0x08,
	kAlignCenterLeft = kAlignVerticalCenter | kAlignLeft,
	kAlignTopLeft = kAlignTop | kAlignLeft,
	kAlignBottomLeft = kAlignBottom | kAlignLeft,
	kAlignRight = 0x0C,
	kAlignCenterRight = kAlignVerticalCenter | kAlignRight,
	kAlignTopRight = kAlignTop | kAlignRight,
	kAlignBottomRight = kAlignBottom | kAlignRight
};
enum {
	atNone = kAlignNone,
	atVerticalCenter = kAlignVerticalCenter,
	atTop = kAlignTop,
	atBottom = kAlignBottom,
	atHorizontalCenter = kAlignHorizontalCenter,
	atAbsoluteCenter = kAlignAbsoluteCenter,
	atCenterTop = kAlignCenterTop,
	atCenterBottom = kAlignCenterBottom,
	atLeft = kAlignLeft,
	atCenterLeft = kAlignCenterLeft,
	atTopLeft = kAlignTopLeft,
	atBottomLeft = kAlignBottomLeft,
	atRight = kAlignRight,
	atCenterRight = kAlignCenterRight,
	atTopRight = kAlignTopRight,
	atBottomRight = kAlignBottomRight
};
typedef SInt16 IconAlignmentType;

enum {
	kTransformNone = 0x00,
	kTransformDisabled = 0x01,
	kTransformOffline = 0x02,
	kTransformOpen = 0x03,
	kTransformLabel1 = 0x0100,
	kTransformLabel2 = 0x0200,
	kTransformLabel3 = 0x0300,
	kTransformLabel4 = 0x0400,
	kTransformLabel5 = 0x0500,
	kTransformLabel6 = 0x0600,
	kTransformLabel7 = 0x0700,
	kTransformSelected = 0x4000,
	kTransformSelectedDisabled = kTransformSelected | kTransformDisabled,
	kTransformSelectedOffline = kTransformSelected | kTransformOffline,
	kTransformSelectedOpen = kTransformSelected | kTransformOpen
};
enum {
	ttNone = kTransformNone,
	ttDisabled = kTransformDisabled,
	ttOffline = kTransformOffline,
	ttOpen = kTransformOpen,
	ttLabel1 = kTransformLabel1,
	ttLabel2 = kTransformLabel2,
	ttLabel3 = kTransformLabel3,
	ttLabel4 = kTransformLabel4,
	ttLabel5 = kTransformLabel5,
	ttLabel6 = kTransformLabel6,
	ttLabel7 = kTransformLabel7,
	ttSelected = kTransformSelected,
	ttSelectedDisabled = kTransformSelectedDisabled,
	ttSelectedOffline = kTransformSelectedOffline,
	ttSelectedOpen = kTransformSelectedOpen
};
typedef SInt16 IconTransformType;

enum {
	kSelectorLarge1Bit = 0x00000001,
	kSelectorLarge4Bit = 0x00000002,
	kSelectorLarge8Bit = 0x00000004,
	kSelectorLarge32Bit = 0x00000008,
	kSelectorLarge8BitMask = 0x00000010,
	kSelectorSmall1Bit = 0x00000100,
	kSelectorSmall4Bit = 0x00000200,
	kSelectorSmall8Bit = 0x00000400,
	kSelectorSmall32Bit = 0x00000800,
	kSelectorSmall8BitMask = 0x00001000,
	kSelectorMini1Bit = 0x00010000,
	kSelectorMini4Bit = 0x00020000,
	kSelectorMini8Bit = 0x00040000,
	kSelectorHuge1Bit = 0x01000000,
	kSelectorHuge4Bit = 0x02000000,
	kSelectorHuge8Bit = 0x04000000,
	kSelectorHuge32Bit = 0x08000000,
	kSelectorHuge8BitMask = 0x10000000,
	kSelectorAllLargeData = 0x000000FF,
	kSelectorAllSmallData = 0x0000FF00,
	kSelectorAllMiniData = 0x00FF0000,
	kSelectorAllHugeData = (long) 0xFF000000,
	kSelectorAll1BitData = kSelectorLarge1Bit | kSelectorSmall1Bit | kSelectorMini1Bit | kSelectorHuge1Bit,
	kSelectorAll4BitData = kSelectorLarge4Bit | kSelectorSmall4Bit | kSelectorMini4Bit | kSelectorHuge4Bit,
	kSelectorAll8BitData = kSelectorLarge8Bit | kSelectorSmall8Bit | kSelectorMini8Bit | kSelectorHuge8Bit,
	kSelectorAll32BitData = kSelectorLarge32Bit | kSelectorSmall32Bit | kSelectorHuge32Bit,
	kSelectorAllAvailableData = (long) 0xFFFFFFFF
};
enum {
	svLarge1Bit = kSelectorLarge1Bit,
	svLarge4Bit = kSelectorLarge4Bit,
	svLarge8Bit = kSelectorLarge8Bit,
	svSmall1Bit = kSelectorSmall1Bit,
	svSmall4Bit = kSelectorSmall4Bit,
	svSmall8Bit = kSelectorSmall8Bit,
	svMini1Bit = kSelectorMini1Bit,
	svMini4Bit = kSelectorMini4Bit,
	svMini8Bit = kSelectorMini8Bit,
	svAllLargeData = kSelectorAllLargeData,
	svAllSmallData = kSelectorAllSmallData,
	svAllMiniData = kSelectorAllMiniData,
	svAll1BitData = kSelectorAll1BitData,
	svAll4BitData = kSelectorAll4BitData,
	svAll8BitData = kSelectorAll8BitData,
	svAllAvailableData = kSelectorAllAvailableData
};
typedef UInt32 IconSelectorValue;

// The icon resources of a suite, by resource type
enum {
	kLarge1BitMask = 'ICN#',
	kLarge4BitData = 'icl4',
	kLarge8BitData = 'icl8',
	kLarge32BitData = 'il32',
	kLarge8BitMask = 'l8mk',
	kSmall1BitMask = 'ics#',
	kSmall4BitData = 'ics4',
	kSmall8BitData = 'ics8',
	kSmall32BitData = 'is32',
	kSmall8BitMask = 's8mk',
	kMini1BitMask = 'icm#',
	kMini4BitData = 'icm4',
	kMini8BitData = 'icm8',
	kHuge1BitMask = 'ich#',
	kHuge4BitData = 'ich4',
	kHuge8BitData = 'ich8',
	kHuge32BitData = 'ih32',
	kHuge8BitMask = 'h8mk'
};


// The IconRef calls that exist on both architectures
enum {
	kPlotIconRefNormalFlags = 0,
	kPlotIconRefNoImage = (1 << 1),
	kPlotIconRefNoMask = (1 << 2)
};
typedef UInt32 PlotIconRefFlags;

extern OSErr IconRefToIconFamily(IconRef theIconRef, IconSelectorValue whichIcons, IconFamilyHandle *iconFamily);
extern Boolean IsIconRefMaskEmpty(IconRef iconRef);
extern IconRef GetIconRefVariant(IconRef inIconRef, OSType inVariant, IconTransformType *outTransform);
extern OSStatus PlotIconRefInContext(CGContextRef inContext, const CGRect *inRect, IconAlignmentType inAlign, IconTransformType inTransform, const RGBColor *inLabelColor, PlotIconRefFlags inFlags, IconRef inIconRef);
extern Boolean IconRefContainsCGPoint(const CGPoint *testPt, const CGRect *iconRect, IconAlignmentType align, IconServicesUsageFlags iconServicesUsageFlags, IconRef theIconRef);
extern Boolean IconRefIntersectsCGRect(const CGRect *testRect, const CGRect *iconRect, IconAlignmentType align, IconServicesUsageFlags iconServicesUsageFlags, IconRef theIconRef);

#ifndef __LP64__

#pragma pack(push, 2)

// The color icon: a pixel map, a mask and a black-and-white bitmap, the handle of the pixel data and the data of the
// mask and the bitmap
struct CIcon {
	PixMap iconPMap;
	BitMap iconMask;
	BitMap iconBMap;
	Handle iconData;
	SInt16 iconMaskData[1];
};
typedef struct CIcon CIcon;
typedef CIcon *CIconPtr;
typedef CIconPtr *CIconHandle;

typedef Handle IconSuiteRef;
typedef Handle IconCacheRef;

typedef OSErr (*IconActionProcPtr)(ResType theType, Handle *theIcon, void *yourDataPtr);
typedef Handle (*IconGetterProcPtr)(ResType theType, void *yourDataPtr);
typedef IconActionProcPtr IconActionUPP;
typedef IconGetterProcPtr IconGetterUPP;

IconActionUPP NewIconActionUPP(IconActionProcPtr userRoutine);
IconGetterUPP NewIconGetterUPP(IconGetterProcPtr userRoutine);
void DisposeIconActionUPP(IconActionUPP userUPP);
void DisposeIconGetterUPP(IconGetterUPP userUPP);
OSErr InvokeIconActionUPP(ResType theType, Handle *theIcon, void *yourDataPtr, IconActionUPP userUPP);
Handle InvokeIconGetterUPP(ResType theType, void *yourDataPtr, IconGetterUPP userUPP);

CIconHandle GetCIcon(SInt16 iconID);
void PlotCIcon(const Rect *theRect, CIconHandle theIcon);
void DisposeCIcon(CIconHandle theIcon);
Handle GetIcon(SInt16 iconID);
void PlotIcon(const Rect *theRect, Handle theIcon);
OSErr PlotIconID(const Rect *theRect, IconAlignmentType align, IconTransformType transform, SInt16 theResID);
OSErr NewIconSuite(IconSuiteRef *theIconSuite);
OSErr AddIconToSuite(Handle theIconData, IconSuiteRef theSuite, ResType theType);
OSErr GetIconFromSuite(Handle *theIconData, IconSuiteRef theSuite, ResType theType);
OSErr ForEachIconDo(IconSuiteRef theSuite, IconSelectorValue selector, IconActionUPP action, void *yourDataPtr);
OSErr GetIconSuite(IconSuiteRef *theIconSuite, SInt16 theResID, IconSelectorValue selector);
OSErr DisposeIconSuite(IconSuiteRef theIconSuite, Boolean disposeData);
OSErr PlotIconSuite(const Rect *theRect, IconAlignmentType align, IconTransformType transform, IconSuiteRef theIconSuite);
OSErr MakeIconCache(IconCacheRef *theHandle, IconGetterUPP makeIcon, void *yourDataPtr);
OSErr LoadIconCache(const Rect *theRect, IconAlignmentType align, IconTransformType transform, IconCacheRef theIconCache);
OSErr PlotIconMethod(const Rect *theRect, IconAlignmentType align, IconTransformType transform, IconGetterUPP theMethod, void *yourDataPtr);
OSErr GetLabel(SInt16 labelNumber, RGBColor *labelColor, Str255 labelString);
Boolean PtInIconID(Point testPt, const Rect *iconRect, IconAlignmentType align, SInt16 iconID);
Boolean PtInIconSuite(Point testPt, const Rect *iconRect, IconAlignmentType align, IconSuiteRef theIconSuite);
Boolean PtInIconMethod(Point testPt, const Rect *iconRect, IconAlignmentType align, IconGetterUPP theMethod, void *yourDataPtr);
Boolean RectInIconID(const Rect *testRect, const Rect *iconRect, IconAlignmentType align, SInt16 iconID);
Boolean RectInIconSuite(const Rect *testRect, const Rect *iconRect, IconAlignmentType align, IconSuiteRef theIconSuite);
Boolean RectInIconMethod(const Rect *testRect, const Rect *iconRect, IconAlignmentType align, IconGetterUPP theMethod, void *yourDataPtr);
OSErr IconIDToRgn(RgnHandle theRgn, const Rect *iconRect, IconAlignmentType align, SInt16 iconID);
OSErr IconSuiteToRgn(RgnHandle theRgn, const Rect *iconRect, IconAlignmentType align, IconSuiteRef theIconSuite);
OSErr IconMethodToRgn(RgnHandle theRgn, const Rect *iconRect, IconAlignmentType align, IconGetterUPP theMethod, void *yourDataPtr);
OSErr SetSuiteLabel(IconSuiteRef theSuite, SInt16 theLabel);
SInt16 GetSuiteLabel(IconSuiteRef theSuite);
OSErr GetIconCacheData(IconCacheRef theIconCache, void **theData);
OSErr SetIconCacheData(IconCacheRef theIconCache, void *theData);
OSErr GetIconCacheProc(IconCacheRef theIconCache, IconGetterUPP *theProc);
OSErr SetIconCacheProc(IconCacheRef theIconCache, IconGetterUPP theProc);
OSErr PlotIconHandle(const Rect *theRect, IconAlignmentType align, IconTransformType transform, Handle theIcon);
OSErr PlotSICNHandle(const Rect *theRect, IconAlignmentType align, IconTransformType transform, Handle theSICN);
OSErr IconFamilyToIconSuite(IconFamilyHandle iconFamily, IconSelectorValue whichIcons, IconSuiteRef *iconSuite);
OSErr IconSuiteToIconFamily(IconSuiteRef iconSuite, IconSelectorValue whichIcons, IconFamilyHandle *iconFamily);
OSErr PlotCIconHandle(const Rect *theRect, IconAlignmentType align, IconTransformType transform, CIconHandle theCIcon);

OSErr PlotIconRef(const Rect *theRect, IconAlignmentType align, IconTransformType transform, IconServicesUsageFlags theIconServicesUsageFlags, IconRef theIconRef);
Boolean PtInIconRef(const Point *testPt, const Rect *iconRect, IconAlignmentType align, IconServicesUsageFlags theIconServicesUsageFlags, IconRef theIconRef);
Boolean RectInIconRef(const Rect *testRect, const Rect *iconRect, IconAlignmentType align, IconServicesUsageFlags iconServicesUsageFlags, IconRef theIconRef);
OSErr IconRefToRgn(RgnHandle theRgn, const Rect *iconRect, IconAlignmentType align, IconServicesUsageFlags iconServicesUsageFlags, IconRef theIconRef);
OSErr GetIconSizesFromIconRef(IconSelectorValue iconSelectorInput, IconSelectorValue *iconSelectorOutputPtr, IconServicesUsageFlags iconServicesUsageFlags, IconRef theIconRef);

#pragma pack(pop)

#endif /* !__LP64__ */

#ifdef __cplusplus
}
#endif

#endif
