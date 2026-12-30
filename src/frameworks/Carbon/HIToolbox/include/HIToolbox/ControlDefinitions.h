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
#include <HIToolbox/HIDataBrowser.h>
#include <HIToolbox/MacHelp.h>
#include <HIServices/Icons.h>
#include <CoreServices/CoreServices.h>

#ifndef __LP64__
typedef UInt16 ControlPopupArrowOrientation;
typedef UInt16 ControlPopupArrowSize;
typedef UInt16 ControlPushButtonIconAlignment;

enum {
	kControlPopupButtonMenuRefTag = 'mhan',
	kControlPopupButtonMenuHandleTag = kControlPopupButtonMenuRefTag
};

enum {
	kControlGroupBoxCheckBoxProc = 161,
	kControlGroupBoxPopupButtonProc = 162,
	kControlGroupBoxSecondaryTextTitleProc = 164,
	kControlGroupBoxSecondaryCheckBoxProc = 165,
	kControlGroupBoxSecondaryPopupButtonProc = 166,
	kControlKindGroupBox = 'grpb',
	kControlKindCheckGroupBox = 'cgrp',
	kControlKindPopupGroupBox = 'pgrp',
	kControlGroupBoxMenuHandleTag = 'mhan',
	kControlGroupBoxMenuRefTag = 'mhan',
	kControlGroupBoxFontStyleTag = kControlFontStyleTag,
	kControlGroupBoxTitleRectTag = 'trec',
	kControlGroupBoxFrameRectTag = 'frec',
	kControlPopupArrowEastProc = 192,
	kControlPopupArrowWestProc = 193,
	kControlPopupArrowNorthProc = 194,
	kControlPopupArrowSouthProc = 195,
	kControlPopupArrowSmallEastProc = 196,
	kControlPopupArrowSmallWestProc = 197,
	kControlPopupArrowSmallNorthProc = 198,
	kControlPopupArrowSmallSouthProc = 199,
	kControlPopupArrowOrientationEast = 0,
	kControlPopupArrowOrientationWest = 1,
	kControlPopupArrowOrientationNorth = 2,
	kControlPopupArrowOrientationSouth = 3,
	kControlPopupArrowSizeNormal = 0,
	kControlPopupArrowSizeSmall = 1,
	kControlKindPopupArrow = 'parr',
	kControlPushButLeftIconProc = 374,
	kControlPushButRightIconProc = 375,
	kControlPushButtonIconOnLeft = 6,
	kControlPushButtonIconOnRight = 7,
	kControlKindPushIconButton = 'picn',
	kControlRadioGroupProc = 416,
	kControlKindRadioGroup = 'rgrp',
	kControlScrollTextBoxProc = 432,
	kControlScrollTextBoxAutoScrollProc = 433,
	kControlKindScrollingTextBox = 'stbx',
	kControlScrollTextBoxDelayBeforeAutoScrollTag = 'stdl',
	kControlScrollTextBoxDelayBetweenAutoScrollTag = 'scdl',
	kControlScrollTextBoxAutoScrollAmountTag = 'samt',
	kControlScrollTextBoxContentsTag = 'tres',
	kControlScrollTextBoxAnimatingTag = 'anim',
	kControlKindDisclosureButton = 'disb',
	kControlDisclosureButtonClosed = 0,
	kControlDisclosureButtonDisclosed = 1,
};

OSStatus CreateCheckGroupBoxControl(WindowRef window, const Rect* boundsRect, CFStringRef title, SInt32 initialValue, Boolean primary, Boolean autoToggle, ControlRef* outControl);
OSStatus CreatePopupGroupBoxControl(WindowRef window, const Rect* boundsRect, CFStringRef title, Boolean primary, SInt16 menuID, Boolean variableWidth, SInt16 titleWidth, SInt16 titleJustification, Style titleStyle, ControlRef* outControl);
OSStatus CreatePopupArrowControl(WindowRef window, const Rect* boundsRect, ControlPopupArrowOrientation orientation, ControlPopupArrowSize size, ControlRef* outControl);
OSStatus CreatePushButtonWithIconControl(WindowRef window, const Rect* boundsRect, CFStringRef title, ControlButtonContentInfo* icon, ControlPushButtonIconAlignment iconAlignment, ControlRef* outControl);
OSStatus CreateRadioGroupControl(WindowRef window, const Rect* boundsRect, ControlRef* outControl);
OSStatus CreateScrollingTextBoxControl(WindowRef window, const Rect* boundsRect, SInt16 contentResID, Boolean autoScroll, UInt32 delayBeforeAutoScroll, UInt32 delayBetweenAutoScroll, UInt16 autoScrollAmount, ControlRef* outControl);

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

