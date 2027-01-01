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

#ifndef MACWINDOWS_H
#define MACWINDOWS_H

#include <CoreServices/CoreServices.h>
#include <HIToolbox/HIGeometry.h>
#include <HIToolbox/HIToolbar.h>
#include <HIToolbox/CarbonEventsCore.h>
#include "CoreServices/MacTypes.h"
#include <CoreFoundation/CoreFoundation.h>
#include <stdint.h>
#include <QD/QD.h>

#pragma pack(push, 2)

#ifdef __cplusplus
extern "C" {
#endif

typedef WindowRef HIWindowRef;
typedef struct OpaqueWindowGroupRef* WindowGroupRef;
struct EventRecord;

typedef UInt32 WindowClass;
typedef UInt32 WindowAttributes;
typedef UInt32 WindowGroupAttributes;
typedef UInt16 WindowRegionCode;
typedef UInt32 WindowModality;
typedef UInt32 WindowPositionMethod;
typedef UInt32 WindowActivationScope;
typedef SInt16 WindowPartCode;

typedef void* TransitionWindowOptions;
typedef uint32_t WindowTransitionAction;
typedef uint32_t WindowTransitionEffect;

enum {
	kAlertWindowClass = 1,
	kMovableAlertWindowClass = 2,
	kModalWindowClass = 3,
	kMovableModalWindowClass = 4,
	kFloatingWindowClass = 5,
	kDocumentWindowClass = 6,
	kUtilityWindowClass = 8,
	kHelpWindowClass = 10,
	kSheetWindowClass = 11,
	kToolbarWindowClass = 12,
	kPlainWindowClass = 13,
	kOverlayWindowClass = 14,
	kSheetAlertWindowClass = 15,
	kAltPlainWindowClass = 16,
	kSimpleWindowClass = 18,
	kDrawerWindowClass = 20,
	kAllWindowClasses = 0xFFFFFFFFu
};

enum {
	kWindowNoAttributes = 0,
	kWindowCloseBoxAttribute = 1u << 0,
	kWindowHorizontalZoomAttribute = 1u << 1,
	kWindowVerticalZoomAttribute = 1u << 2,
	kWindowFullZoomAttribute = kWindowHorizontalZoomAttribute | kWindowVerticalZoomAttribute,
	kWindowCollapseBoxAttribute = 1u << 3,
	kWindowResizableAttribute = 1u << 4,
	kWindowSideTitlebarAttribute = 1u << 5,
	kWindowToolbarAttribute = 1u << 6,
	kWindowMetalAttribute = 1u << 8,
	kWindowNoTitleBarAttribute = 1u << 9,
	kWindowTexturedSquareCornersAttribute = 1u << 10,
	kWindowMetalNoContentSeparatorAttribute = 1u << 11,
	kWindowDoesNotCycleAttribute = 1u << 15,
	kWindowNoUpdatesAttribute = 1u << 16,
	kWindowNoActivatesAttribute = 1u << 17,
	kWindowOpaqueForEventsAttribute = 1u << 18,
	kWindowCompositingAttribute = 1u << 19,
	kWindowNoShadowAttribute = 1u << 21,
	kWindowHideOnSuspendAttribute = 1u << 24,
	kWindowStandardHandlerAttribute = 1u << 25,
	kWindowHideOnFullScreenAttribute = 1u << 26,
	kWindowInWindowMenuAttribute = 1u << 27,
	kWindowLiveResizeAttribute = 1u << 28,
	kWindowIgnoreClicksAttribute = 1u << 29,
	kWindowNoConstrainAttribute = 1u << 31,
	kWindowStandardDocumentAttributes = kWindowCloseBoxAttribute | kWindowFullZoomAttribute | kWindowCollapseBoxAttribute | kWindowResizableAttribute,
	kWindowStandardFloatingAttributes = kWindowCloseBoxAttribute | kWindowCollapseBoxAttribute
};

// Window regions (GetWindowBounds() and others)
enum {
	kWindowTitleBarRgn = 0,
	kWindowTitleTextRgn = 1,
	kWindowCloseBoxRgn = 2,
	kWindowZoomBoxRgn = 3,
	kWindowDragRgn = 5,
	kWindowGrowRgn = 6,
	kWindowCollapseBoxRgn = 7,
	kWindowTitleProxyIconRgn = 8,
	kWindowStructureRgn = 32,
	kWindowContentRgn = 33,
	kWindowUpdateRgn = 34,
	kWindowOpaqueRgn = 35,
	kWindowGlobalPortRgn = 40,
	kWindowToolbarButtonRgn = 41
};

// Window parts (FindWindow() and the click events)
enum {
	inDesk = 0,
	inNoWindow = 0,
	inMenuBar = 1,
	inSysWindow = 2,
	inContent = 3,
	inDrag = 4,
	inGrow = 5,
	inGoAway = 6,
	inZoomIn = 7,
	inZoomOut = 8,
	inCollapseBox = 11,
	inProxyIcon = 12,
	inToolbarButton = 13,
	inStructure = 15
};

// Pre-Appearance window definition IDs (NewWindow())
enum {
	documentProc = 0,
	dBoxProc = 1,
	plainDBox = 2,
	altDBoxProc = 3,
	noGrowDocProc = 4,
	movableDBoxProc = 5,
	zoomDocProc = 8,
	zoomNoGrow = 12,
	rDocProc = 16,
	floatProc = 1985,
	floatGrowProc = 1987,
	floatZoomProc = 1989,
	floatZoomGrowProc = 1991,
	floatSideProc = 1993,
	floatSideGrowProc = 1995,
	floatSideZoomProc = 1997,
	floatSideZoomGrowProc = 1999
};

// Window kinds (GetWindowKind())
enum {
	dialogKind = 2,
	userKind = 8,
	kDialogWindowKind = 2,
	kApplicationWindowKind = 8
};

enum {
	kWindowModalityNone = 0,
	kWindowModalitySystemModal = 1,
	kWindowModalityAppModal = 2,
	kWindowModalityWindowModal = 3
};

enum {
	kWindowCenterOnMainScreen = 1,
	kWindowCenterOnParentWindow = 2,
	kWindowCenterOnParentWindowScreen = 3,
	kWindowCascadeOnMainScreen = 4,
	kWindowCascadeOnParentWindow = 5,
	kWindowCascadeOnParentWindowScreen = 6,
	kWindowCascadeStartAtParentWindowScreen = 10,
	kWindowAlertPositionOnMainScreen = 7,
	kWindowAlertPositionOnParentWindow = 8,
	kWindowAlertPositionOnParentWindowScreen = 9
};

enum {
	kWindowActivationScopeNone = 0,
	kWindowActivationScopeIndependent = 1,
	kWindowActivationScopeAll = 2
};

enum {
	kFirstWindowOfClass = -1,
	kLastWindowOfClass = 0
};

enum {
	kWindowDefProcType = 'WDEF'
};

// CreateCustomWindow()
typedef long (*WindowDefProcPtr)(short varCode, WindowRef window, short message, long param);
typedef WindowDefProcPtr WindowDefUPP;
typedef UInt32 WindowDefType;
enum {
	kWindowDefProcPtr = 0,
	kWindowDefObjectClass = 1,
	kWindowDefProcID = 2,
	kWindowDefHIView = 3
};
typedef struct WindowDefSpec {
	WindowDefType defType;
	union {
		WindowDefUPP defProc;
		void* classRef;
		short procID;
		void* rootView;
	} u;
} WindowDefSpec;
typedef WindowDefSpec* WindowDefSpecPtr;

// ConstrainWindowToScreen()
typedef UInt32 WindowConstrainOptions;
enum {
	kWindowConstrainMayResize = 1 << 0,
	kWindowConstrainMoveRegardlessOfFit = 1 << 1,
	kWindowConstrainAllowPartial = 1 << 2,
	kWindowConstrainCalcOnly = 1 << 3,
	kWindowConstrainUseTransitionWindow = 1 << 4,
	kWindowConstrainStandardOptions = kWindowConstrainMoveRegardlessOfFit
};

// TransitionWindow()
enum {
	kWindowZoomTransitionEffect = 1,
	kWindowSheetTransitionEffect = 2,
	kWindowSlideTransitionEffect = 3,
	kWindowFadeTransitionEffect = 4,
	kWindowGenieTransitionEffect = 5
};
enum {
	kWindowShowTransitionAction = 1,
	kWindowHideTransitionAction = 2,
	kWindowMoveTransitionAction = 3,
	kWindowResizeTransitionAction = 4
};

// Drawers
enum {
	kWindowEdgeDefault = 0,
	kWindowEdgeTop = 1 << 0,
	kWindowEdgeLeft = 1 << 1,
	kWindowEdgeBottom = 1 << 2,
	kWindowEdgeRight = 1 << 3
};
// SetDrawerOffsets()
#define kWindowOffsetUnchanged ((CGFloat) -1)
typedef UInt32 WindowDrawerState;
enum {
	kWindowDrawerOpening = 1,
	kWindowDrawerOpen = 2,
	kWindowDrawerClosing = 3,
	kWindowDrawerClosed = 4
};

// Windows and their properties
OSStatus CreateNewWindow(WindowClass cls, WindowAttributes attr, const Rect* rect, WindowRef* newWindow);
void DisposeWindow(WindowRef wnd);
OSStatus ReleaseWindow(WindowRef a);
Boolean IsValidWindowPtr(WindowRef a);

void ShowWindow(WindowRef wnd);
void HideWindow(WindowRef wnd);
void ShowHide(WindowRef wnd, Boolean showFlag);
Boolean IsWindowVisible(WindowRef wnd);

void SelectWindow(WindowRef a);
OSStatus CollapseWindow(WindowRef window, Boolean collapse);
Boolean IsWindowCollapsed(WindowRef window);
OSStatus CollapseAllWindows(Boolean collapse);
void BringToFront(WindowRef window);
void SendBehind(WindowRef window, WindowRef behindWindow);
WindowRef FrontWindow(void);

// The window that gets the keyboard events: by default (kUserFocusAuto) the active window
#define kUserFocusAuto ((WindowRef) -1)
OSStatus SetUserFocusWindow(WindowRef inWindow);
WindowRef GetUserFocusWindow(void);
WindowRef FrontNonFloatingWindow(void);
WindowRef ActiveNonFloatingWindow(void);
WindowRef GetNextWindow(WindowRef window);
// The first window of the window list: the frontmost one of all the windows, hidden ones too
WindowRef GetWindowList(void);
// The next window behind inWindow of the class (any class for kAllWindowClasses), a visible one if mustBeVisible
WindowRef GetNextWindowOfClass(WindowRef inWindow, WindowClass inWindowClass, Boolean mustBeVisible);
// The title as a Pascal string in Mac Roman, empty for a window without a title
void GetWTitle(WindowRef window, Str255 title);
// Application modality: while a window is application modal, the other windows of the application take no mouse clicks.
// Begin needs a visible window; Run runs an event loop for the window until Quit is called for it.
OSStatus BeginAppModalStateForWindow(WindowRef inWindow);
OSStatus EndAppModalStateForWindow(WindowRef inWindow);
OSStatus RunAppModalLoopForWindow(WindowRef inWindow);
OSStatus QuitAppModalLoopForWindow(WindowRef inWindow);
Boolean IsWindowActive(WindowRef window);
OSStatus ActivateWindow(WindowRef window, Boolean inActivate);

OSStatus GetWindowClass(WindowRef window, WindowClass* outClass);
OSStatus SetWindowClass(WindowRef window, WindowClass inWindowClass);
OSStatus GetWindowAttributes(WindowRef window, WindowAttributes* outAttributes);
OSStatus ChangeWindowAttributes(WindowRef window, WindowAttributes setTheseAttributes, WindowAttributes clearTheseAttributes);

OSStatus SetWindowTitleWithCFString(WindowRef a, CFStringRef b);
OSStatus CopyWindowTitleAsCFString(WindowRef inWindow, CFStringRef* outString);

OSStatus SetWindowProperty(WindowRef window, OSType propertyCreator, OSType propertyTag, ByteCount propertySize, const void* propertyBuffer);
OSStatus GetWindowProperty(WindowRef window, OSType propertyCreator, OSType propertyTag, ByteCount bufferSize, ByteCount* actualSize, void* propertyBuffer);
OSStatus GetWindowPropertySize(WindowRef window, OSType propertyCreator, OSType propertyTag, ByteCount* size);
OSStatus RemoveWindowProperty(WindowRef window, OSType propertyCreator, OSType propertyTag);

long GetWRefCon(WindowRef window);

// Position and size, in global (screen) coordinates
OSStatus GetWindowBounds(WindowRef a, WindowRegionCode b, Rect * c);
OSStatus SetWindowBounds(WindowRef window, WindowRegionCode regionCode, const Rect* globalBounds);
OSStatus MoveWindowStructure(WindowRef window, SInt16 hGlobal, SInt16 vGlobal);
OSStatus RepositionWindow(WindowRef window, WindowRef parentWindow, WindowPositionMethod method);
void MoveWindow(WindowRef window, short hGlobal, short vGlobal, Boolean front);
void SizeWindow(WindowRef window, short w, short h, Boolean fUpdate);
OSStatus GetWindowGreatestAreaDevice(WindowRef inWindow, WindowRegionCode inRegion, void* outGreatestDevice, Rect* outGreatestDeviceRect);
#ifndef __LP64__
OSStatus GetAvailableWindowPositioningBounds(GDHandle device, Rect* availableRect);
#endif

Rect* GetWindowPortBounds(WindowRef window, Rect * bounds);

// Window groups
OSStatus SetWindowContentColor(WindowRef a, const RGBColor * b);
OSStatus GetWindowContentColor(WindowRef window, RGBColor* color);
OSStatus SetWindowGroup(WindowRef a, WindowGroupRef b);
OSStatus SetWindowGroupParent(WindowGroupRef inGroup, WindowGroupRef inNewGroup);
WindowGroupRef GetWindowGroupParent(WindowGroupRef inGroup);
OSStatus DisableScreenUpdates(void);
OSStatus EnableScreenUpdates(void);
WindowGroupRef GetWindowGroup(WindowRef window);
OSStatus SetWindowGroupLevel(WindowGroupRef a, SInt32 b);
OSStatus GetWindowGroupLevel(WindowGroupRef a, SInt32 * b);
OSStatus CreateWindowGroup(WindowGroupAttributes a, WindowGroupRef *b);
WindowGroupRef GetWindowGroupOfClass(WindowClass a);
OSStatus RetainWindowGroup(WindowGroupRef inGroup);
OSStatus ReleaseWindowGroup(WindowGroupRef inGroup);

#if !__LP64__
typedef OSStatus (*WindowPaintProcPtr)(GDHandle device, GrafPtr qdContext, WindowRef window,
	RgnHandle inClientPaintRgn, RgnHandle outSystemPaintRgn, void* refCon);
typedef WindowPaintProcPtr WindowPaintUPP;

typedef UInt32 WindowLatentVisibility;
enum {
	kWindowLatentVisibleFloater = 1 << 0,
	kWindowLatentVisibleSuspend = 1 << 1,
	kWindowLatentVisibleFullScreen = 1 << 2,
	kWindowLatentVisibleAppHidden = 1 << 3,
	kWindowLatentVisibleCollapsedOwner = 1 << 4,
	kWindowLatentVisibleCollapsedGroup = 1 << 5,
};

enum {
	kWindowPropertyPersistent = 0x00000001,
};

typedef SInt16 WindowDefPartCode;
typedef OptionBits WindowPaintProcOptions;
typedef OptionBits HIWindowAvailability;
typedef struct OpaqueDragRef* DragReference;

enum {
	wNoHit = 0,
	wInContent = 1,
	wInDrag = 2,
	wInGrow = 3,
	wInGoAway = 4,
	wInZoomIn = 5,
	wInZoomOut = 6,
	wInCollapseBox = 9,
	wInProxyIcon = 10,
	wInToolbarButton = 11,
	wInStructure = 13,
	kWindowPaintProcOptionsNone = 0,
	kHIWindowExposeHidden = 1,
	kWindowGroupLevelActive = 1,
	kWindowGroupLevelInactive = 2,
	kWindowGroupLevelPromoted = 3,
	kWindowGroupAttrSelectAsLayer = 1 << 0,
	kWindowGroupAttrMoveTogether = 1 << 1,
	kWindowGroupAttrLayerTogether = 1 << 2,
	kWindowGroupAttrSharedActivation = 1 << 3,
	kWindowGroupAttrHideOnCollapse = 1 << 4,
	kWindowGroupAttrFixedLevel = 1 << 5,
	kWindowCanGrow = 1 << 0,
	kWindowCanZoom = 1 << 1,
	kWindowCanCollapse = 1 << 2,
	kWindowIsModal = 1 << 3,
	kWindowCanGetWindowRegion = 1 << 4,
	kWindowIsAlert = 1 << 5,
	kWindowHasTitleBar = 1 << 6,
	kWindowSupportsDragHilite = 1 << 7,
	kWindowSupportsModifiedBit = 1 << 8,
	kWindowCanDrawInCurrentPort = 1 << 9,
	kWindowCanSetupProxyDragImage = 1 << 10,
	kWindowCanMeasureTitle = 1 << 11,
	kWindowWantsDisposeAtProcessDeath = 1 << 12,
	kWindowSupportsGetGrowImageRegion = 1 << 13,
	kWindowIsOpaque = 1 << 14,
};

OSStatus CreateWindowFromResource(SInt16 resID, WindowRef* outWindow);
OSStatus RegisterWindowDefinition(SInt16 inResID, const WindowDefSpec* inDefSpec);
OSStatus GetWindowWidgetHilite(WindowRef inWindow, WindowDefPartCode* outHilite);
OSStatus ChangeWindowGroupAttributes(WindowGroupRef inGroup, WindowGroupAttributes setTheseAttributes,
	WindowGroupAttributes clearTheseAttributes);
OSStatus SetWindowGroupLevelOfType(WindowGroupRef inGroup, UInt32 inLevelType, CGWindowLevel inLevel);
OSStatus GetWindowGroupLevelOfType(WindowGroupRef inGroup, UInt32 inLevelType, CGWindowLevel* outLevel);
OSStatus SendWindowGroupBehind(WindowGroupRef inGroup, WindowGroupRef behindGroup);
OSStatus GetWindowActivationScope(WindowRef inWindow, WindowActivationScope* outScope);
OSStatus SetWindowActivationScope(WindowRef inWindow, WindowActivationScope inScope);
void DebugPrintWindowGroup(WindowGroupRef inGroup);
void DebugPrintAllWindowGroups(void);
OSStatus SetThemeTextColorForWindow(WindowRef inWindow, Boolean inActive, SInt16 inDepth, Boolean inColorDev);
OSStatus GetWindowContentPattern(WindowRef window, PixPatHandle outPixPat);
OSStatus SetWindowContentPattern(WindowRef window, PixPatHandle pixPat);
OSStatus InstallWindowContentPaintProc(WindowRef window, WindowPaintUPP paintProc, WindowPaintProcOptions options,
	void* refCon);
OSStatus GetWindowFeatures(WindowRef window, UInt32* outFeatures);
OSStatus HIWindowChangeFeatures(WindowRef inWindow, UInt64 inSetThese, UInt64 inClearThese);
OSStatus BeginWindowProxyDrag(WindowRef window, DragReference* outNewDrag, RgnHandle outDragOutlineRgn);
OSStatus EndWindowProxyDrag(WindowRef window, DragReference theDrag);
OSStatus TrackWindowProxyFromExistingDrag(WindowRef window, Point startPt, DragReference drag, RgnHandle
	inDragOutlineRgn);
Boolean IsWindowPathSelectEvent(WindowRef window, EventRef inEvent);
OSStatus HiliteWindowFrameForDrag(WindowRef window, Boolean hilited);
OSStatus TransitionWindowAndParent(WindowRef inWindow, WindowRef inParentWindow, WindowTransitionEffect inEffect,
	WindowTransitionAction inAction, const Rect* inRect);
OSStatus CreateQDContextForCollapsedWindowDockTile(WindowRef inWindow, CGrafPtr* outContext);
OSStatus ReleaseQDContextForCollapsedWindowDockTile(WindowRef inWindow, CGrafPtr inContext);
OSStatus UpdateCollapsedWindowDockTile(WindowRef inWindow);
OSStatus SetWindowDockTileMenu(WindowRef inWindow, MenuRef inMenu);
MenuRef GetWindowDockTileMenu(WindowRef inWindow);
OSStatus SetWindowResizeLimits(WindowRef inWindow, const HISize* inMinLimits, const HISize* inMaxLimits);
OSStatus GetWindowResizeLimits(WindowRef inWindow, HISize* outMinLimits, HISize* outMaxLimits);
Boolean ResizeWindow(WindowRef inWindow, Point inStartPoint, const Rect* inSizeConstraints, Rect*
	outNewContentRect);
OSStatus HIWindowGetAvailability(HIWindowRef inWindow, HIWindowAvailability* outAvailability);
OSStatus HIWindowChangeAvailability(HIWindowRef inWindow, HIWindowAvailability inSetAvailability,
	HIWindowAvailability inClearAvailability);
OSStatus SetWindowToolbar(WindowRef inWindow, HIToolbarRef inToolbar);
OSStatus GetWindowToolbar(WindowRef inWindow, HIToolbarRef* outToolbar);
OSStatus ShowHideWindowToolbar(WindowRef inWindow, Boolean inShow, Boolean inAnimate);
Boolean IsWindowToolbarVisible(WindowRef inWindow);
OSStatus HIWindowSetToolbarView(WindowRef inWindow, void* inView);
OSStatus HIWindowInvalidateShadow(HIWindowRef inWindow);
CGrafPtr GetWindowStructurePort(WindowRef inWindow);

WindowDefUPP NewWindowDefUPP(WindowDefProcPtr userRoutine);
WindowPaintUPP NewWindowPaintUPP(WindowPaintProcPtr userRoutine);
void DisposeWindowDefUPP(WindowDefUPP userUPP);
void DisposeWindowPaintUPP(WindowPaintUPP userUPP);
long InvokeWindowDefUPP(short varCode, WindowRef window, short message, long param, WindowDefUPP userUPP);
OSStatus InvokeWindowPaintUPP(GDHandle device, GrafPtr qdContext, WindowRef window, RgnHandle inClientPaintRgn,
	RgnHandle outSystemPaintRgn, void* refCon, WindowPaintUPP userUPP);

OSStatus GetWindowOwnerCount(WindowRef window, UInt32* outCount);
OSStatus CloneWindow(WindowRef window);
ItemCount GetWindowRetainCount(WindowRef inWindow);
OSStatus RetainWindow(WindowRef inWindow);
ItemCount GetWindowGroupRetainCount(WindowGroupRef inGroup);
OSStatus SetWindowGroupName(WindowGroupRef inGroup, CFStringRef inName);
OSStatus CopyWindowGroupName(WindowGroupRef inGroup, CFStringRef* outName);
typedef UInt32 WindowGroupContentOptions;
enum {
	kWindowGroupContentsReturnWindows = 1 << 0,
	kWindowGroupContentsRecurse = 1 << 1,
	kWindowGroupContentsVisible = 1 << 2,
	kNextWindowGroup = true,
	kPreviousWindowGroup = false,
};
WindowRef GetWindowGroupOwner(WindowGroupRef inGroup);
OSStatus SetWindowGroupOwner(WindowGroupRef inGroup, WindowRef inWindow);
WindowGroupRef GetWindowGroupSibling(WindowGroupRef inGroup, Boolean inNextGroup);
ItemCount CountWindowGroupContents(WindowGroupRef inGroup, WindowGroupContentOptions inOptions);
OSStatus GetWindowGroupContents(WindowGroupRef inGroup, WindowGroupContentOptions inOptions, ItemCount inAllowedItems,
	ItemCount* outNumItems, void** outItems);
OSStatus GetIndexedWindow(WindowGroupRef inGroup, UInt32 inIndex, WindowGroupContentOptions inOptions, WindowRef* outWindow);
OSStatus GetWindowIndex(WindowRef inWindow, WindowGroupRef inStartGroup, WindowGroupContentOptions inOptions, UInt32* outIndex);
OSStatus GetWindowGroupAttributes(WindowGroupRef inGroup, WindowGroupAttributes* outAttributes);
Boolean IsWindowContainedInGroup(WindowRef inWindow, WindowGroupRef inGroup);
WindowPartCode MacFindWindow(Point thePoint, WindowRef* window);
OSStatus SetWindowAlternateTitle(WindowRef inWindow, CFStringRef inTitle);
OSStatus CopyWindowAlternateTitle(WindowRef inWindow, CFStringRef* outTitle);
typedef UInt32 ScrollWindowOptions;
enum {
	kScrollWindowNoOptions = 0,
	kScrollWindowInvalidate = 1 << 0,
	kScrollWindowEraseToPortBackground = 1 << 1,
};
OSStatus ScrollWindowRect(WindowRef inWindow, const Rect* inScrollRect, SInt16 inHPixels, SInt16 inVPixels,
	ScrollWindowOptions inOptions, RgnHandle outExposedRgn);
OSStatus ScrollWindowRegion(WindowRef inWindow, RgnHandle inScrollRgn, SInt16 inHPixels, SInt16 inVPixels,
	ScrollWindowOptions inOptions, RgnHandle outExposedRgn);
enum {
	kWindowDefinitionVersionOne = 1,
	kWindowDefinitionVersionTwo = 2,
	kWindowIsCollapsedState = 1,
	kStoredWindowSystemTag = 'appl',
	kStoredBasicWindowDescriptionID = 'sbas',
	kStoredWindowPascalTitleID = 's255',
	kStoredWindowTitleCFStringID = 'cfst',
};
typedef struct BasicWindowDescription {
	UInt32 descriptionSize;
	Rect windowContentRect;
	Rect windowZoomRect;
	UInt32 windowRefCon;
	UInt32 windowStateFlags;
	WindowPositionMethod windowPositionMethod;
	UInt32 windowDefinitionVersion;
	union {
		struct {
			SInt16 windowDefProc;
			Boolean windowHasCloseBox;
		} versionOne;
		struct {
			WindowClass windowClass;
			WindowAttributes windowAttributes;
		} versionTwo;
	} windowDefinition;
} BasicWindowDescription;

OSStatus StoreWindowIntoCollection(WindowRef window, Collection collection);
OSStatus CreateWindowFromCollection(Collection collection, WindowRef* outWindow);
OSStatus ReshapeCustomWindow(WindowRef window);
OSStatus HIWindowChangeClass(HIWindowRef inWindow, WindowClass inWindowClass);
OSStatus SetWindowModality(WindowRef inWindow, WindowModality inModalKind, WindowRef inUnavailableWindow);
OSStatus GetWindowModality(WindowRef inWindow, WindowModality* outModalKind, WindowRef* outUnavailableWindow);
Boolean HIWindowIsDocumentModalTarget(HIWindowRef inWindow, HIWindowRef* outOwner);
OSStatus FindWindowOfClass(const Point* where, WindowClass inWindowClass, WindowRef* outWindow, WindowPartCode* outWindowPart);
Boolean IsValidWindowClass(WindowClass inClass);
WindowAttributes GetAvailableWindowAttributes(WindowClass inClass);
OSStatus GetDrawerOffsets(WindowRef inDrawerWindow, float* outLeadingOffset, float* outTrailingOffset);
typedef UInt32 HIWindowScaleMode;
enum {
	kHIWindowScaleModeUnscaled = 0,
	kHIWindowScaleModeMagnified = 1,
	kHIWindowScaleModeFrameworkScaled = 2,
	kHIWindowScaleModeApplicationScaled = 3,
};
OSStatus HIWindowGetScaleMode(HIWindowRef inWindow, HIWindowScaleMode* outMode, float* outScaleFactor);
OSStatus GetWindowStructureWidths(WindowRef inWindow, Rect* outRect);
void MacMoveWindow(WindowRef window, short hGlobal, short vGlobal, Boolean front);
Boolean IsWindowCollapsable(WindowRef window);
OSStatus GetWindowIdealUserState(WindowRef inWindow, Rect* outUserState);
OSStatus SetWindowIdealUserState(WindowRef inWindow, const Rect* inUserState);
OSStatus GetAvailableWindowPositioningRegion(GDHandle inDevice, RgnHandle ioRgn);
void MacShowWindow(WindowRef window);
Boolean MacIsWindowVisible(WindowRef window);
Boolean IsWindowLatentVisible(WindowRef inWindow, WindowLatentVisibility* outLatentVisible);
OSStatus GetWindowPropertyAttributes(WindowRef window, OSType propertyCreator, OSType propertyTag, UInt32* attributes);
OSStatus ChangeWindowPropertyAttributes(WindowRef window, OSType propertyCreator, OSType propertyTag,
	UInt32 attributesToSet, UInt32 attributesToClear);
WindowRef MacGetNextWindow(WindowRef window);
WindowRef GetPreviousWindow(WindowRef inWindow);
#endif

// Where the structure of a window and the program are 32-bit only: the classic Window Manager
#ifndef __LP64__
OSStatus GetWindowRegion(WindowRef window, WindowRegionCode inRegionCode, RgnHandle ioWinRgn);
SInt16 GetWindowKind(WindowRef window);
void SetWindowKind(WindowRef window, SInt16 wKind);
WindowRef NewWindow(void* wStorage, const Rect* boundsRect, ConstStr255Param title, Boolean visible, short theProc, WindowRef behind, Boolean goAwayFlag, SRefCon refCon);
WindowRef NewCWindow(void* wStorage, const Rect* boundsRect, ConstStr255Param title, Boolean visible, short procID, WindowRef behind, Boolean goAwayFlag, SRefCon refCon);
WindowRef GetNewWindow(short windowID, void* wStorage, WindowRef behind);
WindowRef GetNewCWindow(short windowID, void* wStorage, WindowRef behind);
void SetWTitle(WindowRef window, ConstStr255Param title);
void ZoomWindow(WindowRef window, WindowPartCode partCode, Boolean front);
Rect* GetWindowStandardState(WindowRef window, Rect* rect);
void SetWindowStandardState(WindowRef window, const Rect* rect);
Rect* GetWindowUserState(WindowRef window, Rect* rect);
void SetWindowUserState(WindowRef window, const Rect* rect);
OSStatus HideFloatingWindows(void);
OSStatus ShowFloatingWindows(void);
Boolean AreFloatingWindowsVisible(void);
void HiliteWindow(WindowRef window, Boolean fHilite);
long GrowWindow(WindowRef window, Point startPt, const Rect* bBox);
void DrawGrowIcon(WindowRef window);
WindowPartCode FindWindow(Point thePoint, WindowRef* window);
#ifndef __LP64__
Boolean IsWindowPathSelectClick(WindowRef window, const struct EventRecord* event);
OSStatus WindowPathSelect(WindowRef window, MenuRef menu, SInt32* outMenuResult);
#endif
void DragWindow(WindowRef window, Point startPt, const Rect* boundsRect);
void CloseWindow(WindowRef window);
enum { noConstraint = 0, hAxisOnly = 1, vAxisOnly = 2 };
typedef UInt16 DragConstraint;
typedef void (*DragGrayRgnProcPtr)(void);
typedef DragGrayRgnProcPtr DragGrayRgnUPP;
long DragTheRgn(RgnHandle theRgn, Point startPt, const Rect* limitRect, const Rect* slopRect, short axis,
	DragGrayRgnUPP actionProc);
DragGrayRgnUPP NewDragGrayRgnUPP(DragGrayRgnProcPtr userRoutine);
void DisposeDragGrayRgnUPP(DragGrayRgnUPP userUPP);
void InvokeDragGrayRgnUPP(DragGrayRgnUPP userUPP);
long DragGrayRgn(RgnHandle theRgn, Point startPt, const Rect* limitRect, const Rect* slopRect, DragConstraint axis, DragGrayRgnUPP actionProc);
Boolean TrackGoAway(WindowRef window, Point thePt);
Boolean TrackBox(WindowRef window, Point thePt, WindowPartCode partCode);
WindowRef GetFrontWindowOfClass(WindowClass inWindowClass, Boolean mustBeVisible);
Boolean IsWindowUpdatePending(WindowRef window);
Boolean IsWindowHilited(WindowRef window);
RgnHandle GetGrayRgn(void);
RgnHandle LMGetGrayRgn(void);
void LMSetGrayRgn(RgnHandle value);
WindowRef LMGetGhostWindow(void);
void LMSetGhostWindow(WindowRef value);
long PinRect(const Rect* theRect, Point thePt);
#endif
OSStatus HIWindowFlush(WindowRef inWindow);
OSStatus TransitionWindow(WindowRef inWindow, WindowTransitionEffect inEffect, WindowTransitionAction inAction, const Rect* inRect);

// Zoom and geometry
OSStatus ZoomWindowIdeal(WindowRef inWindow, WindowPartCode inPartCode, Point* ioIdealSize);
Boolean IsWindowInStandardState(WindowRef inWindow, const Point* inIdealSize, Rect* outIdealStandardState);
OSStatus ConstrainWindowToScreen(WindowRef inWindowRef, WindowRegionCode inRegionCode, WindowConstrainOptions inOptions,
	const Rect* inScreenRect, Rect* outStructure);

// State
OSStatus SetWindowAlpha(WindowRef inWindow, CGFloat inAlpha);
OSStatus GetWindowAlpha(WindowRef inWindow, CGFloat* outAlpha);
OSStatus SetWindowModified(WindowRef window, Boolean modified);
Boolean IsWindowModified(WindowRef window);

// Proxy icons
OSStatus SetWindowProxyCreatorAndType(WindowRef window, OSType fileCreator, OSType fileType, SInt16 vRefNum);
#ifndef __LP64__
OSStatus SetWindowProxyFSSpec(WindowRef window, const FSSpec* inFile);
OSStatus GetWindowProxyFSSpec(WindowRef window, FSSpec* outFile);
OSStatus TrackWindowProxyDrag(WindowRef window, Point startPt);
#endif
OSStatus HIWindowSetProxyFSRef(WindowRef window, const FSRef* inRef);
OSStatus HIWindowGetProxyFSRef(WindowRef window, FSRef* outRef);
OSStatus SetWindowProxyAlias(WindowRef inWindow, AliasHandle inAlias);
OSStatus GetWindowProxyAlias(WindowRef window, AliasHandle* alias);
OSStatus SetWindowProxyIcon(WindowRef window, IconRef icon);
OSStatus GetWindowProxyIcon(WindowRef window, IconRef* outIcon);
OSStatus RemoveWindowProxy(WindowRef window);

// Sheets
OSStatus ShowSheetWindow(WindowRef inSheet, WindowRef inParentWindow);
OSStatus HideSheetWindow(WindowRef inSheet);
OSStatus DetachSheetWindow(WindowRef inSheet);
OSStatus GetSheetWindowParent(WindowRef inSheet, WindowRef* outParentWindow);

// Drawers
OSStatus SetDrawerParent(WindowRef inDrawerWindow, WindowRef inParent);
WindowRef GetDrawerParent(WindowRef inDrawerWindow);
OSStatus SetDrawerPreferredEdge(WindowRef inDrawerWindow, OptionBits inEdge);
OptionBits GetDrawerPreferredEdge(WindowRef inDrawerWindow);
OptionBits GetDrawerCurrentEdge(WindowRef inDrawerWindow);
WindowDrawerState GetDrawerState(WindowRef inDrawerWindow);
OSStatus SetDrawerOffsets(WindowRef inDrawerWindow, CGFloat inLeadingOffset, CGFloat inTrailingOffset);
OSStatus OpenDrawer(WindowRef inDrawerWindow, OptionBits inEdge, Boolean inAsync);
OSStatus CloseDrawer(WindowRef inDrawerWindow, Boolean inAsync);
OSStatus ToggleDrawer(WindowRef inDrawerWindow);

OSStatus CreateCustomWindow(const WindowDefSpec* def, WindowClass windowClass, WindowAttributes attributes,
	const Rect* contentBounds, WindowRef* outWindow);
OSStatus TransitionWindowWithOptions(WindowRef a, WindowTransitionEffect b, WindowTransitionAction c, const HIRect * d, Boolean e, TransitionWindowOptions * f);

// Invalidation. The window's update region collects what must be redrawn; the redraw is requested
// of the window's event handlers (kEventWindowDrawContent, kEventWindowUpdate).
#ifndef __LP64__
OSStatus InvalWindowRect(WindowRef window, const Rect* bounds);
OSStatus InvalWindowRgn(WindowRef window, RgnHandle region);
OSStatus ValidWindowRect(WindowRef window, const Rect* bounds);
OSStatus ValidWindowRgn(WindowRef window, RgnHandle region);
// The same on the window of the current port
void InvalRect(const Rect* badRect);
void InvalRgn(RgnHandle badRgn);
void ValidRect(const Rect* goodRect);
void ValidRgn(RgnHandle goodRgn);
Boolean CheckUpdate(struct EventRecord* event);

// A window's port (32-bit only)
CGrafPtr GetWindowPort(WindowRef a);
WindowRef GetWindowFromPort(CGrafPtr port);
void SetPortWindowPort(WindowRef window);
void SetWRefCon(WindowRef window, long data);
// The picture the Window Manager draws in the content region instead of generating an update event (32-bit only, deprecated)
void SetWindowPic(WindowRef window, PicHandle pic);
PicHandle GetWindowPic(WindowRef window);
SInt16 GetWVariant(WindowRef window);
OSStatus SetThemeWindowBackground(WindowRef window, SInt16 brush, Boolean update);
void BeginUpdate(WindowRef window);
void EndUpdate(WindowRef window);

// The low-level routines of the Window Manager (32-bit only): visible regions, the Window Manager port's clip, and redrawing
void CalcVis(WindowRef window);
void CalcVisBehind(WindowRef startWindow, RgnHandle clobberedRgn);
void PaintOne(WindowRef window, RgnHandle clobberedRgn);
void PaintBehind(WindowRef startWindow, RgnHandle clobberedRgn);
void ClipAbove(WindowRef window);
void SaveOld(WindowRef window);
void DrawNew(WindowRef window, Boolean update);
#endif

#ifdef __cplusplus
}
#endif

#pragma pack(pop)

#endif
