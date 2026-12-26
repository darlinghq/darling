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

#ifndef _HITOOLBOX_CONTROLDEFINITIONS_H_
#define _HITOOLBOX_CONTROLDEFINITIONS_H_

// The standard controls: their definition IDs, data tags and parts (bevel buttons, sliders, scroll bars,
// static and edit text, check boxes and radio buttons, ...).

#include <HIToolbox/Controls.h>
#include <HIToolbox/Appearance.h>
#include <HIToolbox/Lists.h>
#include <HIServices/Icons.h>
#include <CoreServices/CoreServices.h>

#ifndef __LP64__
// The functions of a user pane, set with SetControlData (Control Manager Reference, "User Pane Functions")
enum
{
	kControlUserPaneDrawProcTag = 'draw',
	kControlUserPaneHitTestProcTag = 'hitt',
	kControlUserPaneTrackingProcTag = 'trak',
	kControlUserPaneIdleProcTag = 'idle',
	kControlUserPaneKeyDownProcTag = 'keyd',
	kControlUserPaneActivateProcTag = 'acti',
	kControlUserPaneFocusProcTag = 'foci',
	kControlUserPaneBackgroundProcTag = 'back'
};

typedef void (*ControlUserPaneDrawProcPtr)(ControlRef control, SInt16 part);
typedef ControlPartCode (*ControlUserPaneHitTestProcPtr)(ControlRef control, Point where);
typedef ControlPartCode (*ControlUserPaneTrackingProcPtr)(ControlRef control, Point startPt, ControlActionUPP actionProc);
typedef void (*ControlUserPaneIdleProcPtr)(ControlRef control);
typedef ControlPartCode (*ControlUserPaneKeyDownProcPtr)(ControlRef control, SInt16 keyCode, SInt16 charCode, SInt16 modifiers);
typedef void (*ControlUserPaneActivateProcPtr)(ControlRef control, Boolean activating);
typedef ControlPartCode (*ControlUserPaneFocusProcPtr)(ControlRef control, ControlFocusPart action);
typedef void (*ControlUserPaneBackgroundProcPtr)(ControlRef control, ControlBackgroundPtr info);
typedef ControlUserPaneDrawProcPtr ControlUserPaneDrawUPP;
typedef ControlUserPaneHitTestProcPtr ControlUserPaneHitTestUPP;
typedef ControlUserPaneTrackingProcPtr ControlUserPaneTrackingUPP;
typedef ControlUserPaneIdleProcPtr ControlUserPaneIdleUPP;
typedef ControlUserPaneKeyDownProcPtr ControlUserPaneKeyDownUPP;
typedef ControlUserPaneActivateProcPtr ControlUserPaneActivateUPP;
typedef ControlUserPaneFocusProcPtr ControlUserPaneFocusUPP;
typedef ControlUserPaneBackgroundProcPtr ControlUserPaneBackgroundUPP;