typedef SInt16 ControlButtonGraphicAlignment;
typedef SInt16 ControlButtonTextAlignment;
typedef SInt16 ControlButtonTextPlacement;
enum {
	kControlBevelButtonAlignSysDirection = -1,
	kControlBevelButtonAlignCenter = 0,
	kControlBevelButtonAlignLeft = 1,
	kControlBevelButtonAlignRight = 2,
	kControlBevelButtonAlignTop = 3,
	kControlBevelButtonAlignBottom = 4,
	kControlBevelButtonAlignTopLeft = 5,
	kControlBevelButtonAlignBottomLeft = 6,
	kControlBevelButtonAlignTopRight = 7,
	kControlBevelButtonAlignBottomRight = 8,
};
// The values of TextEdit's justification constants
enum {
	kControlBevelButtonAlignTextSysDirection = 0,
	kControlBevelButtonAlignTextCenter = 1,
	kControlBevelButtonAlignTextFlushRight = -1,
	kControlBevelButtonAlignTextFlushLeft = -2,
};
enum {
	kControlBevelButtonPlaceSysDirection = -1,
	kControlBevelButtonPlaceNormally = 0,
	kControlBevelButtonPlaceToRightOfGraphic = 1,
	kControlBevelButtonPlaceToLeftOfGraphic = 2,
	kControlBevelButtonPlaceBelowGraphic = 3,
	kControlBevelButtonPlaceAboveGraphic = 4,
};
enum { kControlTriangleLastValueTag = 'last' };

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
OSErr GetBevelButtonMenuHandle(ControlRef inButton, MenuHandle* outHandle);
OSErr SetBevelButtonTransform(ControlRef inButton, IconTransformType transform);
OSErr SetBevelButtonGraphicAlignment(ControlRef inButton, ControlButtonGraphicAlignment inAlign, SInt16 inHOffset, SInt16 inVOffset);
OSErr SetBevelButtonTextAlignment(ControlRef inButton, ControlButtonTextAlignment inAlign, SInt16 inHOffset);
OSErr SetBevelButtonTextPlacement(ControlRef inButton, ControlButtonTextPlacement inWhere);
OSErr SetDisclosureTriangleLastValue(ControlRef inTabControl, SInt16 inValue);
OSErr GetTabContentRect(ControlRef inTabControl, Rect* outContentRect);
OSErr SetTabEnabled(ControlRef inTabControl, SInt16 inTabToHilite, Boolean inEnabled);
OSStatus CreateDisclosureButtonControl(WindowRef inWindow, const Rect* inBoundsRect, SInt32 inValue, Boolean inAutoToggles, ControlRef* outControl);
OSStatus CreateRelevanceBarControl(WindowRef window, const Rect* boundsRect, SInt32 value, SInt32 minimum, SInt32 maximum, ControlRef* outControl);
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

