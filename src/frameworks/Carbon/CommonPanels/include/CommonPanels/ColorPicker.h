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

#ifndef _CommonPanels_ColorPicker_H_
#define _CommonPanels_ColorPicker_H_

#include <ApplicationServices/ApplicationServices.h>
#include <HIToolbox/Events.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef __LP64__

#pragma pack(push, 2)

enum {
	kDefaultColorPickerWidth = 383,
	kDefaultColorPickerHeight = 238
};

typedef SInt16 DialogPlacementSpec;
enum {
	kAtSpecifiedOrigin = 0,
	kDeepestColorScreen = 1,
	kCenterOnMainScreen = 2
};

enum {
	kColorPickerDialogIsMoveable = 1,
	kColorPickerDialogIsModal = 2,
	kColorPickerCanModifyPalette = 4,
	kColorPickerCanAnimatePalette = 8,
	kColorPickerAppIsColorSyncAware = 16,
	kColorPickerInSystemDialog = 32,
	kColorPickerInApplicationDialog = 64,
	kColorPickerInPickerDialog = 128,
	kColorPickerDetachedFromChoices = 256,
	kColorPickerCallColorProcLive = 512
};

typedef unsigned short SmallFract;

struct HSVColor { SmallFract hue; SmallFract saturation; SmallFract value; };
typedef struct HSVColor HSVColor;
struct HSLColor { SmallFract hue; SmallFract saturation; SmallFract lightness; };
typedef struct HSLColor HSLColor;
struct CMYColor { SmallFract cyan; SmallFract magenta; SmallFract yellow; };
typedef struct CMYColor CMYColor;
struct CMYKColor { UInt16 cyan; UInt16 magenta; UInt16 yellow; UInt16 black; };
typedef struct CMYKColor CMYKColor;
struct CMGrayColor { UInt16 gray; };
typedef struct CMGrayColor CMGrayColor;

// A colour in one of the colour models; RGB is the one of the colour picker
union CMColor {
	RGBColor rgb;
	HSVColor hsv;
	HSLColor hsl;
	CMYKColor cmyk;
	CMYColor cmy;
	CMGrayColor gray;
	UInt8 multichannel[8];
};
typedef union CMColor CMColor;

struct NPMColor {
	CMProfileRef profile;
	CMColor color;
};
typedef struct NPMColor NPMColor;
typedef NPMColor* NPMColorPtr;

struct PickerMenuItemInfo {
	SInt16 editMenuID;
	SInt16 cutItem;
	SInt16 copyItem;
	SInt16 pasteItem;
	SInt16 clearItem;
	SInt16 undoItem;
};
typedef struct PickerMenuItemInfo PickerMenuItemInfo;

typedef void (*NColorChangedProcPtr)(SRefCon userData, NPMColor* newColor);
typedef NColorChangedProcPtr NColorChangedUPP;
typedef Boolean (*UserEventProcPtr)(EventRecord* event);
typedef UserEventProcPtr UserEventUPP;

#define NewNColorChangedUPP(userRoutine) ((NColorChangedUPP) (userRoutine))
#define DisposeNColorChangedUPP(userUPP)
void InvokeNColorChangedUPP(SRefCon userData, NPMColor* newColor, NColorChangedUPP userUPP);

// What NPickColor() takes and returns. The colour is the one to start with, and the picked colour when
// the user accepted it (newColorChosen).
struct NColorPickerInfo {
	NPMColor theColor;
	CMProfileRef dstProfile;
	UInt32 flags;
	DialogPlacementSpec placeWhere;
	Point dialogOrigin;
	OSType pickerType;
	UserEventUPP eventProc;
	NColorChangedUPP colorProc;
	UInt32 colorProcData;
	Str255 prompt;
	PickerMenuItemInfo mInfo;
	Boolean newColorChosen;
	SInt8 filler;
};
typedef struct NColorPickerInfo NColorPickerInfo;

// What PickColor() takes and returns (Color Picker 2.0): NColorPickerInfo with a profile handle
typedef Handle CMProfileHandle;
struct PMColor {
	CMProfileHandle profile;
	CMColor color;
};
typedef struct PMColor PMColor;
typedef PMColor* PMColorPtr;
typedef void (*ColorChangedProcPtr)(long userData, PMColor* newColor);
typedef ColorChangedProcPtr ColorChangedUPP;
ColorChangedUPP NewColorChangedUPP(ColorChangedProcPtr userRoutine);
UserEventUPP NewUserEventUPP(UserEventProcPtr userRoutine);
void DisposeColorChangedUPP(ColorChangedUPP userUPP);
void DisposeUserEventUPP(UserEventUPP userUPP);
void InvokeColorChangedUPP(long userData, PMColor* newColor, ColorChangedUPP userUPP);
Boolean InvokeUserEventUPP(EventRecord* event, UserEventUPP userUPP);

struct ColorPickerInfo {
	PMColor theColor;
	CMProfileHandle dstProfile;
	UInt32 flags;
	DialogPlacementSpec placeWhere;
	Point dialogOrigin;
	OSType pickerType;
	UserEventUPP eventProc;
	ColorChangedUPP colorProc;
	UInt32 colorProcData;
	Str255 prompt;
	PickerMenuItemInfo mInfo;
	Boolean newColorChosen;
	SInt8 filler;
};
typedef struct ColorPickerInfo ColorPickerInfo;

SmallFract Fix2SmallFract(Fixed f);
Fixed SmallFract2Fix(SmallFract s);
void CMY2RGB(const CMYColor *cColor, RGBColor *rColor);
void RGB2CMY(const RGBColor *rColor, CMYColor *cColor);

OSErr PickColor(ColorPickerInfo* theColorInfo);
// Shows the colour picker (the colour panel) and returns what the user chose
void HSV2RGB(const HSVColor *hColor, RGBColor *rColor);
void RGB2HSV(const RGBColor *rColor, HSVColor *hColor);
void HSL2RGB(const HSLColor *hColor, RGBColor *rColor);
void RGB2HSL(const RGBColor *rColor, HSLColor *hColor);

OSErr NPickColor(NColorPickerInfo* theColorInfo);
// The Color Picker of System 7: asks for a colour, starting with inColor. True with the colour in outColor when the user
// accepted one; false when the user cancelled, with outColor set to inColor. where (0, 0) centres the dialog on the main screen.
Boolean GetColor(Point where, ConstStr255Param prompt, const RGBColor* inColor, RGBColor* outColor);

#pragma pack(pop)

#endif

#ifdef __cplusplus
}
#endif

#endif