ControlUserPaneDrawUPP NewControlUserPaneDrawUPP(ControlUserPaneDrawProcPtr userRoutine);
ControlUserPaneHitTestUPP NewControlUserPaneHitTestUPP(ControlUserPaneHitTestProcPtr userRoutine);
ControlUserPaneTrackingUPP NewControlUserPaneTrackingUPP(ControlUserPaneTrackingProcPtr userRoutine);
ControlUserPaneIdleUPP NewControlUserPaneIdleUPP(ControlUserPaneIdleProcPtr userRoutine);
ControlUserPaneKeyDownUPP NewControlUserPaneKeyDownUPP(ControlUserPaneKeyDownProcPtr userRoutine);
ControlUserPaneActivateUPP NewControlUserPaneActivateUPP(ControlUserPaneActivateProcPtr userRoutine);
ControlUserPaneFocusUPP NewControlUserPaneFocusUPP(ControlUserPaneFocusProcPtr userRoutine);
ControlUserPaneBackgroundUPP NewControlUserPaneBackgroundUPP(ControlUserPaneBackgroundProcPtr userRoutine);
void DisposeControlUserPaneDrawUPP(ControlUserPaneDrawUPP userUPP);
void DisposeControlUserPaneHitTestUPP(ControlUserPaneHitTestUPP userUPP);
void DisposeControlUserPaneTrackingUPP(ControlUserPaneTrackingUPP userUPP);
void DisposeControlUserPaneIdleUPP(ControlUserPaneIdleUPP userUPP);
void DisposeControlUserPaneKeyDownUPP(ControlUserPaneKeyDownUPP userUPP);
void DisposeControlUserPaneActivateUPP(ControlUserPaneActivateUPP userUPP);
void DisposeControlUserPaneFocusUPP(ControlUserPaneFocusUPP userUPP);
void DisposeControlUserPaneBackgroundUPP(ControlUserPaneBackgroundUPP userUPP);
void InvokeControlUserPaneDrawUPP(ControlRef control, SInt16 part, ControlUserPaneDrawUPP userUPP);
ControlPartCode InvokeControlUserPaneHitTestUPP(ControlRef control, Point where, ControlUserPaneHitTestUPP userUPP);
ControlPartCode InvokeControlUserPaneTrackingUPP(ControlRef control, Point startPt, ControlActionUPP actionProc, ControlUserPaneTrackingUPP userUPP);
void InvokeControlUserPaneIdleUPP(ControlRef control, ControlUserPaneIdleUPP userUPP);
ControlPartCode InvokeControlUserPaneKeyDownUPP(ControlRef control, SInt16 keyCode, SInt16 charCode, SInt16 modifiers, ControlUserPaneKeyDownUPP userUPP);
void InvokeControlUserPaneActivateUPP(ControlRef control, Boolean activating, ControlUserPaneActivateUPP userUPP);
ControlPartCode InvokeControlUserPaneFocusUPP(ControlRef control, ControlFocusPart action, ControlUserPaneFocusUPP userUPP);
void InvokeControlUserPaneBackgroundUPP(ControlRef control, ControlBackgroundPtr info, ControlUserPaneBackgroundUPP userUPP);
#endif

#pragma pack(push, 2)