#if !__LP64__
OSStatus GetDataBrowserItemDataMinimum(DataBrowserItemDataRef itemData, SInt32* theData);
OSStatus SetDataBrowserItemDataMinimum(DataBrowserItemDataRef itemData, SInt32 theData);
OSStatus GetDataBrowserItemDataMaximum(DataBrowserItemDataRef itemData, SInt32* theData);
OSStatus SetDataBrowserItemDataMaximum(DataBrowserItemDataRef itemData, SInt32 theData);
OSStatus GetDataBrowserItemDataMenuRef(DataBrowserItemDataRef itemData, MenuRef* theData);
OSStatus SetDataBrowserItemDataMenuRef(DataBrowserItemDataRef itemData, MenuRef theData);
OSStatus GetDataBrowserItemDataRGBColor(DataBrowserItemDataRef itemData, RGBColor* theData);
OSStatus SetDataBrowserItemDataRGBColor(DataBrowserItemDataRef itemData, const RGBColor* theData);
OSStatus GetDataBrowserItemDataDrawState(DataBrowserItemDataRef itemData, ThemeDrawState* theData);
OSStatus SetDataBrowserItemDataDrawState(DataBrowserItemDataRef itemData, ThemeDrawState theData);
OSStatus GetDataBrowserItemDataIconTransform(DataBrowserItemDataRef itemData, IconTransformType* theData);
OSStatus SetDataBrowserItemDataIconTransform(DataBrowserItemDataRef itemData, IconTransformType theData);
OSStatus GetDataBrowserItemDataLongDateTime(DataBrowserItemDataRef itemData, LongDateTime* theData);
OSStatus SetDataBrowserItemDataLongDateTime(DataBrowserItemDataRef itemData, const LongDateTime* theData);
OSStatus GetDataBrowserPropertyFlags(ControlRef browser, DataBrowserPropertyID property, DataBrowserPropertyFlags* flags);
OSStatus SetDataBrowserPropertyFlags(ControlRef browser, DataBrowserPropertyID property, DataBrowserPropertyFlags flags);
OSStatus GetDataBrowserTableViewColumnPosition(ControlRef browser, DataBrowserTableViewColumnID column, DataBrowserTableViewColumnIndex* position);
OSStatus SetDataBrowserTableViewColumnPosition(ControlRef browser, DataBrowserTableViewColumnID column, DataBrowserTableViewColumnIndex position);
OSStatus GetDataBrowserListViewHeaderDesc(ControlRef browser, DataBrowserTableViewColumnID column, DataBrowserListViewHeaderDesc* desc);
OSStatus SetDataBrowserListViewHeaderDesc(ControlRef browser, DataBrowserTableViewColumnID column, DataBrowserListViewHeaderDesc* desc);
OSStatus GetDataBrowserListViewUsePlainBackground(ControlRef browser, Boolean* usePlainBackground);
OSStatus SetDataBrowserListViewUsePlainBackground(ControlRef browser, Boolean usePlainBackground);
OSStatus GetDataBrowserTarget(ControlRef browser, DataBrowserItemID* target);
OSStatus SetDataBrowserTarget(ControlRef browser, DataBrowserItemID target);
OSStatus GetDataBrowserActiveItems(ControlRef browser, Boolean* active);
OSStatus SetDataBrowserActiveItems(ControlRef browser, Boolean active);
OSStatus GetDataBrowserScrollBarInset(ControlRef browser, Rect* insetRect);
OSStatus SetDataBrowserScrollBarInset(ControlRef browser, Rect* insetRect);
OSStatus SetDataBrowserTableViewItemRowHeight(ControlRef browser, DataBrowserItemID item, UInt16 height);
OSStatus GetDataBrowserTableViewItemRowHeight(ControlRef browser, DataBrowserItemID item, UInt16* height);
OSStatus SetDataBrowserTableViewGeometry(ControlRef browser, Boolean variableWidthColumns, Boolean variableHeightRows);
OSStatus GetDataBrowserTableViewGeometry(ControlRef browser, Boolean* variableWidthColumns, Boolean* variableHeightRows);
OSStatus GetDataBrowserColumnViewPath(ControlRef browser, Handle path);
OSStatus GetDataBrowserColumnViewPathLength(ControlRef browser, UInt32* pathLength);
OSStatus SetDataBrowserColumnViewPath(ControlRef browser, UInt32 length, const DataBrowserItemID* path);
OSStatus SetDataBrowserColumnViewDisplayType(ControlRef browser, DataBrowserPropertyType propertyType);
OSStatus GetDataBrowserColumnViewDisplayType(ControlRef browser, DataBrowserPropertyType* propertyType);

