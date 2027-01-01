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

#ifndef _HITOOLBOX_CONTROLS_H_
#define _HITOOLBOX_CONTROLS_H_

// The Control Manager: controls (views) in windows. The values and the functions that exist only
// in the 32-bit Carbon API (CarbonLib heritage) are guarded by !__LP64__, as on macOS.

#include <CoreServices/MacTypes.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <QD/QD.h>
#include <HIToolbox/HIObject.h>
#include <HIToolbox/MacWindows.h>
#include <HIToolbox/Events.h>
#include <HIToolbox/CarbonEventsCore.h>
#include <HIToolbox/Menus.h>
#include <HIToolbox/Drag.h>

#pragma pack(push, 2)

#ifdef __cplusplus
extern "C" {
#endif

typedef ControlRef HIViewRef;
enum { kControlRadioGroupPart = 27 };
typedef SInt16 ControlPartCode;
typedef UInt32 ControlFeatures;
typedef UInt16 ControlSize;
typedef OSType ControlPropertyTag;
typedef SInt16 ControlFocusPart;
#ifndef __LP64__
// Keyboard focus: the control with the focus gets the keyboard events. A control keeps it while hidden or deactivated.
// SetKeyboardFocus with kControlFocusNoPart clears the focus of that control.
OSErr SetKeyboardFocus(WindowRef inWindow, ControlRef inControl, ControlFocusPart inPart);
OSErr GetKeyboardFocus(WindowRef inWindow, ControlRef* outControl);
OSErr ClearKeyboardFocus(WindowRef inWindow);
// Advance and Reverse skip the hidden and deactivated controls and the ones that cannot take the focus
OSErr AdvanceKeyboardFocus(WindowRef inWindow);
OSErr ReverseKeyboardFocus(WindowRef inWindow);
// The default button is clicked by Return and Enter, the cancel button by Escape and Command-period
OSStatus SetWindowDefaultButton(WindowRef inWindow, ControlRef inControl);
OSStatus GetWindowDefaultButton(WindowRef inWindow, ControlRef* outControl);
OSStatus SetWindowCancelButton(WindowRef inWindow, ControlRef inControl);
OSStatus GetWindowCancelButton(WindowRef inWindow, ControlRef* outControl);
struct OpaqueMenuRef;
void SetControlPopupMenuHandle(ControlRef control, struct OpaqueMenuRef* popupMenu);
#endif
typedef SInt16 ControlVariant;
typedef SInt32 ControlProcID;
typedef UInt32 ControlNavigationDirection;

typedef struct ControlID {
	OSType signature;
	SInt32 id;
} ControlID;

typedef struct ControlKind {
	OSType signature;
	OSType kind;
} ControlKind;

typedef struct ControlFontStyleRec {
	SInt16 flags;
	SInt16 font;
	SInt16 size;
	SInt16 style;
	SInt16 mode;
	SInt16 just;
	RGBColor foreColor;
	RGBColor backColor;
} ControlFontStyleRec;
typedef ControlFontStyleRec* ControlFontStylePtr;

typedef void (*ControlActionProcPtr)(ControlRef theControl, ControlPartCode partCode);
typedef ControlActionProcPtr ControlActionUPP;

// What a control that erases itself is drawn on (SetUpControlBackground, a user pane's background function)
typedef struct ControlBackgroundRec
{
	SInt16 depth;
	Boolean colorDevice;
} ControlBackgroundRec;
typedef ControlBackgroundRec* ControlBackgroundPtr;

// Custom controls: a control definition function (Control Manager Reference, "Defining Your Own Controls"). The messages are
// the ones of the classic control definition procedure.
typedef SInt16 ControlDefProcMessage;
enum {
	drawCntl = 0, testCntl = 1, calcCRgns = 2, initCntl = 3, dispCntl = 4, posCntl = 5, thumbCntl = 6, dragCntl = 7,
	autoTrack = 8, calcCntlRgn = 10, calcThumbRgn = 11, drawThumbOutline = 12,
	kControlMsgApplyTextColor = 30
};
typedef SInt32 (*ControlDefProcPtr)(SInt16 varCode, ControlRef theControl, ControlDefProcMessage message, SInt32 param);
typedef ControlDefProcPtr ControlDefUPP;
enum { kControlDefProcPtr = 0, kControlDefObjectClass = 1 };
typedef UInt32 ControlDefType;
typedef struct ControlDefSpec {
	ControlDefType defType;
	union { ControlDefUPP defProc; void* classRef; } u;
} ControlDefSpec;
struct OpaqueCollection;
typedef OSStatus (*ControlCNTLToCollectionProcPtr)(const Rect* bounds, SInt16 value, Boolean visible, SInt16 max,
	SInt16 min, SInt16 procID, SInt32 refCon, ConstStr255Param title, struct OpaqueCollection* collection);
typedef ControlCNTLToCollectionProcPtr ControlCNTLToCollectionUPP;
#ifndef __LP64__
// A control whose definition ID (NewControl's procID, 16 times a resource ID plus a variation code) names inCDEFResID is drawn, hit
// tested and disposed of by the registered function (kControlDefProcPtr), as one of a 'CDEF' resource would be
OSStatus RegisterControlDefinition(SInt16 inCDEFResID, const ControlDefSpec* inControlDef, ControlCNTLToCollectionUPP inConversionProc);
// A control of a definition function, or of a class of RegisterToolboxObjectClass(). initData is what an object gets in
// kEventControlInitialize; it may be NULL.
struct OpaqueCollection;
OSStatus CreateCustomControl(WindowRef owningWindow, const Rect* contRect, const ControlDefSpec* def, struct OpaqueCollection* initData, ControlRef* outControl);
#endif

// Control parts
enum {
	kControlNoPart = 0,
	kControlEntireControl = 0,
	kControlStructureMetaPart = -1,
	kControlLabelPart = 1,
	kControlMenuPart = 2,
	kControlTrianglePart = 4,
	kControlEditTextPart = 5,
	kControlPicturePart = 6,
	kControlButtonPart = 10,
	kControlCheckBoxPart = 11,
	kControlUpButtonPart = 20,
	kControlDownButtonPart = 21,
	kControlPageUpPart = 22,
	kControlPageDownPart = 23,
	kControlListBoxPart = 24,
	kControlIndicatorPart = 129,
	kControlDisabledPart = 254,
	kControlInactivePart = 255,
	kControlFocusNoPart = 0,
	kControlFocusNextPart = -1,
	kControlFocusPrevPart = -2,
};

// Control features
enum {
	kControlSupportsGhosting = 1,
	kControlSupportsEmbedding = 2,
	kControlSupportsFocus = 4,
	kControlWantsIdle = 8,
	kControlWantsActivate = 16,
	kControlHandlesTracking = 32,
	kControlSupportsDataAccess = 64,
	kControlHasSpecialBackground = 128,
	kControlGetsFocusOnClick = 256,
	kControlSupportsCalcBestRect = 512,
	kControlSupportsLiveFeedback = 1024,
	kControlHasRadioBehavior = 2048,
	kControlSupportsDragAndDrop = 4096,
	kControlAutoToggles = 16384,
	kControlSupportsGetRegion = 131072,
	kControlSupportsFlattening = 524288,
	kControlSupportsSetCursor = 1048576,
	kControlSupportsContextualMenus = 2097152,
	kControlSupportsClickActivation = 4194304,
	kControlIdlesWithTimer = 8388608,
};

// Data tags every control has
enum {
	kControlFontStyleTag = 'font',
	kControlKeyFilterTag = 'fltr',
	kControlKindTag = 'kind',
	kControlSizeTag = 'size',
};

enum {
	kControlSizeNormal = 0,
	kControlSizeSmall = 1,
	kControlSizeLarge = 2,
	kControlSizeMini = 3,
	kControlSizeAuto = 65535,
};

enum {
	kControlFontBigSystemFont = -1,
	kControlFontSmallSystemFont = -2,
	kControlFontSmallBoldSystemFont = -3,
	kControlFontViewSystemFont = -4,
};


enum {
	kControlUsesOwningWindowsFontVariant = 1 << 3
};

// Making and disposing of controls
#ifndef __LP64__
ControlRef NewControl(WindowRef owningWindow, const Rect* boundsRect, ConstStr255Param controlTitle, Boolean initiallyVisible, SInt16 initialValue, SInt16 minimumValue, SInt16 maximumValue, SInt16 procID, SInt32 controlReference);
ControlRef GetNewControl(SInt16 resourceID, WindowRef owningWindow);
void DisposeControl(ControlRef theControl);
void KillControls(WindowRef theWindow);
#endif
OSStatus CreateRootControl(WindowRef inWindow, ControlRef* outControl);
OSStatus GetRootControl(WindowRef inWindow, ControlRef* outControl);
OSStatus GetControlByID(WindowRef inWindow, const ControlID* inID, ControlRef* outControl);
#ifndef __LP64__
OSStatus GetControlID(ControlRef inControl, ControlID* outID);
OSStatus SetControlID(ControlRef inControl, const ControlID* inID);
#endif
WindowRef GetControlOwner(ControlRef control);
OSStatus GetControlKind(ControlRef inControl, ControlKind* outControlKind);
OSStatus GetControlFeatures(ControlRef inControl, UInt32* outFeatures);

// Values
SInt16 GetControlValue(ControlRef theControl);
void SetControlValue(ControlRef theControl, SInt16 newValue);
#ifndef __LP64__
SInt32 GetControl32BitValue(ControlRef theControl);
#endif
#ifndef __LP64__
void SetControl32BitValue(ControlRef theControl, SInt32 newValue);
SInt16 GetControlMinimum(ControlRef theControl);
void SetControlMinimum(ControlRef theControl, SInt16 newMinimum);
SInt16 GetControlMaximum(ControlRef theControl);
void SetControlMaximum(ControlRef theControl, SInt16 newMaximum);
#endif
#ifndef __LP64__
SInt32 GetControl32BitMinimum(ControlRef theControl);
#endif
#ifndef __LP64__
void SetControl32BitMinimum(ControlRef theControl, SInt32 newMinimum);
#endif
#ifndef __LP64__
SInt32 GetControl32BitMaximum(ControlRef theControl);
#endif
#ifndef __LP64__
void SetControl32BitMaximum(ControlRef theControl, SInt32 newMaximum);
#endif
#ifndef __LP64__
SInt32 GetControlViewSize(ControlRef theControl);
void SetControlViewSize(ControlRef theControl, SInt32 newViewSize);
typedef struct AuxCtlRec AuxCtlRec;
typedef AuxCtlRec* AuxCtlPtr;
typedef AuxCtlPtr* AuxCtlHandle;
struct AuxCtlRec
{
	Handle acNext;
	ControlRef acOwner;
	Handle acCTable;
	SInt16 acFlags;
	SInt32 acReserved;
	SInt32 acRefCon;
};
Boolean GetAuxiliaryControlRecord(ControlRef theControl, AuxCtlHandle* acHndl);
SInt32 GetControlReference(ControlRef theControl);
SInt16 GetControlVariant(ControlRef theControl);
void SetControlReference(ControlRef theControl, SInt32 data);
#endif
OSStatus SetControlTitleWithCFString(ControlRef inControl, CFStringRef inString);
OSStatus CopyControlTitleAsCFString(ControlRef inControl, CFStringRef* outString);
#ifndef __LP64__
void SetControlTitle(ControlRef theControl, ConstStr255Param title);
void GetControlTitle(ControlRef theControl, Str255 title);
#endif

// Data of a control (the tags are those of the control definition)
OSStatus SetControlData(ControlRef inControl, ControlPartCode inPart, ResType inTagName, Size inSize, const void* inData);
OSStatus GetControlData(ControlRef inControl, ControlPartCode inPart, ResType inTagName, Size inBufferSize, void* inBuffer, Size* outActualSize);
#ifndef __LP64__
OSStatus GetControlDataSize(ControlRef inControl, ControlPartCode inPart, ResType inTagName, Size* outMaxSize);
#endif

// Geometry and state, in window coordinates
Rect* GetControlBounds(ControlRef control, Rect* bounds);
#ifndef __LP64__
void SetControlBounds(ControlRef control, const Rect* bounds);
void MoveControl(ControlRef theControl, SInt16 h, SInt16 v);
void SizeControl(ControlRef theControl, SInt16 w, SInt16 h);
void ShowControl(ControlRef theControl);
void HideControl(ControlRef theControl);
#endif
Boolean IsControlVisible(ControlRef inControl);
OSStatus ActivateControl(ControlRef inControl);
OSStatus DeactivateControl(ControlRef inControl);
Boolean IsControlActive(ControlRef inControl);
OSStatus EnableControl(ControlRef inControl);
OSStatus DisableControl(ControlRef inControl);
#ifndef __LP64__
Boolean IsControlEnabled(ControlRef inControl);
#endif
ControlPartCode GetControlHilite(ControlRef inControl);
#ifndef __LP64__
void HiliteControl(ControlRef theControl, ControlPartCode hiliteState);
void Draw1Control(ControlRef theControl);
void DrawControlInCurrentPort(ControlRef inControl);
OSErr SetControlVisibility(ControlRef inControl, Boolean inIsVisible, Boolean inDoDraw);
MenuHandle GetControlPopupMenuHandle(ControlRef inControl);
void DrawControls(WindowRef theWindow);
void UpdateControls(WindowRef inWindow, RgnHandle inRegion);
#endif

// Mouse
#ifndef __LP64__
ControlPartCode HandleControlClick(ControlRef inControl, Point inWhere, EventModifiers inModifiers, ControlActionUPP inAction);
ControlPartCode TrackControl(ControlRef theControl, Point startPoint, ControlActionUPP actionProc);
ControlPartCode TestControl(ControlRef theControl, Point testPoint);
ControlPartCode FindControl(Point testPoint, WindowRef theWindow, ControlRef* theControl);
#endif
ControlRef FindControlUnderMouse(Point inWhere, WindowRef inWindow, ControlPartCode* outPart);

// Control action functions
#ifndef __LP64__
ControlActionUPP NewControlActionUPP(ControlActionProcPtr userRoutine);
void DisposeControlActionUPP(ControlActionUPP userUPP);
void InvokeControlActionUPP(ControlRef theControl, ControlPartCode partCode, ControlActionUPP userUPP);
void SetControlAction(ControlRef theControl, ControlActionUPP actionProc);
ControlActionUPP GetControlAction(ControlRef theControl);
#endif

// Embedding
#ifndef __LP64__
OSStatus EmbedControl(ControlRef inControl, ControlRef inContainer);
#endif
#ifndef __LP64__
OSStatus AutoEmbedControl(ControlRef inControl, WindowRef inWindow);
#endif
#ifndef __LP64__
OSStatus CountSubControls(ControlRef inControl, UInt16* outNumChildren);
#endif
OSStatus GetIndexedSubControl(ControlRef inControl, UInt16 inIndex, ControlRef* outSubControl);
OSStatus GetSuperControl(ControlRef inControl, ControlRef* outParent);
OSErr SetControlSupervisor(ControlRef inControl, ControlRef inBoss);


// Content of bevel buttons and other controls that show an image
typedef SInt16 ControlContentType;
typedef struct ControlButtonContentInfo {
	ControlContentType contentType;
	union {
		SInt16 resID;
		Handle cIconHandle;
		CGImageRef imageRef;
		Handle iconSuite;
		void* iconRef;
		Handle picture;
		Handle ICONHandle;
	} u;
} ControlButtonContentInfo;
typedef ControlButtonContentInfo* ControlButtonContentInfoPtr;
typedef ControlButtonContentInfo ControlImageContentInfo;

typedef UInt16 ControlSliderOrientation;
enum {
	kControlSliderPointsDownOrRight = 0,
	kControlSliderPointsUpOrLeft = 1,
	kControlSliderDoesNotPoint = 2,
};

// Creating the standard controls. A window is optional: a control made without one is embedded later.
#ifndef __LP64__
OSStatus CreateBevelButtonControl(WindowRef window, const Rect* boundsRect, CFStringRef title, UInt16 thickness, UInt16 behavior, ControlButtonContentInfoPtr info, SInt16 menuID, UInt16 menuBehavior, UInt16 menuPlacement, ControlRef* outControl);
#endif
OSStatus CreatePushButtonControl(WindowRef window, const Rect* boundsRect, CFStringRef title, ControlRef* outControl);
OSStatus CreateCheckBoxControl(WindowRef window, const Rect* boundsRect, CFStringRef title, SInt32 initialValue, Boolean autoToggle, ControlRef* outControl);

enum {
	kControlDisclosureTrianglePointDefault = 0,
	kControlDisclosureTrianglePointRight = 1,
	kControlDisclosureTrianglePointLeft = 2
};
typedef UInt16 ControlDisclosureTriangleOrientation;
OSStatus CreateDisclosureTriangleControl(WindowRef window, const Rect* boundsRect, ControlDisclosureTriangleOrientation orientation, CFStringRef title, SInt32 initialValue, Boolean drawTitle, Boolean autoToggles, ControlRef* outControl);
#ifndef __LP64__
OSStatus CreateRadioButtonControl(WindowRef window, const Rect* boundsRect, CFStringRef title, SInt32 initialValue, Boolean autoToggle, ControlRef* outControl);
#endif
#ifndef __LP64__
OSStatus CreateSliderControl(WindowRef window, const Rect* boundsRect, SInt32 value, SInt32 minimum, SInt32 maximum, ControlSliderOrientation orientation, UInt16 numTickMarks, Boolean liveTracking, ControlActionUPP liveTrackingProc, ControlRef* outControl);
#endif
#ifndef __LP64__
OSStatus CreateScrollBarControl(WindowRef window, const Rect* boundsRect, SInt32 value, SInt32 minimum, SInt32 maximum, SInt32 viewSize, Boolean liveTracking, ControlActionUPP liveTrackingProc, ControlRef* outControl);
#endif
OSStatus CreateStaticTextControl(WindowRef window, const Rect* boundsRect, CFStringRef text, const ControlFontStyleRec* style, ControlRef* outControl);
#ifndef __LP64__
OSStatus CreateGroupBoxControl(WindowRef window, const Rect* boundsRect, CFStringRef title, Boolean primary, ControlRef* outControl);
#endif
#ifndef __LP64__
OSStatus CreateSeparatorControl(WindowRef window, const Rect* boundsRect, ControlRef* outControl);
#endif
OSStatus CreateEditTextControl(WindowRef window, const Rect* boundsRect, CFStringRef text, Boolean isPassword, Boolean useInlineInput, const ControlFontStyleRec* style, ControlRef* outControl);
OSStatus CreatePictureControl(WindowRef window, const Rect* boundsRect, const ControlButtonContentInfo* content, Boolean dontTrack, ControlRef* outControl);
OSStatus CreateIconControl(WindowRef window, const Rect* boundsRect, const ControlButtonContentInfo* icon, Boolean dontTrack, ControlRef* outControl);
#ifndef __LP64__
OSStatus CreateUserPaneControl(WindowRef window, const Rect* boundsRect, UInt32 features, ControlRef* outControl);
#endif
#ifndef __LP64__
OSStatus CreatePopupButtonControl(WindowRef window, const Rect* boundsRect, CFStringRef title, SInt16 menuID, Boolean variableWidth, SInt16 titleWidth, SInt16 titleJustification, UInt8 titleStyle, ControlRef* outControl);
#endif
#ifndef __LP64__
OSStatus CreateProgressBarControl(WindowRef window, const Rect* boundsRect, SInt32 value, SInt32 minimum, SInt32 maximum, Boolean indeterminate, ControlRef* outControl);
#endif

// Command IDs and properties
OSStatus SetControlCommandID(ControlRef inControl, UInt32 inCommandID);
#ifndef __LP64__
OSStatus GetControlCommandID(ControlRef inControl, UInt32* outCommandID);
#endif
OSStatus SetControlProperty(ControlRef control, OSType propertyCreator, OSType propertyTag, ByteCount propertySize, const void* propertyData);
OSStatus GetControlProperty(ControlRef control, OSType propertyCreator, OSType propertyTag, ByteCount bufferSize, ByteCount* actualSize, void* propertyBuffer);
OSStatus GetControlPropertySize(ControlRef control, OSType propertyCreator, OSType propertyTag, UInt32* size);
OSStatus GetControlPropertyAttributes(ControlRef control, OSType propertyCreator, OSType propertyTag, UInt32* attributes);
OSStatus ChangeControlPropertyAttributes(ControlRef control, OSType propertyCreator, OSType propertyTag, UInt32 attributesToSet, UInt32 attributesToClear);
OSStatus RemoveControlProperty(ControlRef control, OSType propertyCreator, OSType propertyTag);

// Bevel button menus
#ifndef __LP64__
SInt16 GetBevelButtonMenuValue(ControlRef inButton, MenuItemIndex* outValue);
#endif
#ifndef __LP64__
OSStatus SetBevelButtonMenuValue(ControlRef inButton, MenuItemIndex inValue);
#endif

#ifndef __LP64__
typedef SInt16 ControlKeyFilterResult;
enum {
	kControlKeyFilterBlockKey = 0,
	kControlKeyFilterPassKey = 1,
};
typedef ControlKeyFilterResult (*ControlKeyFilterProcPtr)(ControlRef theControl, SInt16* keyCode, SInt16* charCode, EventModifiers* modifiers);
typedef ControlKeyFilterProcPtr ControlKeyFilterUPP;
typedef OSStatus (*ControlColorProcPtr)(ControlRef inControl, SInt16 inMessage, SInt16 inDrawDepth, Boolean inDrawInColor);
typedef ControlColorProcPtr ControlColorUPP;
typedef UInt32 ClickActivationResult;
enum {
	kDoNotActivateAndIgnoreClick = 0,
	kDoNotActivateAndHandleClick = 1,
	kActivateAndIgnoreClick = 2,
	kActivateAndHandleClick = 3,
};

ControlDefUPP NewControlDefUPP(ControlDefProcPtr userRoutine);
void DisposeControlDefUPP(ControlDefUPP userUPP);
SInt32 InvokeControlDefUPP(SInt16 varCode, ControlRef theControl, ControlDefProcMessage message, SInt32 param, ControlDefUPP userUPP);
ControlKeyFilterUPP NewControlKeyFilterUPP(ControlKeyFilterProcPtr userRoutine);
void DisposeControlKeyFilterUPP(ControlKeyFilterUPP userUPP);
ControlKeyFilterResult InvokeControlKeyFilterUPP(ControlRef theControl, SInt16* keyCode, SInt16* charCode, EventModifiers* modifiers, ControlKeyFilterUPP userUPP);
ControlCNTLToCollectionUPP NewControlCNTLToCollectionUPP(ControlCNTLToCollectionProcPtr userRoutine);
void DisposeControlCNTLToCollectionUPP(ControlCNTLToCollectionUPP userUPP);
OSStatus InvokeControlCNTLToCollectionUPP(const Rect* bounds, SInt16 value, Boolean visible, SInt16 max,
	SInt16 min, SInt16 procID, SInt32 refCon, ConstStr255Param title, struct OpaqueCollection* collection, ControlCNTLToCollectionUPP userUPP);
ControlColorUPP NewControlColorUPP(ControlColorProcPtr userRoutine);
void DisposeControlColorUPP(ControlColorUPP userUPP);
OSStatus InvokeControlColorUPP(ControlRef inControl, SInt16 inMessage, SInt16 inDrawDepth, Boolean inDrawInColor, ControlColorUPP userUPP);
OSStatus SetControlColorProc(ControlRef inControl, ControlColorUPP inProc);
OSErr SetUpControlTextColor(ControlRef inControl, SInt16 inDepth, Boolean inIsColorDevice);

Boolean IsValidControlHandle(ControlRef theControl);
OSStatus HandleControlContextualMenuClick(ControlRef inControl, Point inWhere, Boolean* menuDisplayed);
OSStatus GetControlClickActivation(ControlRef inControl, Point inWhere, EventModifiers inModifiers, ClickActivationResult* outResult);
ControlPartCode HandleControlKey(ControlRef inControl, SInt16 inKeyCode, SInt16 inCharCode, EventModifiers inModifiers);
OSStatus HandleControlSetCursor(ControlRef control, Point localPoint, EventModifiers modifiers, Boolean* cursorWasSet);
OSStatus GetControlRegion(ControlRef inControl, ControlPartCode inPart, RgnHandle outRegion);
SInt32 SendControlMessage(ControlRef inControl, SInt16 inMessage, void* inParam);
void DragControl(ControlRef theControl, Point startPoint, const Rect* limitRect, const Rect* slopRect, DragConstraint axis);
Boolean IsControlHilited(ControlRef control);
Handle GetControlDataHandle(ControlRef control);
void SetControlDataHandle(ControlRef control, Handle dataHandle);
short GetControlPopupMenuID(ControlRef control);
void SetControlPopupMenuID(ControlRef control, short menuID);
enum {
	kDragTrackingEnterControl = 2,
	kDragTrackingInControl = 3,
	kDragTrackingLeaveControl = 4,
};
OSErr DumpControlHierarchy(WindowRef inWindow, const FSSpec* inDumpFile);
OSStatus HandleControlDragTracking(ControlRef inControl, DragTrackingMessage inMessage, DragReference inDrag, Boolean* outLikesDrag);
OSStatus HandleControlDragReceive(ControlRef inControl, DragReference inDrag);
OSStatus SetControlDragTrackingEnabled(ControlRef inControl, Boolean inTracks);
OSStatus IsControlDragTrackingEnabled(ControlRef inControl, Boolean* outTracks);
OSStatus SetAutomaticControlDragTrackingEnabledForWindow(WindowRef inWindow, Boolean inTracks);
OSStatus IsAutomaticControlDragTrackingEnabledForWindow(WindowRef inWindow, Boolean* outTracks);
#endif

#ifdef __cplusplus
}
#endif

#pragma pack(pop)

#endif