#ifdef __cplusplus
extern "C" {
#endif

// Control definition IDs: procID of the controls made with NewControl
enum {
	kControlSliderProc = 48,
	// flags added to kControlSliderProc
	kControlSliderLiveFeedback = (1 << 0),
	kControlSliderHasTickMarks = (1 << 1),
	kControlSliderReverseDirection = (1 << 2),
	kControlSliderNonDirectional = (1 << 3),
	kControlScrollBarProc = 384,
	kControlScrollBarLiveProc = 386,
	kControlStaticTextProc = 288,
	kControlPushButtonProc = 368,
	kControlCheckBoxProc = 369,
	kControlRadioButtonProc = 370,
	kControlPopupButtonProc = 400,
	kControlGroupBoxTextTitleProc = 160,
	kControlSeparatorLineProc = 144,
	kControlLittleArrowsProc = 96,
	kControlProgressBarProc = 80,
	kControlUserPaneProc = 256,
	kControlEditTextProc = 272,
	kControlEditTextPasswordProc = 274,
	kControlEditTextInlineInputProc = 276,
	kControlPictureProc = 304,
	kControlPictureNoTrackProc = 305,
	kControlIconProc = 320,
	kControlIconNoTrackProc = 321,
	kControlIconSuiteProc = 322,
	kControlIconSuiteNoTrackProc = 323,
	kControlTabLargeProc = 128,
	kControlTabSmallProc = 129,
	kControlImageWellProc = 176,
	kControlChasingArrowsProc = 112,
	kControlTriangleProc = 64,
	kControlTriangleLeftFacingProc = 65,
	kControlTriangleAutoToggleProc = 66,
	kControlTriangleLeftFacingAutoToggleProc = 67,
	kControlTabLargeNorthProc = 128,
	kControlTabSmallNorthProc = 129,
	kControlTabLargeSouthProc = 130,
	kControlTabSmallSouthProc = 131,
	kControlTabLargeEastProc = 132,
	kControlTabSmallEastProc = 133,
	kControlTabLargeWestProc = 134,
	kControlTabSmallWestProc = 135,
	kControlPlacardProc = 224,
	kControlClockTimeProc = 240,
	kControlClockTimeSecondsProc = 241,
	kControlClockDateProc = 242,
	kControlClockMonthYearProc = 243,
	kControlWindowHeaderProc = 336,
	kControlWindowListViewHeaderProc = 337,
	kControlListBoxProc = 352,
	kControlListBoxAutoSizeProc = 353,
	kControlEditUnicodeTextProc = 912,
	kControlEditUnicodeTextPasswordProc = 914,
};

enum {
	// The variants of the pop-up button (Appearance) and of the System 7 pop-up menu control (1008, popupMenuProc)
	kControlPopupFixedWidthVariant = 1 << 0,
	kControlPopupVariableWidthVariant = 1 << 1,
	kControlPopupUseAddResMenuVariant = 1 << 2,
	kControlPopupUseWFontVariant = 1 << 3,
};

// Bevel buttons
enum {
	kControlBevelButtonSmallBevel = 0,
	kControlBevelButtonNormalBevel = 1,
	kControlBevelButtonLargeBevel = 2,
};

enum {
	kControlBevelButtonSmallBevelProc = 32,
	kControlBevelButtonNormalBevelProc = 33,
	kControlBevelButtonLargeBevelProc = 34,
	kControlBevelButtonSmallBevelVariant = 0,
	kControlBevelButtonNormalBevelVariant = 1,
	kControlBevelButtonLargeBevelVariant = 2,
	kControlBevelButtonMenuOnBottom = 0,
	kControlBevelButtonMenuOnRight = 4,
	kControlBehaviorPushbutton = 0,
	kControlBehaviorToggles = 256,
	kControlBehaviorSticky = 512,
	kControlBehaviorSingleValueMenu = 0,
	kControlBehaviorMultiValueMenu = 16384,
	kControlBehaviorOffsetContents = 32768,
	kControlBehaviorCommandMenu = 8192,
};

enum {
	kControlBevelButtonMenuValueTag = 'mval',
	kControlBevelButtonMenuHandleTag = 'mhnd',
	kControlBevelButtonMenuRefTag = 'mhnd',
	kControlBevelButtonContentTag = 'cont',
	kControlBevelButtonTransformTag = 'tran',
	kControlBevelButtonTextAlignTag = 'tali',
	kControlBevelButtonTextOffsetTag = 'toff',
	kControlBevelButtonGraphicAlignTag = 'gali',
	kControlBevelButtonGraphicOffsetTag = 'goff',
	kControlBevelButtonTextPlaceTag = 'tplc',
	kControlBevelButtonCenterPopupGlyphTag = 'pglc',
	kControlBevelButtonLastMenuTag = 'lmnu',
	kControlBevelButtonMenuDelayTag = 'mdly',
	kControlBevelButtonScaleIconTag = 'scal',
	kControlBevelButtonOwnedMenuRefTag = 'omrf',
	kControlBevelButtonKindTag = 'bebk',
};

enum {
	kControlContentTextOnly = 0,
	kControlNoContent = 0,
	kControlContentIconSuiteRes = 1,
	kControlContentCIconRes = 2,
	kControlContentPictRes = 3,
	kControlContentICONRes = 4,
	kControlContentPictHandle = 131,
	kControlContentIconSuiteHandle = 129,
	kControlContentCIconHandle = 130,
	kControlContentIconRef = 132,
	kControlContentCGImageRef = 134,
};

// Static text, edit text and scroll bars
enum {
	kControlStaticTextTextTag = 'text',
	kControlStaticTextTextHeightTag = 'thei',
	kControlStaticTextStyleTag = 'font',
	kControlStaticTextTruncTag = 'trun',
	kControlStaticTextCFStringTag = 'cfst',
	kControlEditTextCFStringTag = 'cfst',
	kControlEditTextTextTag = 'text',
	kControlEditTextSelectionTag = 'sele',
	kControlEditTextPasswordTag = 'pass',
	kControlEditTextPasswordCFStringTag = 'pwcf',
	kControlPictureHandleTag = 'pich',
	kControlIconTransformTag = 'trfm',
	kControlIconAlignmentTag = 'algn',
	kControlIconResourceIDTag = 'ires',
	kControlIconContentTag = 'cont',
	kControlScrollBarShowsArrowsTag = 'arro',
};

// The selection of an edit text control, in characters from 0 (kControlEditTextSelectionTag)
typedef struct ControlEditTextSelectionRec {
	SInt16 selStart;
	SInt16 selEnd;
} ControlEditTextSelectionRec;

// The kinds of controls (GetControlKind(), kControlKindTag): the signature is kControlKindSignatureApple
enum {
	kControlKindSignatureApple = 'appl',
	kControlKindUserPane = 'upan',
	kControlKindPushButton = 'push',
	kControlKindCheckBox = 'cbox',
	kControlKindRadioButton = 'rdio',
	kControlKindPopupButton = 'popb',
	kControlKindStaticText = 'stxt',
	kControlKindEditText = 'etxt',
	kControlKindPicture = 'pict',
	kControlKindIcon = 'icon',
};

enum {
	kControlCheckBoxUncheckedValue = 0,
	kControlCheckBoxCheckedValue = 1,
	kControlCheckBoxMixedValue = 2,
	kControlRadioButtonUncheckedValue = 0,
	kControlRadioButtonCheckedValue = 1,
	kControlRadioButtonMixedValue = 2,
};

// Parts
enum {
	kControlListBoxDoubleClickPart = 25,
};

// Data tags
enum {
	kControlTabContentRectTag = 'rect',
	kControlTabEnabledFlagTag = 'enab',
	kControlTabInfoTag = 'tabi',
	kControlLittleArrowsIncrementValueTag = 'incr',
	kControlChasingArrowsAnimatingTag = 'anim',
	kControlClockLongDateTag = 'date',
	kControlImageWellContentTag = 'cont',
	kControlImageWellTransformTag = 'tran',
	kControlImageWellIsDragDestinationTag = 'drag',
	kControlRoundButtonContentTag = 'cont',
	kControlRoundButtonSizeTag = 'size',
	kControlListBoxListHandleTag = 'lhan',
	kControlListBoxDoubleClickTag = 'dblc',
};

enum {
	kControlKindTabs = 'tabs',
	kControlKindLittleArrows = 'larr',
	kControlKindChasingArrows = 'carr',
	kControlKindPlacard = 'plac',
	kControlKindWindowHeader = 'whed',
	kControlKindClock = 'clck',
	kControlKindImageWell = 'well',
	kControlKindEditUnicodeText = 'eutx',
	kControlKindRoundButton = 'rndb',
	kControlKindListBox = 'lbox',
};

// Tabs: the direction is a ThemeTabDirection (the side of the pane the tabs are on)
typedef UInt16 ControlTabDirection;
typedef UInt16 ControlTabSize;
enum {
	kControlTabSizeLarge = kControlSizeNormal,
	kControlTabSizeSmall = kControlSizeSmall,
};

typedef struct ControlTabEntry {
	ControlButtonContentInfo* icon;
	CFStringRef name;
	Boolean enabled;
} ControlTabEntry;

// The record of kControlTabInfoTag (part: the tab, from 1): a Pascal string in version 0, a CFString in version 1
enum { kControlTabInfoVersionZero = 0, kControlTabInfoVersionOne = 1 };
typedef struct ControlTabInfoRec {
	SInt16 version;
	SInt16 iconSuiteID;
	Str255 name;
} ControlTabInfoRec;
typedef struct ControlTabInfoRecV1 {
	SInt16 version;
	SInt16 iconSuiteID;
	CFStringRef name;
} ControlTabInfoRecV1;

typedef UInt16 ControlClockType;
enum {
	kControlClockTypeHourMinute = 0,
	kControlClockTypeHourMinuteSecond = 1,
	kControlClockTypeMonthDayYear = 2,
	kControlClockTypeMonthYear = 3,
};
typedef UInt32 ControlClockFlags;
enum {
	kControlClockNoFlags = 0,
	kControlClockIsDisplayOnly = 1,
	kControlClockIsLive = 2,
};

typedef SInt16 ControlRoundButtonSize;
enum {
	kControlRoundButtonNormalSize = kControlSizeNormal,
	kControlRoundButtonLargeSize = kControlSizeLarge,
};

#ifndef __LP64__
OSStatus CreateTabsControl(WindowRef window, const Rect* boundsRect, ControlTabSize size, ControlTabDirection direction, UInt16 numTabs, const ControlTabEntry* tabArray, ControlRef* outControl);
OSStatus CreateLittleArrowsControl(WindowRef window, const Rect* boundsRect, SInt32 value, SInt32 minimum, SInt32 maximum, SInt32 increment, ControlRef* outControl);
OSStatus CreateChasingArrowsControl(WindowRef window, const Rect* boundsRect, ControlRef* outControl);
OSStatus CreatePlacardControl(WindowRef window, const Rect* boundsRect, ControlRef* outControl);
OSStatus CreateWindowHeaderControl(WindowRef window, const Rect* boundsRect, Boolean isListHeader, ControlRef* outControl);
OSStatus CreateClockControl(WindowRef window, const Rect* boundsRect, ControlClockType clockType, ControlClockFlags clockFlags, ControlRef* outControl);
OSStatus CreateImageWellControl(WindowRef window, const Rect* boundsRect, const ControlButtonContentInfo* info, ControlRef* outControl);
OSErr GetBevelButtonContentInfo(ControlRef inButton, ControlButtonContentInfoPtr outContent);
OSErr SetBevelButtonContentInfo(ControlRef inButton, ControlButtonContentInfoPtr inContent);
OSErr GetImageWellContentInfo(ControlRef inButton, ControlButtonContentInfoPtr outContent);
OSErr SetImageWellContentInfo(ControlRef inButton, ControlButtonContentInfoPtr inContent);
OSErr SetImageWellTransform(ControlRef inButton, IconTransformType inTransform);
OSStatus CreateEditUnicodeTextControl(WindowRef window, const Rect* boundsRect, CFStringRef text, Boolean isPassword, const ControlFontStyleRec* style, ControlRef* outControl);
OSStatus CreateRoundButtonControl(WindowRef window, const Rect* boundsRect, ControlRoundButtonSize size, ControlButtonContentInfo* content, ControlRef* outControl);
OSStatus CreateListBoxControl(WindowRef window, const Rect* boundsRect, Boolean autoSize, SInt16 numRows, SInt16 numColumns, Boolean horizScroll, Boolean vertScroll, SInt16 cellHeight, SInt16 cellWidth, Boolean hasGrowSpace, const ListDefSpec* listDef, ControlRef* outControl);

OSErr GetBestControlRect(ControlRef inControl, Rect* outRect, SInt16* outBaseLineOffset);
void IdleControls(WindowRef inWindow);
OSErr SetUpControlBackground(ControlRef inControl, SInt16 inDepth, Boolean inIsColorDevice);
OSErr SetControlFontStyle(ControlRef inControl, const ControlFontStyleRec* inStyle);
#endif

#ifdef __cplusplus
}
#endif

#pragma pack(pop)

#endif