typedef OptionBits DataBrowserDragFlags;
typedef SInt16 DataBrowserTrackingResult;

typedef void (*ControlEditTextValidationProcPtr)(ControlRef control);
typedef ControlEditTextValidationProcPtr ControlEditTextValidationUPP;

typedef void (*DataBrowserDrawItemProcPtr)(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID property,
	DataBrowserItemState itemState, const Rect* theRect, SInt16 gdDepth, Boolean colorDevice);
typedef DataBrowserDrawItemProcPtr DataBrowserDrawItemUPP;

typedef Boolean (*DataBrowserEditItemProcPtr)(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID property,
	CFStringRef theString, Rect* maxEditTextRect, Boolean* shrinkToFit);
typedef DataBrowserEditItemProcPtr DataBrowserEditItemUPP;

typedef Boolean (*DataBrowserHitTestProcPtr)(ControlRef browser, DataBrowserItemID itemID, DataBrowserPropertyID property,
	const Rect* theRect, const Rect* mouseRect);
typedef DataBrowserHitTestProcPtr DataBrowserHitTestUPP;

typedef DataBrowserTrackingResult (*DataBrowserTrackingProcPtr)(ControlRef browser, DataBrowserItemID itemID,
	DataBrowserPropertyID property, const Rect* theRect, Point startPt, EventModifiers modifiers);
typedef DataBrowserTrackingProcPtr DataBrowserTrackingUPP;

typedef void (*DataBrowserItemDragRgnProcPtr)(ControlRef browser, DataBrowserItemID itemID, DataBrowserPropertyID property,
	const Rect* theRect, RgnHandle dragRgn);
typedef DataBrowserItemDragRgnProcPtr DataBrowserItemDragRgnUPP;

typedef DataBrowserDragFlags (*DataBrowserItemAcceptDragProcPtr)(ControlRef browser, DataBrowserItemID itemID,
	DataBrowserPropertyID property, const Rect* theRect, DragReference theDrag);
typedef DataBrowserItemAcceptDragProcPtr DataBrowserItemAcceptDragUPP;

typedef Boolean (*DataBrowserItemReceiveDragProcPtr)(ControlRef browser, DataBrowserItemID itemID,
	DataBrowserPropertyID property, DataBrowserDragFlags dragFlags, DragReference theDrag);
typedef DataBrowserItemReceiveDragProcPtr DataBrowserItemReceiveDragUPP;

typedef UniChar** UniCharArrayHandle;
typedef Boolean (*EditUnicodePostUpdateProcPtr)(UniCharArrayHandle uniText, UniCharCount uniTextLength,
	UniCharArrayOffset iStartOffset, UniCharArrayOffset iEndOffset, void* refcon);
typedef EditUnicodePostUpdateProcPtr EditUnicodePostUpdateUPP;

ControlEditTextValidationUPP NewControlEditTextValidationUPP(ControlEditTextValidationProcPtr userRoutine);
void DisposeControlEditTextValidationUPP(ControlEditTextValidationUPP userUPP);
void InvokeControlEditTextValidationUPP(ControlRef control, ControlEditTextValidationUPP userUPP);

void InvokeDataBrowserItemUPP(DataBrowserItemID item, DataBrowserItemState state, void* clientData,
	DataBrowserItemUPP userUPP);

OSStatus InvokeDataBrowserItemDataUPP(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID property,
	DataBrowserItemDataRef itemData, Boolean setValue, DataBrowserItemDataUPP userUPP);

Boolean InvokeDataBrowserItemCompareUPP(ControlRef browser, DataBrowserItemID itemOne, DataBrowserItemID itemTwo,
	DataBrowserPropertyID sortProperty, DataBrowserItemCompareUPP userUPP);

void InvokeDataBrowserItemNotificationWithItemUPP(ControlRef browser, DataBrowserItemID item,
	DataBrowserItemNotification message, DataBrowserItemDataRef itemData, DataBrowserItemNotificationWithItemUPP userUPP);

void InvokeDataBrowserItemNotificationUPP(ControlRef browser, DataBrowserItemID item, DataBrowserItemNotification message,
	DataBrowserItemNotificationUPP userUPP);

DataBrowserAddDragItemUPP NewDataBrowserAddDragItemUPP(DataBrowserAddDragItemProcPtr userRoutine);
void DisposeDataBrowserAddDragItemUPP(DataBrowserAddDragItemUPP userUPP);
Boolean InvokeDataBrowserAddDragItemUPP(ControlRef browser, DragReference theDrag, DataBrowserItemID item,
	ItemReference* itemRef, DataBrowserAddDragItemUPP userUPP);

DataBrowserAcceptDragUPP NewDataBrowserAcceptDragUPP(DataBrowserAcceptDragProcPtr userRoutine);
void DisposeDataBrowserAcceptDragUPP(DataBrowserAcceptDragUPP userUPP);
Boolean InvokeDataBrowserAcceptDragUPP(ControlRef browser, DragReference theDrag, DataBrowserItemID item,
	DataBrowserAcceptDragUPP userUPP);

DataBrowserReceiveDragUPP NewDataBrowserReceiveDragUPP(DataBrowserReceiveDragProcPtr userRoutine);
void DisposeDataBrowserReceiveDragUPP(DataBrowserReceiveDragUPP userUPP);
Boolean InvokeDataBrowserReceiveDragUPP(ControlRef browser, DragReference theDrag, DataBrowserItemID item,
	DataBrowserReceiveDragUPP userUPP);

DataBrowserPostProcessDragUPP NewDataBrowserPostProcessDragUPP(DataBrowserPostProcessDragProcPtr userRoutine);
void DisposeDataBrowserPostProcessDragUPP(DataBrowserPostProcessDragUPP userUPP);
void InvokeDataBrowserPostProcessDragUPP(ControlRef browser, DragReference theDrag, OSStatus trackDragResult,
	DataBrowserPostProcessDragUPP userUPP);

DataBrowserGetContextualMenuUPP NewDataBrowserGetContextualMenuUPP(DataBrowserGetContextualMenuProcPtr userRoutine);
void DisposeDataBrowserGetContextualMenuUPP(DataBrowserGetContextualMenuUPP userUPP);
void InvokeDataBrowserGetContextualMenuUPP(ControlRef browser, MenuRef* menu, UInt32* helpType, CFStringRef* helpItemString,
	AEDesc* selection, DataBrowserGetContextualMenuUPP userUPP);

DataBrowserSelectContextualMenuUPP NewDataBrowserSelectContextualMenuUPP(DataBrowserSelectContextualMenuProcPtr userRoutine);
void DisposeDataBrowserSelectContextualMenuUPP(DataBrowserSelectContextualMenuUPP userUPP);
void InvokeDataBrowserSelectContextualMenuUPP(ControlRef browser, MenuRef menu, UInt32 selectionType, SInt16 menuID,
	MenuItemIndex menuItem, DataBrowserSelectContextualMenuUPP userUPP);

DataBrowserItemHelpContentUPP NewDataBrowserItemHelpContentUPP(DataBrowserItemHelpContentProcPtr userRoutine);
void DisposeDataBrowserItemHelpContentUPP(DataBrowserItemHelpContentUPP userUPP);
void InvokeDataBrowserItemHelpContentUPP(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID property,
	HMContentRequest inRequest, HMContentProvidedType* outContentProvided, HMHelpContentPtr ioHelpContent,
	DataBrowserItemHelpContentUPP userUPP);

enum {
	kDataBrowserContentHit = 1,
	kDataBrowserNothingHit = 0,
	kDataBrowserStopTracking = -1
};

enum { kDataBrowserLatestCustomCallbacks = 0 };

typedef struct DataBrowserCustomCallbacks {
	UInt32 version;
	union {
		struct {
			DataBrowserDrawItemUPP drawItemCallback;
			DataBrowserEditItemUPP editTextCallback;
			DataBrowserHitTestUPP hitTestCallback;
			DataBrowserTrackingUPP trackingCallback;
			DataBrowserItemDragRgnUPP dragRegionCallback;
			DataBrowserItemAcceptDragUPP acceptDragCallback;
			DataBrowserItemReceiveDragUPP receiveDragCallback;
		} v1;
	} u;
} DataBrowserCustomCallbacks;

#define InitializeDataBrowserCustomCallbacks(callbacks, vers) \
	do { (callbacks)->version = (vers); InitDataBrowserCustomCallbacks(callbacks); } while (0)

typedef struct DataBrowserAccessibilityItemInfoV0 {
	DataBrowserItemID container, item;
	DataBrowserPropertyID columnProperty;
	DataBrowserPropertyPart propertyPart;
} DataBrowserAccessibilityItemInfoV0;

typedef struct DataBrowserAccessibilityItemInfoV1 {
	DataBrowserItemID container, item;
	DataBrowserPropertyID columnProperty;
	DataBrowserPropertyPart propertyPart;
	DataBrowserTableViewRowIndex rowIndex;
	DataBrowserTableViewColumnIndex columnIndex;
} DataBrowserAccessibilityItemInfoV1;

typedef struct DataBrowserAccessibilityItemInfo {
	UInt32 version;
	union {
		DataBrowserAccessibilityItemInfoV0 v0;
		DataBrowserAccessibilityItemInfoV1 v1;
	} u;
} DataBrowserAccessibilityItemInfo;

OSStatus DataBrowserSetMetric(ControlRef inDataBrowser, DataBrowserMetric inMetric, Boolean inUseDefaultValue, float inValue);
OSStatus DataBrowserGetMetric(ControlRef inDataBrowser, DataBrowserMetric inMetric, Boolean* outUsingDefaultValue, float* outValue);
Boolean EnableDataBrowserEditCommand(ControlRef browser, DataBrowserEditCommand command);
OSStatus ExecuteDataBrowserEditCommand(ControlRef browser, DataBrowserEditCommand command);
OSStatus MoveDataBrowserSelectionAnchor(ControlRef browser, DataBrowserSelectionAnchorDirection direction, Boolean extendSelection);
OSStatus SetDataBrowserUserState(ControlRef browser, CFDictionaryRef stateInfo);
OSStatus GetDataBrowserUserState(ControlRef browser, CFDictionaryRef* stateInfo);
OSStatus SetDataBrowserEditText(ControlRef browser, CFStringRef text);
OSStatus CopyDataBrowserEditText(ControlRef browser, CFStringRef* text);
OSStatus GetDataBrowserEditText(ControlRef browser, CFMutableStringRef text);
OSStatus SetDataBrowserEditItem(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID property);
OSStatus GetDataBrowserEditItem(ControlRef browser, DataBrowserItemID* item, DataBrowserPropertyID* property);
OSStatus InitDataBrowserCustomCallbacks(DataBrowserCustomCallbacks* callbacks);
OSStatus GetDataBrowserCustomCallbacks(ControlRef browser, DataBrowserCustomCallbacks* callbacks);
OSStatus SetDataBrowserCustomCallbacks(ControlRef browser, const DataBrowserCustomCallbacks* callbacks);
OSStatus SetDataBrowserTableViewHiliteStyle(ControlRef browser, DataBrowserTableViewHiliteStyle hiliteStyle);
OSStatus GetDataBrowserTableViewHiliteStyle(ControlRef browser, DataBrowserTableViewHiliteStyle* hiliteStyle);
OSStatus SetDataBrowserTableViewItemRow(ControlRef browser, DataBrowserItemID item, DataBrowserTableViewRowIndex row);
OSStatus AutoSizeDataBrowserListViewColumns(ControlRef browser);
OSStatus AXUIElementGetDataBrowserItemInfo(AXUIElementRef inElement, ControlRef inDataBrowser, UInt32 inDesiredInfoVersion, DataBrowserAccessibilityItemInfo* outInfo);
AXUIElementRef AXUIElementCreateWithDataBrowserAndItemInfo(ControlRef inDataBrowser, const DataBrowserAccessibilityItemInfo* inInfo);

DataBrowserDrawItemUPP NewDataBrowserDrawItemUPP(DataBrowserDrawItemProcPtr userRoutine);
void DisposeDataBrowserDrawItemUPP(DataBrowserDrawItemUPP userUPP);
void InvokeDataBrowserDrawItemUPP(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID property,
	DataBrowserItemState itemState, const Rect* theRect, SInt16 gdDepth, Boolean colorDevice, DataBrowserDrawItemUPP userUPP);

DataBrowserEditItemUPP NewDataBrowserEditItemUPP(DataBrowserEditItemProcPtr userRoutine);
void DisposeDataBrowserEditItemUPP(DataBrowserEditItemUPP userUPP);
Boolean InvokeDataBrowserEditItemUPP(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID property,
	CFStringRef theString, Rect* maxEditTextRect, Boolean* shrinkToFit, DataBrowserEditItemUPP userUPP);

DataBrowserHitTestUPP NewDataBrowserHitTestUPP(DataBrowserHitTestProcPtr userRoutine);
void DisposeDataBrowserHitTestUPP(DataBrowserHitTestUPP userUPP);
Boolean InvokeDataBrowserHitTestUPP(ControlRef browser, DataBrowserItemID itemID, DataBrowserPropertyID property,
	const Rect* theRect, const Rect* mouseRect, DataBrowserHitTestUPP userUPP);

DataBrowserTrackingUPP NewDataBrowserTrackingUPP(DataBrowserTrackingProcPtr userRoutine);
void DisposeDataBrowserTrackingUPP(DataBrowserTrackingUPP userUPP);
DataBrowserTrackingResult InvokeDataBrowserTrackingUPP(ControlRef browser, DataBrowserItemID itemID,
	DataBrowserPropertyID property, const Rect* theRect, Point startPt, EventModifiers modifiers, DataBrowserTrackingUPP userUPP);

DataBrowserItemDragRgnUPP NewDataBrowserItemDragRgnUPP(DataBrowserItemDragRgnProcPtr userRoutine);
void DisposeDataBrowserItemDragRgnUPP(DataBrowserItemDragRgnUPP userUPP);
void InvokeDataBrowserItemDragRgnUPP(ControlRef browser, DataBrowserItemID itemID, DataBrowserPropertyID property,
	const Rect* theRect, RgnHandle dragRgn, DataBrowserItemDragRgnUPP userUPP);

DataBrowserItemAcceptDragUPP NewDataBrowserItemAcceptDragUPP(DataBrowserItemAcceptDragProcPtr userRoutine);
void DisposeDataBrowserItemAcceptDragUPP(DataBrowserItemAcceptDragUPP userUPP);
DataBrowserDragFlags InvokeDataBrowserItemAcceptDragUPP(ControlRef browser, DataBrowserItemID itemID,
	DataBrowserPropertyID property, const Rect* theRect, DragReference theDrag, DataBrowserItemAcceptDragUPP userUPP);

DataBrowserItemReceiveDragUPP NewDataBrowserItemReceiveDragUPP(DataBrowserItemReceiveDragProcPtr userRoutine);
void DisposeDataBrowserItemReceiveDragUPP(DataBrowserItemReceiveDragUPP userUPP);
Boolean InvokeDataBrowserItemReceiveDragUPP(ControlRef browser, DataBrowserItemID itemID, DataBrowserPropertyID property,
	DataBrowserDragFlags dragFlags, DragReference theDrag, DataBrowserItemReceiveDragUPP userUPP);

EditUnicodePostUpdateUPP NewEditUnicodePostUpdateUPP(EditUnicodePostUpdateProcPtr userRoutine);
void DisposeEditUnicodePostUpdateUPP(EditUnicodePostUpdateUPP userUPP);
Boolean InvokeEditUnicodePostUpdateUPP(UniCharArrayHandle uniText, UniCharCount uniTextLength,
	UniCharArrayOffset iStartOffset, UniCharArrayOffset iEndOffset, void* refcon, EditUnicodePostUpdateUPP userUPP);

#endif

#ifdef __cplusplus
}
#endif

#pragma pack(pop)

#endif
