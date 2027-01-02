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

// The Window Manager. A Carbon window is a CoreGraphics (CGS) window: CoreGraphics creates, shows, orders,
// titles and moves it, whichever window system is behind it (X11 or Wayland), and keeps the
// pixels that are drawn into it. HIToolbox keeps what the Window Manager has on top of that: the class and
// attributes, the stacking of the layers, the active window, the refcon and properties, the update region
// and the event target of each window.
//
// What the window system tells (a close request, the focus, a new size) arrives as a CoreGraphics window
// event (_CGSSetWindowEventProc), the mouse as the CGEvents of the event stream (see CarbonEventStream.c).
// Both end up as Carbon events for the window's event target.
//
// On 32-bit a window has a QuickDraw port, an ordinary offscreen port that the window's pixels live in. What a
// program draws into it (QDBeginCGContext() or QuickDraw) is put on the window when the port is flushed
// (QDFlushPortBuffer(), which QDEndCGContext() calls, and each time through the event loop).
//
// On 32-bit the window and its port are one record, as they are in Inside Macintosh (Macintosh Toolbox Essentials, "Window
// Manager": a WindowRecord starts with the window's CGrafPort, and a WindowPtr is a GrafPtr). A WindowRef is the address of
// the window's port, which starts with the CGrafPort fields (QDPortPrivate.h) and goes on with the WindowRecord fields that
// follow the port in a CWindowRecord (struct ClassicWindowFields), which this file keeps in step with the window; a program
// that reads them as the record sees what the Window Manager says. Programs that treat a WindowRef as opaque do not see any
// of this.

#include <HIToolbox/MacWindows.h>
#include <CarbonCore/MacRecordHeap.h>
#include <CarbonCore/MixedModeCallable.h>
#include <HIToolbox/CarbonEvents.h>
#include <HIToolbox/Drag.h>
#include <HIToolbox/Events.h>
#include "HIToolboxInternal.h"
#include "HIToolboxPrivate.h"
#include "ControlsInternal.h"
#include "MenusInternal.h"
#include "HIToolbarInternal.h"
#include "HIObjectInternal.h"
#include <HIToolbox/HITheme.h>
#include <CoreGraphics/CoreGraphicsPrivate.h>
#include <CoreGraphics/CGSServerSPI.h>
#include <AE/AEDataModel.h>
#include <CarbonCore/Aliases.h>
#include <CarbonCore/Files.h>
#include <CarbonCore/MacMemory.h>
#include <LaunchServices/IconsCore.h>
#include <LaunchServices/LaunchServices.h>
#include <mach/mach.h>
#include <notify.h>
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/param.h>

#ifndef __LP64__
// The QuickDraw SPI for the ports of the windows (QDPorts.c)
extern void QDPortSetGlobalOrigin(CGrafPtr port, short h, short v);
extern OSStatus _QDResizePort(CGrafPtr port, short width, short height);
extern void _QDPortClearRectToWhite(CGrafPtr port, const Rect* part);
extern OSStatus _QDPortInitInStorage(void* storage, size_t size, const Rect* bounds, CGrafPtr* port);
extern void _QDPortFinishInStorage(CGrafPtr port);
extern size_t _QDPortStorageSize(void);
extern PixMapHandle _QDPortPixMap(CGrafPtr port);
extern QDErr _QDNewSystemGWorld(GWorldPtr* offscreenGWorld, short PixelDepth, const Rect* boundsRect);
extern Ptr _QDPortOriginPixels(CGrafPtr port);
extern void _QDPortUsePixels(CGrafPtr port, PixMapHandle pixels);
extern Boolean _QDFlushDirtyPorts(void);
// What the windows show changed: QuickDraw composes the screen's memory of a classic program again from them (QDDrawing.c)
extern void _QDWindowPortsShownChanged(void);
// ... and before that change, what the program wrote into the screen goes into the windows that show it now
extern void _QDWindowPortsTakeScreenWrites(void);

// The room that the window's record has for its port (the port record is what QuickDraw says it needs, which
// _QDPortInitInStorage checks), and where the WindowRecord fields are in it
enum { kWindowPortStorage = 720, kClassicWindowFieldsAt = 108, kClassicDialogFieldsAt = 156 };

// The fields of a WindowRecord that follow its GrafPort (Inside Macintosh: Macintosh Toolbox Essentials, "Window Manager",
// "Window Records"), 2-byte aligned as the record is
#pragma pack(push, 2)
struct ClassicWindowFields
{
	SInt16 windowKind;
	Boolean visible;
	Boolean hilited;
	Boolean goAwayFlag;
	Boolean spareFlag;
	RgnHandle strucRgn;
	RgnHandle contRgn;
	RgnHandle updateRgn;
	Handle windowDefProc;
	Handle dataHandle;
	Handle titleHandle;
	SInt16 titleWidth;
	Handle controlList;
	void* nextWindow;
	Handle windowPic;
	SInt32 refCon;
};
#pragma pack(pop)
_Static_assert(sizeof(struct ClassicWindowFields) == 48, "a CWindowRecord has 48 bytes after its CGrafPort");
#define windowsShownChanged() _QDWindowPortsShownChanged()
// Before what the windows show changes: what the program has written into the screen's memory belongs to the windows that are
// there now, never to one that comes in front of them, on the classic screen as with windows of the window system.
static void takeScreenWrites(void)
{
	if (_HIClassicScreenOn())
		_HIClassicScreenCheck();
	_QDWindowPortsTakeScreenWrites();
}
#else
#define windowsShownChanged() ((void) 0)
#define takeScreenWrites() ((void) 0)
#endif

#define kWindowMagic 0x57494e44 // 'WIND'

struct WindowProperty
{
	struct WindowProperty* next;
	OSType creator;
	OSType tag;
	ByteCount size;
	UInt32 attributes;
	char data[];
};

// The proxy icon of a window: the file the window stands for, in the form the program gave it in, and the icon
struct WindowProxy
{
	enum { kProxyCreatorAndType, kProxyFSSpec, kProxyFSRef, kProxyAlias } kind;
	OSType creator, type;
	SInt16 volume;
	FSSpec spec;
	FSRef ref;
	AliasHandle alias;   // owned
	IconRef icon;        // retained, or NULL
};

struct OpaqueWindowPtr
{
#ifndef __LP64__
	// The window's port record, the start of the window's record (see the top of this file)
	uint8_t portStorage[kWindowPortStorage] __attribute__((aligned(8)));
#endif
#if !__LP64__
	WindowDefPartCode widgetHilite;
	WindowActivationScope activationScope;
	HIWindowAvailability availability;
	UInt64 featuresSet, featuresCleared;
	HISize minResize, maxResize;
	HIObjectRef definitionObject;
	WindowPaintUPP contentPaint;
	void* contentPaintData;
	bool hasResizeLimits, dragHilite, toolbarVisible, groupHidden, hasContentPattern;
	HIToolbarRef toolbar;
	HIViewRef toolbarView;
	DragRef proxyDrag;
	bool ownsToolbarView;
	GrafPtr structurePort;
#endif
	UInt32 magic;
	atomic_int retainCount;
	CGSWindowID cgsWindow;
	WindowClass windowClass;
	WindowAttributes attributes;
	Rect content;            // the content area in global coordinates, the origin at the top left
	CFStringRef title;
	CFStringRef alternateTitle;
	long refCon;
	struct WindowProperty* properties;
	EventTargetRef target;
	bool visible;
	bool active;
	bool collapsed;          // minimized: not on screen, still a window of the application
	bool hilited;            // IsWindowHilited(): follows the activation, HiliteWindow() sets it on its own
	bool appHidden;          // taken off the screen by Hide of the application
	Rect userContent;        // the content area of the user state, which ZoomWindow() goes back to
	bool zoomedOut;          // ZoomWindow() put the window in its standard state, and it was not resized since
	bool hasStandardState;   // SetWindowStandardState() gave the standard state of the window
	Rect standardState;      // the content area of that standard state, in global coordinates
	bool covered;            // under the window that covers the displays (g_displayCover): shown, but not on the host's screen
	bool floatingHidden;     // HideFloatingWindows() took this floating window off the screen (appHidden is set with it)
	Rect appContent;         // the content area that the program (or this framework) put the window in last; what the
	                         // content area differs from it by, the window system changed: the user moved the window
	bool updatePending;      // a kEventWindowUpdate is queued
	bool updateHeld;         // _HIWindowHoldUpdate()
	bool inUpdate;
	RgnHandle updateRegion;
	RgnHandle updateSavedVisible; // the port's visible region while BeginUpdate clips it to the update region
	CGrafPtr port;           // 32-bit
	ControlRef rootControl;  // the Control Manager's root view
	bool compositing;
	bool hasBrush;           // the background is a theme brush
	SInt16 brush;
	enum { kMaxControlsDirty = 32 };
	CGRect controlsDirty[kMaxControlsDirty];   // classic windows: the areas the controls changed in (window coordinates)
	int controlsDirtyCount;
	int stripHeight;         // the menu strip above the content (part of the window system's window), 0 for none
	bool stripResizePending; // the window system's window was resized for the strip, and has not been seen with its new size
	CGSize stripStaleSize;   // its size before that
	int stripResizeRetries;  // how often the new size is asked for again when the window system answers with the old one
	bool stripMoving;        // applyBounds() is moving the window system's window because the strip came or went
	CGContextRef backing;    // 64-bit: the window's pixels
	int backingWidth, backingHeight;
	bool appModal;           // BeginAppModalStateForWindow() is in effect
	bool appModalRunning;    // RunAppModalLoopForWindow() is running its loop
	bool appModalQuit;       // QuitAppModalLoopForWindow() was called while RunAppModalLoopForWindow() runs
	bool classic;            // made by NewWindow(): the program takes its events from the classic Event Manager
	bool goAwayClicked;      // the window system's close box was clicked and TrackGoAway() has not told of it yet
	bool programDefinition;  // the program of the classic environment stored a window definition function of its own in windowDefProc
	bool foreign;            // the window of another framework (a Cocoa window, -windowRef): in g_foreignWindows, not in the
	                         // window list; this framework does not create, stack or release its window of the window system
	bool screen;             // a window of the classic screen (ClassicScreen.c): it has no window of the window system,
	                         // the Window Manager paints it into the screen
	bool clamped;            // the window system's window is smaller than the window's frame: only the part of the frame that the
	                         // screens can show is there (hostFrame), the window keeps the size it was given
	CGRect hostFrame;        // the frame of the window system's window, in the window system's space, while clamped
	CGPoint hostShift;       // where hostFrame starts in the window's frame (the strip, if any, at its top), while clamped
	CGRect staleHostFrame;   // the frame the window system's window had before the program changed it, on a window system that does
	bool staleHostPending;   // not let the program place windows: its last report of that frame, if it comes, is no change
	short roundDiameter;     // a window of the classic screen made with rDocProc: the diameter of its corners (else 0)
	HIClassicWindowDefProc defProc;   // the window definition function of the classic environment, NULL for none
	SInt16 defVariation;     // the variation code it is called with (the low 4 bits of the window definition ID)
	// while defStored: defProc is the one the program stored in windowDefProc, and these are what the window was made with
	bool defStored;
	bool madeDefReady;
	HIClassicWindowDefProc madeDefProc;
	SInt16 madeDefVariation;
	bool defReady;           // the definition got its wNew message (a window of the classic screen asks it for its regions)
	bool defCalculating;     // the definition is running its wCalcRgns message
	Rect defInsets;          // a window of the classic screen with a definition: how far the structure it calculated reaches past
	                         // the content (top, left, bottom, right)
	SInt16 kind;             // GetWindowKind()
	CGFloat alpha;           // SetWindowAlpha()
	bool modified;           // SetWindowModified()
	struct WindowProxy* proxy;   // NULL: the window has no proxy icon
	struct OpaqueWindowPtr* sheetParent;    // the window this sheet is shown on, NULL for none
	struct OpaqueWindowPtr* drawerParent;   // the window of this drawer, NULL for none
	WindowDrawerState drawerState;          // 0 reads as closed
	OptionBits drawerPreferredEdge;         // kWindowEdgeDefault for none chosen
	OptionBits drawerEdge;                  // the edge the drawer is open on
	CGFloat drawerLeading, drawerTrailing;  // SetDrawerOffsets()
	EventLoopTimerRef drawerTimer;          // an asynchronous OpenDrawer() or CloseDrawer() that is waiting
	RGBColor contentColor;
	bool hasContentColor;
	WindowGroupRef group;    // NULL: the default group of the window's class
	struct OpaqueWindowPtr* next;   // behind this one
	struct OpaqueWindowPtr* ownerWindow;   // the window the window system was told owns this one, NULL for none
	UInt32 shownSeq;                       // the order the windows were first shown in, 0 before that
	UInt32 stripMainSeq;                   // the order the windows that can carry the menu strip were last the main window in,
	                                       // 0 for never (see stripMainWindow)
};

struct OpaqueWindowGroupRef
{
	atomic_int retainCount;
	SInt32 level;
	CGWindowLevel inactiveLevel, promotedLevel;
	bool hasInactiveLevel, hasPromotedLevel;
	WindowGroupAttributes attributes;
	CFStringRef name;
	struct OpaqueWindowGroupRef* nextGroup;
	WindowRef owner;
	struct OpaqueWindowGroupRef* parent;   // retained; NULL: the group is in the root group
};

static pthread_mutex_t g_groupLock = PTHREAD_MUTEX_INITIALIZER;
static WindowGroupRef g_groups;

static struct OpaqueWindowGroupRef g_rootGroup;

static void clearGroupOwners(WindowRef window)
{
	pthread_mutex_lock(&g_groupLock);
	for (WindowGroupRef group = g_groups; group; group = group->nextGroup)
	{
		if (group->owner == window)
			group->owner = NULL;
	}
	pthread_mutex_unlock(&g_groupLock);
}

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static struct OpaqueWindowPtr* g_windows;     // front to back
static struct OpaqueWindowPtr* g_activeWindow;
static struct OpaqueWindowPtr* g_mouseGrab;   // the window that got the mouse down, until the button is up
static bool g_eventProcRegistered;
// Whether the mouse event that is being dispatched is one that WaitNextEvent() is about to hand out
static __thread bool g_eventManagerMouse;
static struct OpaqueWindowPtr* g_appModalWindow; // the window that is application modal, NULL for none
static WindowRef g_userFocusWindow; // set by SetUserFocusWindow, NULL for kUserFocusAuto
static CGSWindowID g_keyWindow;     // the window of the process that has the keyboard focus, 0 for none
static bool g_focusCheckQueued;
// With the strip in the main window only (see stripMainWindow): the last number given to a window that was made the main window
// and could carry the strip, and the window made the main one since the strips were checked
static UInt32 g_stripMainSeq;
static WindowRef g_stripMainChosen;
static void windowLeftScreen(WindowRef gone);
static WindowRef sheetOf(WindowRef window);
static void layoutAttached(WindowRef window);
static void detachAttached(WindowRef window);
static void freeProxy(WindowRef window);
#ifndef __LP64__
static bool classicWindowOfProc(short procID, WindowClass* cls, WindowAttributes* attributes);
#endif
static WindowRef g_displayCover;    // see _HIWindowSetCoversDisplays, NULL for none
static UInt32 g_coverSetAt;         // g_shownCounter when the cover was set: windows numbered up to it were shown before
static WindowRef g_classicAnchor;   // the window of a classic program that the program's other windows belong to
static UInt32 g_shownCounter;

// The default handler of every window: what a window does when its handlers did not handle an event
static OSStatus windowDefaultHandler(EventHandlerCallRef call, EventRef event, void* userData);
static OSStatus applyBounds(WindowRef window, const Rect* content, UInt32 flags);
struct ScreenVisibility;
static struct ScreenVisibility* screenVisibility(void);
static void screenUncovered(struct ScreenVisibility* before);
static bool sharesScreen(WindowRef window);


static CGSConnectionID connection(void)
{
	return CGSMainConnectionID();
}

#pragma mark The window system's window

// The part of the window system's space that the screens of the program show: its active displays, in the space of the window
// system (the program's own screen may be a part of the host display, see _HIClassicHostOffset).
static CGRect screensBounds(void)
{
	CGDirectDisplayID displays[16];
	uint32_t count = 0;
	CGRect all = CGRectNull;

	if (CGGetActiveDisplayList(16, displays, &count) != kCGErrorSuccess)
		return CGRectNull;
	for (uint32_t i = 0; i < count; i++)
		all = CGRectUnion(all, CGDisplayBounds(displays[i]));

	CGPoint offset = _HIClassicHostOffset();

	return CGRectIsNull(all) ? all : CGRectOffset(all, offset.x, offset.y);
}

// The frame that the window system's window of a window gets for the frame the window has (both in the window system's space). The
// Window Manager of the classic Mac OS gives a window no pixels of its own: its port is a view of the screen, so a window that is
// larger than the screens (a program that makes one of 16000 by 16000 points to be sure to cover every screen) shows what the
// screens can show of it, and the window system is not asked for a window it cannot place on a screen. The window keeps its size,
// its port and its regions; only the window system's window is limited to the part of the frame that is on a screen. A frame that
// is not on any screen keeps its place and is limited in size.
static CGRect hostFrameOfFrame(CGRect frame, CGPoint* shift)
{
	CGRect limit = screensBounds();
	CGRect shown = CGRectIntersection(frame, limit);

	*shift = CGPointZero;
	if (CGRectIsNull(limit))
		return frame;
	// (a frame that only touches the screens has an intersection with no area, not a null one, and is on no screen either)
	if (CGRectIsEmpty(shown))
		shown = CGRectMake(frame.origin.x, frame.origin.y, MIN(frame.size.width, limit.size.width), MIN(frame.size.height, limit.size.height));
	*shift = CGPointMake(shown.origin.x - frame.origin.x, shown.origin.y - frame.origin.y);
	return shown;
}

// Remembers the frame of the window system's window of a window for the frame the window has, and gives it
static CGRect setHostFrame(WindowRef window, CGRect frame)
{
	CGPoint shift;
	CGRect host = hostFrameOfFrame(frame, &shift);

	window->clamped = !CGSizeEqualToSize(host.size, frame.size);
	window->hostFrame = host;
	window->hostShift = window->clamped ? shift : CGPointZero;
	return host;
}

// The part of a rectangle of the window's frame (its top left is the frame's origin, the strip is at the top) that the window system's
// window shows, and the place in the window system's window where it goes. False when there is none.
static bool clipToHostWindow(WindowRef window, CGRect* rect, CGPoint* place)
{
	if (window->clamped)
	{
		CGRect shown = CGRectMake(window->hostShift.x, window->hostShift.y, window->hostFrame.size.width, window->hostFrame.size.height);

		*rect = CGRectIntersection(*rect, shown);
		if (CGRectIsNull(*rect) || CGRectIsEmpty(*rect))
			return false;
		*place = CGPointMake(rect->origin.x - window->hostShift.x, rect->origin.y - window->hostShift.y);
	}
	else
		*place = rect->origin;
	return true;
}

#pragma mark Layers

// The layer a class lives in: the windows of a higher layer are in front of those of a lower one
static int layerOfClass(WindowClass cls)
{
	switch (cls)
	{
		case kOverlayWindowClass:
		case kHelpWindowClass:
			return 3;
		case kModalWindowClass:
		case kMovableModalWindowClass:
		case kAlertWindowClass:
		case kMovableAlertWindowClass:
		case kSheetAlertWindowClass:
			return 2;
		case kFloatingWindowClass:
		case kUtilityWindowClass:
		case kToolbarWindowClass:
			return 1;
		default:
			return 0;
	}
}

// The level the window system stacks a window of the class at: floating windows are in front of the
// document windows, the windows of a modal class in front of those. The window system that has a say
// in the stacking of windows (see CGSSetWindowLevel) takes these.
static CGWindowLevel levelOfClass(WindowClass cls)
{
	switch (layerOfClass(cls))
	{
		case 1:
			return kCGFloatingWindowLevel;
		case 2:
			return kCGModalPanelWindowLevel;
		default:
			return kCGNormalWindowLevel;
	}
}

static bool isFloating(WindowRef window)
{
	return layerOfClass(window->windowClass) == 1;
}

static Rect structureOf(WindowRef window);
static Rect hostStructureOf(WindowRef window);
#ifndef __LP64__
static void calcDefinitionRegions(WindowRef window);
static void showDefinitionFrame(WindowRef window, CGrafPtr port);
static void paintDefinitionFrame(WindowRef window);
static Rect standardStructureOf(WindowRef window);
#endif

// Whether the window's frame is the program's: its window definition function calculates, draws and hit-tests it
static bool usesDefinition(WindowRef window)
{
	return window->defProc && window->defReady;
}

// What the window of the window system holds around the content, on each side: the frame that the window's own definition
// calculated, else the menu strip above the content (0 for none)
static Rect hostMarginsOf(WindowRef window)
{
	if (!window->screen && usesDefinition(window))
		return window->defInsets;
	return (Rect) { (short) window->stripHeight, 0, 0, 0 };
}
static struct HIClassicFrame classicFrameOf(WindowRef window);

// Takes the window out of the list (lock held)
#ifndef __LP64__
static void (*g_windowListObserver)(WindowRef front);

// The bytes after the WindowRecord fields that a DialogRecord has (items, textH, editField, editOpen, aDefItem; 14 bytes of
// the 16 the port keeps for them), for the Dialog Manager to fill: a program that uses a DialogPtr as a record reads them
void* _HIWindowDialogFields(WindowRef window)
{
	return window ? (char*) window + kClassicDialogFieldsAt : NULL;
}

static struct ClassicWindowFields* classicFields(WindowRef window)
{
	return (struct ClassicWindowFields*) ((char*) window + kClassicWindowFieldsAt);
}

// Brings the WindowRecord fields of the window up to date with it. They are what a program that uses a WindowPtr as the
// record reads. Not kept: windowDefProc, dataHandle and titleWidth (no definition procedure handle, and the frame is drawn by
// the window system; windowPic is the picture that SetWindowPic stored); they start as zero, and the dataHandle that a definition
// function of the classic environment sets (_HISetClassicWindowDefinitions) stays as it set it. controlList is the Control Manager's
// (_HIWindowSetControlList): zero in a program whose controls are not records.
static void syncRecord(WindowRef window)
{
	if (!window->port)
		return;

	windowsShownChanged();

	struct ClassicWindowFields* fields = classicFields(window);
	Rect structure = structureOf(window);

	// windowKind is the program's to write too (a desk accessory puts its driver reference number there): the record,
	// zero until the first call here, keeps it
	if (fields->windowKind == 0)
		fields->windowKind = window->kind;
	fields->visible = window->visible;
	fields->hilited = window->hilited;
	fields->goAwayFlag = (window->attributes & kWindowCloseBoxAttribute) != 0;
	if (!fields->strucRgn)
		fields->strucRgn = NewRgn();
	if (!fields->contRgn)
		fields->contRgn = NewRgn();
	if (fields->strucRgn)
		RectRgn(fields->strucRgn, &structure);
	if (fields->contRgn)
		RectRgn(fields->contRgn, &window->content);
	fields->updateRgn = window->updateRegion;
	fields->refCon = (SInt32) window->refCon;
	calcDefinitionRegions(window);
}

// The title of the window as the pascal string that titleHandle holds
static void syncRecordTitle(WindowRef window)
{
	if (!window->port)
		return;

	struct ClassicWindowFields* fields = classicFields(window);
	Str255 title = { 0 };

	if (window->title)
		CFStringGetPascalString(window->title, title, sizeof(title), kCFStringEncodingMacRoman);
	if (!fields->titleHandle)
		fields->titleHandle = _RecordNewMMHandle(title[0] + 1);
	else
		_RecordSetMMHandleSize(fields->titleHandle, title[0] + 1);
	if (fields->titleHandle && *fields->titleHandle)
		memcpy(*fields->titleHandle, title, title[0] + 1);
}

// The order of the windows changed (lock held): each window's nextWindow, and the observer of the list, which is the
// classic layer's WindowList in low memory, are brought up to date. The observer must not call back into this file.
static void syncListLocked(void)
{
	windowsShownChanged();
	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
	{
		if (w->port)
			classicFields(w)->nextWindow = w->next;
	}
	if (g_windowListObserver)
		g_windowListObserver(g_windows);
}

// The observer is told the front of the list of windows (the window that WindowList names: any window, shown or not) now and
// each time the order or the set of windows changes. NULL removes it.
void _HISetWindowListObserver(void (*observer)(WindowRef front))
{
	pthread_mutex_lock(&g_lock);
	g_windowListObserver = observer;
	if (observer)
		observer(g_windows);
	pthread_mutex_unlock(&g_lock);
}

// Each time through the event loop the back buffers of the windows are flushed to the screen (the documentation of
// QDFlushPortBuffer). Says whether a flush was put off, which the caller does not wait longer than a short time for.
Boolean _HIWindowsFlushPorts(void)
{
	Boolean putOff = _QDFlushDirtyPorts();

	_HIClassicScreenPoll();
	return putOff;
}

// The visible windows of the classic screen, from the back to the front
ItemCount _HIWindowsCopyScreenList(struct HIScreenWindow** list)
{
	ItemCount count = 0, at;

	*list = NULL;
	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
		count++;
	*list = calloc(count + 1, sizeof(**list));
	at = count;
	for (struct OpaqueWindowPtr* w = g_windows; *list && w; w = w->next)
	{
		if (!w->screen || !w->visible || w->collapsed || w->appHidden)
			continue;
		(*list)[--at] = (struct HIScreenWindow) { w, w->content, structureOf(w), w->port, w->hilited, classicFrameOf(w), w->defProc && w->defReady };
	}
	pthread_mutex_unlock(&g_lock);
	if (!*list)
		return 0;
	// the windows that were taken are at the end of the list
	memmove(*list, *list + at, (count - at) * sizeof(**list));
	return count - at;
}
#else
#define syncRecord(window) ((void) 0)
#define syncRecordTitle(window) ((void) 0)
#define syncListLocked() ((void) 0)
Boolean _HIWindowsFlushPorts(void)
{
	return false;
}
void* _HIWindowDialogFields(WindowRef window)
{
	return NULL;
}
#endif

static void unlinkWindow(WindowRef window)
{
	for (struct OpaqueWindowPtr** p = &g_windows; *p; p = &(*p)->next)
	{
		if (*p == window)
		{
			*p = window->next;
			break;
		}
	}
	window->next = NULL;
#ifndef __LP64__
	if (window->port)
		classicFields(window)->nextWindow = NULL;
#endif
	syncListLocked();
}

// The layer of a window. On the classic screen a modal or alert window is a window of the list like any other (the Window Manager of the
// classic Mac OS has no layers: SelectWindow and BringToFront put any window in front of all the others, Inside Macintosh volume I). It is
// the Dialog Manager's modal loop that keeps a dialog in front. So is a tool window that NewWindow or one of its relatives made: the
// program orders such windows itself, with SendBehind and BringToFront, until the list is as it wants it. GUESS: a floating window of
// CreateNewWindow, a call of the Window Manager that has a floating layer (Mac OS 8.5), is in that layer.
static int layerOf(WindowRef window)
{
	// A sheet is in the layer of the window it is on
	if (window->sheetParent)
		return layerOf(window->sheetParent);

	int layer = layerOfClass(window->windowClass);

	return window->screen && (layer == 2 || (layer == 1 && window->classic)) ? 0 : layer;
}

// Puts the window in front of the windows of its layer (lock held)
static void linkWindowInFront(WindowRef window)
{
	struct OpaqueWindowPtr** p = &g_windows;
	while (*p && layerOf(*p) > layerOf(window))
		p = &(*p)->next;
	window->next = *p;
	*p = window;
	syncListLocked();
}

// The records of the windows of other frameworks (lock held for the list)
static struct OpaqueWindowPtr* g_foreignWindows;

static bool isLive(WindowRef window)
{
	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
	{
		if (w == window)
			return true;
	}
	for (struct OpaqueWindowPtr* w = g_foreignWindows; w; w = w->next)
	{
		if (w == window)
			return true;
	}
	return false;
}

static WindowRef windowForCGSWindow(CGSWindowID wid)
{
	WindowRef found = NULL;

	// (the windows of the classic screen have none)
	if (wid == 0)
		return NULL;
	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
	{
		if (w->cgsWindow == wid)
		{
			found = w;
			break;
		}
	}
	pthread_mutex_unlock(&g_lock);
	return found;
}

#pragma mark Events

// A window event (with the window as its direct object) for the caller's parameters, or NULL
static EventRef createWindowEvent(WindowRef window, UInt32 kind)
{
	EventRef event;

	if (CreateEvent(NULL, kEventClassWindow, kind, _HICurrentTime(), kEventAttributeNone, &event) != noErr)
		return NULL;
	SetEventParameter(event, kEventParamDirectObject, typeWindowRef, sizeof(window), &window);
	return event;
}

// Sends an event of createWindowEvent() to the window, and releases it
static OSStatus sendWindowEventRef(WindowRef window, EventRef event)
{
	if (!event)
		return memFullErr;
	OSStatus result = SendEventToEventTarget(event, window->target);
	ReleaseEvent(event);
	return result;
}

static OSStatus sendWindowEvent(WindowRef window, UInt32 kind)
{
	return sendWindowEventRef(window, createWindowEvent(window, kind));
}

static void postWindowEvent(WindowRef window, UInt32 kind)
{
	EventRef event = createWindowEvent(window, kind);

	if (!event)
		return;
	PostEventToQueue(GetMainEventQueue(), event, kEventPriorityStandard);
	ReleaseEvent(event);
}

// Runs the function on the main run loop, in its common modes, once the work in hand there is done
#ifdef __BLOCKS__
static void performOnMainRunLoop(void (*function)(void* context), void* context)
{
	CFRunLoopPerformBlock(CFRunLoopGetMain(), kCFRunLoopCommonModes, ^{
		function(context);
	});
}
#else
// Without Blocks (the ppc slice, Mac OS X 10.5 API): a timer that fires once, as soon as the run loop looks at its
// timers
struct MainRunLoopWork
{
	void (*function)(void* context);
	void* context;
};

static void mainRunLoopWorkFired(CFRunLoopTimerRef timer, void* info)
{
	const struct MainRunLoopWork* work = info;

	work->function(work->context);
}

static void mainRunLoopWorkRelease(const void* info)
{
	free((void*) info);
}

static void performOnMainRunLoop(void (*function)(void* context), void* context)
{
	struct MainRunLoopWork* work = malloc(sizeof(*work));

	if (!work)
		return;
	work->function = function;
	work->context = context;

	CFRunLoopTimerContext timerContext = { 0, work, NULL, mainRunLoopWorkRelease, NULL };
	CFRunLoopTimerRef timer = CFRunLoopTimerCreate(NULL, CFAbsoluteTimeGetCurrent(), 0, 0, 0, mainRunLoopWorkFired,
		&timerContext);

	if (!timer)
	{
		free(work);
		return;
	}
	CFRunLoopAddTimer(CFRunLoopGetMain(), timer, kCFRunLoopCommonModes);
	CFRelease(timer);
}
#endif

// Asks for the window's content to be drawn: one kEventWindowUpdate is queued however many parts are invalidated
#if !__LP64__
static void erasePortPattern(WindowRef window, const Rect* rect)
{
	CGrafPtr saved;
	GDHandle device;
	GetGWorld(&saved, &device);
	SetPortWindowPort(window);
	EraseRect(rect);
	_HIRestorePortAndDevice(saved, device);
}
#endif

static void renderCompositing(WindowRef window);
#ifndef __LP64__
static void eraseUpdateRegion(WindowRef window);
static void invalidateContent(WindowRef window, RgnHandle region);
static Point portOrigin(WindowRef window);
#endif

// The update of a window that gets no update events, on the main run loop
static void drawUntrackedUpdate(void* context)
{
	WindowRef window = context;

	if (!IsValidWindowPtr(window))
		return;
	window->updatePending = false;
	if (window->compositing)
	{
		renderCompositing(window);
		return;
	}
#ifndef __LP64__
	eraseUpdateRegion(window);
	DrawControls(window);
	SetEmptyRgn(window->updateRegion);
#endif
}

static void scheduleUpdate(WindowRef window)
{
	if (window->updatePending || !window->visible)
		return;
	window->updatePending = true;
	if (window->attributes & kWindowNoUpdatesAttribute)
	{
		// A window that gets no update events is drawn by the toolbox: its background and its controls
		performOnMainRunLoop(drawUntrackedUpdate, window);
		CFRunLoopWakeUp(CFRunLoopGetMain());
		return;
	}
	postWindowEvent(window, kEventWindowUpdate);
}

// The frame of a window of the classic screen shows whether the window is highlighted: it is painted again when that changes
static void repaintFrameOnScreen(WindowRef window)
{
	if (!window->visible || window->collapsed || window->appHidden)
		return;
	if (!window->screen)
	{
#ifndef __LP64__
		paintDefinitionFrame(window);
#endif
		return;
	}

	Rect structure = structureOf(window);

	_HIClassicScreenInvalidate(&structure);
}

#if !__LP64__
static OSStatus paintWindowContent(WindowRef window);
static void disposeWindowExtras(WindowRef window);
static void applyWindowGroupLevel(WindowRef window);
static void layoutWindowToolbar(WindowRef window);
static void updateGroupActivation(WindowRef previous, WindowRef active);
static void updateGroupVisibility(WindowGroupRef group);
static void moveGroupWindows(WindowRef window, const Rect* previous);
static bool bringGroupWindowsToFront(WindowRef window);
static WindowGroupRef windowGroupWithAttribute(WindowRef window, WindowGroupAttributes attribute);
static const WindowDefSpec* registeredWindowDefinitionSpec(SInt16 id);
static SInt32 eventWindowDefinition(SInt16 variation, WindowRef window, SInt16 message, SInt32 data);
#endif

static void setActive(WindowRef window, bool active)
{
	if (window->active == active)
		return;
	window->active = active;
	window->hilited = active;
	syncRecord(window);
	repaintFrameOnScreen(window);
	_HIControlsWindowActivationChanged(window);
#ifndef __LP64__
	_HIDropPendingActivation(window);
	if (window->classic)
	{
		// The program gets an activate event from the Event Manager
		postWindowEvent(window, active ? kEventWindowActivated : kEventWindowDeactivated);
		return;
	}
	// QUIRK: WaitNextEvent() also reports the activation of a Carbon window that has no standard handler; the
	// window's handlers get their events as any window's do. Not documented. Evidence: black-box observation on
	// Mac OS X 10.14.4 i386 (tier 2): activateEvt for CreateNewWindow() windows without the standard handler,
	// with and without compositing and window handlers.
	// Test: tests/src/carbon_window_event_manager_input.c
	if (!(window->attributes & kWindowStandardHandlerAttribute))
		_HIPostActivateRecord(window, active);
#endif
	// QUIRK: kEventWindowActivated and kEventWindowDeactivated are followed by kEventWindowHandleActivate
	// and kEventWindowHandleDeactivate for the window. Not documented in this order. Evidence: black-box
	// observation on macOS 26.7.3 x86_64 (tier 2, mac-probes/carbon-windows/probe-windows64.c); Mojave
	// has not been observed (no login session on the Mac that could run it).
	// Test: test_quirk_activation_events in tests/src/carbon_windows.c
	sendWindowEvent(window, active ? kEventWindowActivated : kEventWindowDeactivated);
#ifndef __LP64__
	// QUIRK: in the 32-bit API the event is sent only to a window that has the standard handler
	// (kWindowStandardHandlerAttribute). Not documented. Evidence: black-box observation on Mojave 10.14.4
	// i386 (tier 2, mj2.c: with and without the standard handler and the compositing attribute).
	// Test: test_quirk_activation_events in tests/src/carbon_windows.c
	if (!(window->attributes & kWindowStandardHandlerAttribute))
		return;
#endif
	sendWindowEvent(window, active ? kEventWindowHandleActivate : kEventWindowHandleDeactivate);
}

// The window was made the active window, which is the application's main window (again, or it is about to be): the strip goes to
// it if it can carry one
static void mainWindowChosen(WindowRef window)
{
	g_stripMainChosen = window;
	if (_HIMenuStripsMainWindowOnly())
		_HIMenuStripsChanged();
}

static bool canActivate(WindowRef window)
{
#if !__LP64__
	if (window->activationScope == kWindowActivationScopeNone)
		return false;
#endif
	return !isFloating(window) && layerOfClass(window->windowClass) < 3 &&
		!(window->attributes & kWindowNoActivatesAttribute);
}

// The window that is active when none is chosen: the frontmost visible one that can be active
static WindowRef frontActivatable(void)
{
	WindowRef found = NULL;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
	{
		if (w->visible && !w->collapsed && canActivate(w)
#if !__LP64__
			&& !w->groupHidden
#endif
		)
		{
			found = w;
			break;
		}
	}
	pthread_mutex_unlock(&g_lock);
	return found;
}

static void activateWindow(WindowRef window)
{
	if (!canActivate(window))
		return;

	WindowRef previous = g_activeWindow;
	const bool becomes = !window->active;
	g_activeWindow = window;
	if (previous && previous != window)
		setActive(previous, false);
#ifndef __LP64__
	// The colors of its palette are on the screen when the window that became the frontmost gets to draw (Inside Macintosh:
	// Advanced Color Imaging, "Palette Manager", "How the Palette Manager Allocates Colors for Display": ActivatePalette is
	// called automatically when a window becomes the frontmost window)
	if (becomes)
		ActivatePalette(window);
#endif
	setActive(window, true);
#if !__LP64__
	updateGroupActivation(previous, window);
#endif
	mainWindowChosen(window);
}

// A window that the program selects, or shows in front, gets the keys: the window system is asked for them (CoreGraphics
// decides whether this program may ask). Not for a window that did not become the active one.
static void requestKeyboardFocus(WindowRef window)
{
	if (window == g_activeWindow && !window->screen && !window->foreign)
		_CGSRequestWindowKeyboardFocus(connection(), window->cgsWindow);
}

#pragma mark CoreGraphics events

static CGSize contentSize(WindowRef window);

// The Window Manager paints a window's content with its background when it shows it or gives it new area, before the
// program draws: what was in it is gone, and it is not left without pixels when the program declares it valid. Inside
// Macintosh: Macintosh Toolbox Essentials, Window Manager, "How a Window Is Drawn". Black-box observation on Mojave
// 10.14.4 (i386, and x86_64 for compositing windows): the content color is used, also over what a program drew before
// showing the window. An overlay window is transparent where it has not been drawn; the windows of the classic screen
// are painted by their definitions.
static void paintContentBackground(WindowRef window, CGRect area)
{
	if (!window->visible || window->screen || window->windowClass == kOverlayWindowClass)
		return;
#ifndef __LP64__
	if (window->hasContentPattern)
	{
		Rect rect = { CGRectGetMinY(area), CGRectGetMinX(area), CGRectGetMaxY(area), CGRectGetMaxX(area) };

		erasePortPattern(window, &rect);
		return;
	}
#endif
	CGColorRef color = _HIWindowCopyBackgroundColor(window);
	CGContextRef context = _HIWindowBeginDrawing(window);

	if (context)
	{
		CGContextSaveGState(context);
		if (color)
			CGContextSetFillColorWithColor(context, color);
		else
			CGContextSetRGBFillColor(context, 1, 1, 1, 1);
		CGContextFillRect(context, area);
		CGContextRestoreGState(context);
		_HIWindowEndDrawing(window, context, area);
	}
	CGColorRelease(color);
}

#ifndef __LP64__
// The part of the port's rectangle that has pixels (in the port's coordinates): all of it for a port with pixels of its own, the part
// that is on the display for a window port that has the display's memory laid out for it (see the QD ports). Empty for none.
static Rect portPixelsRect(CGrafPtr port)
{
	PixMapHandle pixMap = _QDPortPixMap(port);
	Rect bounds, shown;

	GetPortBounds(port, &bounds);
	if (!pixMap || !*pixMap || !SectRect(&bounds, &(*pixMap)->bounds, &shown))
		SetRect(&shown, 0, 0, 0, 0);
	return shown;
}

// After the window moved or changed size: the part of its content that has pixels now and had none before (a window that comes onto
// the screen from beyond its edge; the Window Manager of the classic Mac OS gives a window no pixels of its own) is erased, white as the
// content of a new window, and goes into the update region, so that the program draws it (Inside Macintosh: Macintosh Toolbox Essentials,
// Window Manager, "MoveWindow" and "How a Window Is Drawn").
static void contentGainedPixels(WindowRef window, const Rect* before)
{
	Rect after = portPixelsRect(window->port), overlap;

	if (EmptyRect(&after))
		return;
	if (!SectRect(&after, before, &overlap))
		overlap = (Rect) { after.top, after.left, after.top, after.left };

	// what after has outside overlap: the bands above and below it, and those to its left and right
	const Rect parts[4] = {
		{ after.top, after.left, overlap.top, after.right },
		{ overlap.bottom, after.left, after.bottom, after.right },
		{ overlap.top, after.left, overlap.bottom, overlap.left },
		{ overlap.top, overlap.right, overlap.bottom, after.right },
	};
	RgnHandle gained = NewRgn(), one = NewRgn();

	for (int i = 0; gained && one && i < 4; i++)
	{
		if (EmptyRect(&parts[i]))
			continue;
		// an overlay window is transparent where it has not been drawn
		if (window->windowClass != kOverlayWindowClass)
		{
			_QDPortClearRectToWhite(window->port, &parts[i]);
			if (window->hasContentColor)
			{
				Rect bounds;

				GetPortBounds(window->port, &bounds);
				paintContentBackground(window, CGRectMake(parts[i].left - bounds.left, parts[i].top - bounds.top,
					parts[i].right - parts[i].left, parts[i].bottom - parts[i].top));
			}
		}
		RectRgn(one, &parts[i]);
		UnionRgn(gained, one, gained);
	}
	if (gained && !EmptyRgn(gained))
		InvalWindowRgn(window, gained);
	if (gained)
		DisposeRgn(gained);
	if (one)
		DisposeRgn(one);
}
#endif

static void windowBoundsChanged(WindowRef window, const Rect* now, UInt32 flags)
{
	Rect previous = window->content;

	if (EqualRect(&previous, now))
		return;

	// a window of the window system that shares the screen uncovers what it leaves of the windows behind it (on the classic screen
	// applyBounds sees to it)
	if (!window->screen)
		takeScreenWrites();
	struct ScreenVisibility* before = !window->screen && sharesScreen(window) ? screenVisibility() : NULL;

	window->content = *now;
#ifndef __LP64__
	syncRecord(window);
	if (window->port)
	{
		Rect shownBefore = portPixelsRect(window->port);

		QDPortSetGlobalOrigin(window->port, now->left, now->top);
		if (now->right - now->left != previous.right - previous.left || now->bottom - now->top != previous.bottom - previous.top)
			_QDResizePort(window->port, now->right - now->left, now->bottom - now->top);
		contentGainedPixels(window, &shownBefore);
		// what the window shows at its new size does not wait for the program to ask for events
		if (window->visible && !window->screen)
			QDFlushPortBuffer(window->port, NULL);
	}
	if (usesDefinition(window))
	{
		// the definition works from the port's place, which has only now moved
		syncRecord(window);
		if (now->right - now->left != previous.right - previous.left || now->bottom - now->top != previous.bottom - previous.top)
			repaintFrameOnScreen(window);
	}
#endif
	screenUncovered(before);
	if (now->right - now->left != previous.right - previous.left || now->bottom - now->top != previous.bottom - previous.top)
	{
		flags |= kWindowBoundsChangeSizeChanged;
		if (!(flags & kWindowBoundsChangeZoom))
			window->zoomedOut = false;
	}
	if (now->left != previous.left || now->top != previous.top)
		flags |= kWindowBoundsChangeOriginChanged;

#ifdef __LP64__
	// the backing of the new size starts out empty
	if (flags & kWindowBoundsChangeSizeChanged)
		paintContentBackground(window, (CGRect) { CGPointZero, contentSize(window) });
#endif
	if (flags & kWindowBoundsChangeSizeChanged)
		_HIControlsWindowResized(window, now->right - now->left, now->bottom - now->top);
#if !__LP64__
	layoutWindowToolbar(window);
#endif
	Rect newBounds = *now;
	// QUIRK: kEventWindowBoundsChanging is sent before kEventWindowBoundsChanged when the bounds change. Not
	// documented for a program's own bounds change. Evidence: black-box observation on macOS 26.7.3 x86_64
	// (tier 2, mac-probes/carbon-windows/probe-windows64.c); Mojave not observed.
	// Test: test_quirk_bounds_changing_event in tests/src/carbon_windows.c
	const UInt32 kinds[] = { kEventWindowBoundsChanging, kEventWindowBoundsChanged };
	for (size_t i = 0; i < sizeof(kinds) / sizeof(kinds[0]); i++)
	{
		EventRef event = createWindowEvent(window, kinds[i]);

		if (event)
		{
			SetEventParameter(event, kEventParamAttributes, typeUInt32, sizeof(flags), &flags);
			SetEventParameter(event, kEventParamOriginalBounds, typeQDRectangle, sizeof(previous), &previous);
			SetEventParameter(event, kEventParamPreviousBounds, typeQDRectangle, sizeof(previous), &previous);
			SetEventParameter(event, kEventParamCurrentBounds, typeQDRectangle, sizeof(newBounds), &newBounds);
		}
		sendWindowEventRef(window, event);
	}
	layoutAttached(window);
#if !__LP64__
	if (previous.top != newBounds.top || previous.left != newBounds.left)
		moveGroupWindows(window, &previous);
#endif

	// A new size needs the content drawn again
	if (flags & kWindowBoundsChangeSizeChanged)
	{
		Rect all = { 0, 0, now->bottom - now->top, now->right - now->left };
		RgnHandle rect = NewRgn();

		RectRgn(rect, &all);
		UnionRgn(window->updateRegion, rect, window->updateRegion);
		DisposeRgn(rect);
		scheduleUpdate(window);
	}
}

// Once the events that came together are handled: a window system that gave the focus to no window of ours has
// deactivated the active window
static void checkFocus(void* context)
{
	g_focusCheckQueued = false;
	if (g_keyWindow == 0 && g_activeWindow && IsValidWindowPtr(g_activeWindow))
		setActive(g_activeWindow, false);
}

static WindowRef onScreenWindowInFront(WindowRef window);
static void orderOnScreen(WindowRef window);

static void cgsWindowEvent(CGSWindowEventKind kind, CGSWindowID wid, CGRect rect, void* info)
{
	if (kind == kCGSWindowEventCloseRequested && _HIClassicScreenIsSurface(wid))
	{
		// The close button of the classic screen asks the program to quit
		_HIClassicScreenCloseRequested();
		return;
	}

	WindowRef window = windowForCGSWindow(wid);

	if (!window)
		return;

	switch (kind)
	{
		case kCGSWindowEventCloseRequested:
			// Like a click in the close box: the handlers decide (a window with the standard handler closes)
			postWindowEvent(window, kEventWindowClose);
			break;
		case kCGSWindowEventActivated:
			g_keyWindow = wid;
			if (window->visible && canActivate(window) && window->classic && onScreenWindowInFront(window) != NULL)
			{
				// A program of the classic Window Manager decides what is in front: it gets the mouse-down in a window behind the
				// front one and calls SelectWindow if it wants it. The focus the window system gave the window changes no window
				// in the list, and the stacking the window system made (a click raises the window) is put back.
				orderOnScreen(window);
			}
			else if (window->visible && canActivate(window))
			{
				// The window system gave the window the focus: it is the active window, in front
				pthread_mutex_lock(&g_lock);
				unlinkWindow(window);
				linkWindowInFront(window);
				pthread_mutex_unlock(&g_lock);
				activateWindow(window);
			}
			break;
		case kCGSWindowEventDeactivated:
			if (g_keyWindow == wid)
			{
				g_keyWindow = 0;
				// The focus often goes on to another window of the process (a floating window): that is not
				// a deactivation. Once the events that came together are handled, a window system that
				// gave the focus to nobody of ours has deactivated the active window.
				if (!g_focusCheckQueued)
				{
					g_focusCheckQueued = true;
					performOnMainRunLoop(checkFocus, NULL);
				}
			}
			break;
		case kCGSWindowEventBounds:
		{
			// the window system's frame is in its own space; the program's global space may be a part of it
			CGPoint offset = _HIClassicHostOffset();

			if (window->clamped)
			{
				if (CGRectEqualToRect(rect, window->hostFrame))
					break;   // the frame that was asked for
				if (CGSizeEqualToSize(rect.size, window->hostFrame.size))
				{
					// the window system moved the window: the window moves with it and keeps its size
					Rect moved = window->content;

					OffsetRect(&moved, (short) (rect.origin.x - window->hostFrame.origin.x), (short) (rect.origin.y - window->hostFrame.origin.y));
					window->hostFrame = rect;
					windowBoundsChanged(window, &moved, 0);
					break;
				}
				// the window system sized the window: it is the size of the window now
				window->clamped = false;
				window->hostShift = CGPointZero;
			}

			if (window->stripResizePending)
			{
				if (CGSizeEqualToSize(rect.size, window->stripStaleSize))
				{
					// The window system answers with the size from before the strip came or went: it had not seen that change
					// yet (a Wayland compositor's configure that crossed it), or it does not let the window change its size. It is
					// no change of the user's: the content keeps its size, and the new size is asked for once more.
					if (window->stripResizeRetries > 0)
					{
						Rect content = window->content;

						window->stripResizeRetries--;
						applyBounds(window, &content, 0);
					}
					break;
				}
				window->stripResizePending = false;
			}

			// the frame that was set, or the one from before it that the window system had not left yet, is no change
			if (CGRectEqualToRect(rect, window->hostFrame))
				break;
			if (window->staleHostPending && CGRectEqualToRect(rect, window->staleHostFrame))
			{
				window->staleHostPending = false;
				break;
			}
			window->staleHostPending = false;
			window->hostFrame = rect;

			Rect margins = hostMarginsOf(window);
			Rect now = { (short) (rect.origin.y - offset.y) + margins.top, (short) (rect.origin.x - offset.x) + margins.left,
				(short) (rect.origin.y - offset.y + rect.size.height) - margins.bottom,
				(short) (rect.origin.x - offset.x + rect.size.width) - margins.right };

			windowBoundsChanged(window, &now, 0);
			break;
		}
	}
}

void _HIWindowsObserveWindowSystem(void)
{
	if (!g_eventProcRegistered)
	{
		g_eventProcRegistered = true;
		_CGSSetWindowEventProc(cgsWindowEvent, NULL);
	}
}

#pragma mark Ports

#ifndef __LP64__
static CFStringRef kQDFlushName = CFSTR("com.darlinghq.QD.PortFlushed");
extern void _QDPaletteWindowDisposed(WindowRef window);
extern void _QDPortClearToWhite(CGrafPtr port);
extern Boolean _QDScreenShownColors(short pixelSize, uint32_t* rgb);

// The colors of a port's color table as the table of an indexed color space: three bytes an entry, in the order of the
// pixel values (a device table is indexed by position, any other by the value field of its entries)
static CGColorSpaceRef createIndexedSpace(CTabHandle table, short depth)
{
	unsigned char colors[256 * 3] = { 0 };
	uint32_t shown[256];

	// The pixels of a window are in the screen's memory on a Mac, and the screen shows them through its hardware palette, which a program
	// can set apart from the device's table (the video driver's SetEntries): the window's pixels are shown with the screen's colors
	if (_QDScreenShownColors(depth, shown))
	{
		for (size_t i = 0; i < (size_t) 1 << depth; i++)
		{
			colors[i * 3] = (shown[i] >> 16) & 0xFF;
			colors[i * 3 + 1] = (shown[i] >> 8) & 0xFF;
			colors[i * 3 + 2] = shown[i] & 0xFF;
		}

		CGColorSpaceRef base = CGColorSpaceCreateDeviceRGB();
		CGColorSpaceRef space = base ? CGColorSpaceCreateIndexed(base, 255, colors) : NULL;

		CGColorSpaceRelease(base);
		return space;
	}
	if (!table || !*table)
		return NULL;
	size_t entries = (size_t) (*table)->ctSize + 1;
	if (entries > 256)
		return NULL;
	bool byPosition = ((*table)->ctFlags & 0x8000) != 0;

	for (size_t i = 0; i < entries; i++)
	{
		size_t index = byPosition ? i : (size_t) (unsigned short) (*table)->ctTable[i].value;

		if (index >= 256)
			continue;
		colors[index * 3] = (*table)->ctTable[i].rgb.red >> 8;
		colors[index * 3 + 1] = (*table)->ctTable[i].rgb.green >> 8;
		colors[index * 3 + 2] = (*table)->ctTable[i].rgb.blue >> 8;
	}
	CGColorSpaceRef base = CGColorSpaceCreateDeviceRGB();
	CGColorSpaceRef space = base ? CGColorSpaceCreateIndexed(base, 255, colors) : NULL;

	CGColorSpaceRelease(base);
	return space;
}

static void releaseUnpacked(void* info, const void* data, size_t size)
{
	free((void*) data);
}

// The image of a part of a port (in the port's coordinates), or of all of it for a NULL part. A port can be much larger than what is shown
// of it (see hostFrameOfFrame), and only the pixels asked for are looked at.
static CGImageRef createImageOfPort(CGrafPtr port, const Rect* part)
{
	PixMapHandle pixMap = _QDPortPixMap(port);
	Rect bounds;
	CGImageRef image = NULL;

	if (!pixMap)
		return NULL;
	GetPortBounds(port, &bounds);

	Rect shown = bounds;

	if (part)
		SectRect(&bounds, part, &shown);
	// a port that has the display's memory laid out for it has pixels for the part of its rectangle on the display
	if (!SectRect(&shown, &(*pixMap)->bounds, &shown) || shown.right <= shown.left || shown.bottom <= shown.top)
		return NULL;

	size_t width = shown.right - shown.left, height = shown.bottom - shown.top;
	size_t rowBytes = GetPixRowBytes(pixMap);
	short depth = (*pixMap)->pixelSize;
	size_t firstColumn = (size_t) (shown.left - bounds.left);
	// at 1, 2 and 4 bits the first pixel of a port that has the display's memory laid out for it can start inside a byte
	ptrdiff_t shiftBits = ((ptrdiff_t) (bounds.left - (*pixMap)->bounds.left) * depth) % 8;
	size_t skip = depth < 8 ? (size_t) (shiftBits < 0 ? shiftBits + 8 : shiftBits) / (size_t) depth : 0;
	// the first pixel of the part; at 1, 2 and 4 bits the pixels of a row are packed, so the column is counted in bits below
	const unsigned char* pixels = (const unsigned char*) _QDPortOriginPixels(port) + (size_t) (shown.top - bounds.top) * rowBytes +
		(depth >= 8 ? firstColumn * (size_t) (depth / 8) : 0);
	CGDataProviderRef provider = CGDataProviderCreateWithData(NULL, pixels, rowBytes * height, NULL);
	// A port of 8 bits or fewer (1, 2, 4 and 8) is indexed: Quartz looks the colors up in the port's color table, which is the
	// screen's own table at the display depth, so a change of the table shows when the port is flushed again
	bool indexed = depth == 1 || depth == 2 || depth == 4 || depth == 8;
	CGColorSpaceRef space = indexed ? createIndexedSpace((*pixMap)->pmTable, depth) : CGColorSpaceCreateDeviceRGB();

	if (provider && space)
	{
		if (depth == 8)
		{
			image = CGImageCreate(width, height, 8, 8, rowBytes, space, kCGImageAlphaNone, provider, NULL, false,
				kCGRenderingIntentDefault);
		}
		else if (indexed)
		{
			// 1, 2 and 4 bits: the pixels are packed, the leftmost in the high bits of a byte (Imaging With QuickDraw, "The PixMap
			// Record"); the image is given one byte to a pixel, with the same indices
			unsigned char* unpacked = malloc(width * height);
			CGDataProviderRef expanded = NULL;

			if (unpacked)
			{
				const unsigned char* src = pixels;
				unsigned mask = (1u << depth) - 1;

				for (size_t y = 0; y < height; y++)
					for (size_t x = 0; x < width; x++)
					{
						size_t bit = (x + firstColumn + skip) * (size_t) depth;
						unsigned byte = src[y * rowBytes + bit / 8];

						unpacked[y * width + x] = (byte >> (8 - depth - bit % 8)) & mask;
					}
				expanded = CGDataProviderCreateWithData(NULL, unpacked, width * height, releaseUnpacked);
			}
			if (expanded)
			{
				image = CGImageCreate(width, height, 8, 8, width, space, kCGImageAlphaNone, expanded, NULL, false,
					kCGRenderingIntentDefault);
				CGDataProviderRelease(expanded);
			}
			else
				free(unpacked);
		}
		else if (depth == 16)
		{
			// The 1-5-5-5 pixels of the port, as QDBeginCGContext() draws in them
			CGBitmapInfo info = ((*pixMap)->pixelFormat == 0x4C353535 ? kCGBitmapByteOrder16Little : kCGBitmapByteOrder16Big) |
				kCGImageAlphaNoneSkipFirst;

			image = CGImageCreate(width, height, 5, 16, rowBytes, space, info, provider, NULL, false, kCGRenderingIntentDefault);
		}
		else
		{
			// The same layout QDBeginCGContext() draws in: the display depth is BGRA, depth 32 ARGB
			bool bgra = (*pixMap)->pixelFormat == 0x42475241; // 'BGRA'
			CGBitmapInfo info = bgra ? (kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst) :
				(kCGBitmapByteOrder32Big | kCGImageAlphaPremultipliedFirst);

			image = CGImageCreate(width, height, 8, 32, rowBytes, space, info, provider, NULL, false, kCGRenderingIntentDefault);
		}
	}
	CGColorSpaceRelease(space);
	CGDataProviderRelease(provider);
	return image;
}

// A port was flushed: what it holds for a window goes on the window
static void portFlushed(CFNotificationCenterRef center, void* observer, CFNotificationName name, const void* object, CFDictionaryRef userInfo)
{
	WindowRef window = NULL;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
	{
		if (w->port == object || w->structurePort == object)
		{
			window = w;
			break;
		}
	}
	pthread_mutex_unlock(&g_lock);

	if (!window)
		return;
	if (window->structurePort == object)
	{
		if (window->visible && !window->appHidden && !window->collapsed && window->cgsWindow)
			showDefinitionFrame(window, window->structurePort);
		return;
	}
	if (window->screen)
	{
		// The part of the port that changed (in the content's coordinates), or all of it, goes on the classic screen
		Rect part = { 0, 0, window->content.bottom - window->content.top, window->content.right - window->content.left };
		CFStringRef keys[4] = { CFSTR("top"), CFSTR("left"), CFSTR("bottom"), CFSTR("right") };
		short* edges[4] = { &part.top, &part.left, &part.bottom, &part.right };

		for (int i = 0; userInfo && i < 4; i++)
		{
			CFNumberRef number = CFDictionaryGetValue(userInfo, keys[i]);

			if (number)
				CFNumberGetValue(number, kCFNumberShortType, edges[i]);
		}
		OffsetRect(&part, window->content.left, window->content.top);
		if (window->visible)
			_HIClassicScreenWindowDrew(window, &part);
		return;
	}

	// The part of the port that changed (in the port's coordinates), or all of it
	Rect part = { 0, 0, 0, 0 };
	bool whole = true;

	if (userInfo)
	{
		short edges[4] = { 0 };
		CFStringRef keys[4] = { CFSTR("top"), CFSTR("left"), CFSTR("bottom"), CFSTR("right") };
		int found = 0;

		for (int i = 0; i < 4; i++)
		{
			CFNumberRef number = CFDictionaryGetValue(userInfo, keys[i]);

			if (number && CFNumberGetValue(number, kCFNumberShortType, &edges[i]))
				found++;
		}
		// a notification without the edges names the port as a whole, as it did before this one carried a part
		if (found)
		{
			part = (Rect) { edges[0], edges[1], edges[2], edges[3] };
			whole = false;
		}
	}

	// The changed part is in the port's coordinates, whose origin a program can move (SetOrigin): the window's frame starts at the top left of
	// the port's rectangle. The window system's window shows only the part of the frame that is on a screen.
	Rect portRect;

	GetPortBounds((CGrafPtr) object, &portRect);

	Rect margins = hostMarginsOf(window);
	CGRect content = CGRectMake(margins.left, margins.top, portRect.right - portRect.left, portRect.bottom - portRect.top);
	CGRect area = whole ? content :
		CGRectMake(part.left - portRect.left + margins.left, part.top - portRect.top + margins.top, part.right - part.left, part.bottom - part.top);
	CGPoint origin;

	area = CGRectIntersection(area, content);
	if (CGRectIsNull(area) || !clipToHostWindow(window, &area, &origin))
		return;
	part = (Rect) { (short) (area.origin.y - margins.top + portRect.top), (short) (area.origin.x - margins.left + portRect.left),
		(short) (area.origin.y - margins.top + portRect.top + area.size.height),
		(short) (area.origin.x - margins.left + portRect.left + area.size.width) };

	CGImageRef image = createImageOfPort((CGrafPtr) object, &part);

	if (image)
	{
		_CGSWindowDrawImage(connection(), window->cgsWindow, image, origin);
		CGImageRelease(image);
	}
}

static void addPortObserver(void)
{
	CFNotificationCenterAddObserver(CFNotificationCenterGetLocalCenter(), NULL, portFlushed, kQDFlushName, NULL,
		CFNotificationSuspensionBehaviorDeliverImmediately);
}

static void observePorts(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;

	pthread_once(&once, addPortObserver);
}
#endif

#pragma mark Creating windows

static OSStatus styleOfWindow(WindowClass cls, WindowAttributes attributes, uint32_t* style)
{
	uint32_t flags = 0;

	switch (cls)
	{
		case kAlertWindowClass:
		case kModalWindowClass:
			// A modal window that cannot be moved has no title bar (dBoxProc; see also hasTitleBar())
			flags |= kCGSWindowStyleFixedSize | kCGSWindowStyleBorderless;
			break;
		case kMovableAlertWindowClass:
		case kMovableModalWindowClass:
		case kSheetWindowClass:
		case kSheetAlertWindowClass:
		case kDrawerWindowClass:
			flags |= kCGSWindowStyleFixedSize;
			break;
		case kFloatingWindowClass:
		case kUtilityWindowClass:
			flags |= kCGSWindowStyleFloating | kCGSWindowStyleUtility;
			break;
		case kDocumentWindowClass:
			break;
		case kPlainWindowClass:
		case kAltPlainWindowClass:
		case kSimpleWindowClass:
		case kHelpWindowClass:
		case kToolbarWindowClass:
			flags |= kCGSWindowStyleBorderless;
			break;
		case kOverlayWindowClass:
			// Drawn without any frame over the others, transparent where it draws nothing, and pointer
			// input goes through it: the window system does not manage such a window
			flags |= kCGSWindowStyleUnmanaged | kCGSWindowStyleBorderless | kCGSWindowStyleTransparent |
				kCGSWindowStyleNoFocus | kCGSWindowStyleIgnoresMouse | kCGSWindowStyleFloating;
			break;
		default:
			return errUnrecognizedWindowClass;
	}

	// A window without the resizable attribute has no size box, so the user cannot resize it (the program may, with SizeWindow): a plain
	// box as well as a document window (Inside Macintosh: Macintosh Toolbox Essentials, "Window Manager": only a window with a size box is
	// resized by the user). The window system is told so, and does not give it a size of its own choosing (a tiling compositor).
	if (cls != kOverlayWindowClass && !(attributes & kWindowResizableAttribute))
		flags |= kCGSWindowStyleFixedSize;
	if (!(attributes & kWindowCloseBoxAttribute))
		flags |= kCGSWindowStyleNoClose;
	if (attributes & kWindowNoActivatesAttribute)
		flags |= kCGSWindowStyleNoFocus;
	if (attributes & kWindowNoTitleBarAttribute)
		flags |= kCGSWindowStyleBorderless;
	if (attributes & kWindowIgnoreClicksAttribute)
		flags |= kCGSWindowStyleIgnoresMouse;
	*style = flags;
	return noErr;
}

// The attributes that make the frame of a window: a class that has no such frame does not take them
#define kFrameAttributes (kWindowCloseBoxAttribute | kWindowCollapseBoxAttribute | kWindowHorizontalZoomAttribute | \
	kWindowVerticalZoomAttribute | kWindowResizableAttribute | kWindowInWindowMenuAttribute | kWindowMetalAttribute | \
	kWindowNoTitleBarAttribute)

// What a class takes of kFrameAttributes
static WindowAttributes frameAttributesOfClass(WindowClass cls)
{
	switch (cls)
	{
		case kDocumentWindowClass:
			return kFrameAttributes;
		case kFloatingWindowClass:
		case kUtilityWindowClass:
			return kFrameAttributes & ~kWindowInWindowMenuAttribute;
		case kMovableModalWindowClass:
			return kWindowCloseBoxAttribute | kWindowHorizontalZoomAttribute | kWindowVerticalZoomAttribute |
				kWindowResizableAttribute | kWindowMetalAttribute;
		case kSheetWindowClass:
			return kWindowResizableAttribute;
		case kDrawerWindowClass:
			return kWindowResizableAttribute | kWindowMetalAttribute;
		default:
			return 0;
	}
}

// The attributes a window of the class has whether it was asked for them or not
static WindowAttributes automaticAttributesOfClass(WindowClass cls)
{
	switch (cls)
	{
		case kDocumentWindowClass:
			return kWindowInWindowMenuAttribute;
		case kFloatingWindowClass:
		case kHelpWindowClass:
		case kToolbarWindowClass:
			return kWindowHideOnSuspendAttribute;
		case kUtilityWindowClass:
			return kWindowHideOnSuspendAttribute | kWindowHideOnFullScreenAttribute | (1u << 14);
		case kSheetWindowClass:
		case kSheetAlertWindowClass:
		case kDrawerWindowClass:
			return kWindowDoesNotCycleAttribute;
		case kOverlayWindowClass:
			return kWindowNoShadowAttribute;
		default:
			return 0;
	}
}

// QUIRK: CreateNewWindow() refuses attributes a class does not support (errUnsupportedWindowAttributesForClass):
// for the classes that have no frame the close, collapse and zoom boxes, resizing and the other frame attributes,
// and every 64-bit window has to be a compositing window. The windows also get attributes of their class
// (a document window is in the window menu, a floating one hides on suspend, ...), which
// GetWindowAttributes() reports. The documentation lists the attributes of each class only in part. Evidence:
// black-box observation on macOS 26.7.3 x86_64 (tier 2, every class against every attribute,
// mac-probes/carbon-windows/probe-attrs64.c) and on Mojave 10.14.4 x86_64 for the combinations of the
// close box, the standard document attributes, the standard handler and ignore-clicks with compositing
// (tier 2, probe-windows64.c, which got -5601 or no window server for each class); the 32-bit API got the
// same attributes of the class on Mojave 10.14.4 i386 (tier 2, mj.c: every class against every attribute), and the
// same rules except for the compositing.
// Test: test_quirk_window_attributes_for_class in tests/src/carbon_windows.c
static OSStatus checkAttributesOfClass(WindowClass cls, WindowAttributes attributes)
{
#ifdef __LP64__
	if (!(attributes & kWindowCompositingAttribute))
		return errUnsupportedWindowAttributesForClass;
#endif
	if ((attributes & kFrameAttributes) & ~frameAttributesOfClass(cls))
		return errUnsupportedWindowAttributesForClass;
	return noErr;
}

// The frame the window system draws around the content of a window of the class (structure region minus
// content region). QUIRK: observed on macOS 26.7.3 (tier 2, probe-attrs64.c); Mojave not observed.
// Test: test_quirk_window_structure_of_class in tests/src/carbon_windows.c
static Rect frameOfClass(WindowClass cls, WindowAttributes attributes)
{
	switch (cls)
	{
		case kDocumentWindowClass:
		case kMovableModalWindowClass:
		case kMovableAlertWindowClass:
			// A metal window has a border of 5 points on the other three sides (macOS 26.7.3 x86_64 and
			// Mojave 10.14.4 i386, tier 2, mj.c and probe-attrs64.c)
			if (attributes & kWindowMetalAttribute)
				return (Rect) { 22, 5, 5, 5 };
			return (Rect) { (attributes & kWindowNoTitleBarAttribute) ? 0 : 22, 0, 0, 0 };
		case kFloatingWindowClass:
		case kUtilityWindowClass:
			// A side title bar is 16 points wide, on the left (Mojave 10.14.4 i386, tier 2, wprobe.c)
			if (attributes & kWindowSideTitlebarAttribute)
				return (Rect) { 0, 16, 0, 0 };
			return (Rect) { (attributes & kWindowNoTitleBarAttribute) ? 0 : 12, 0, 0, 0 };
		case kDrawerWindowClass:
			return (Rect) { 11, 11, 11, 11 };
		case kPlainWindowClass:
			return (Rect) { 1, 1, 1, 1 };
		case kAltPlainWindowClass:
			return (Rect) { 1, 1, 3, 3 };
		default:
			return (Rect) { 0, 0, 0, 0 };
	}
}

// The frame the window has now: that of its class, with the menu strip between the title bar and the content.
// The content region does not change with the strip (its place is where the program put it); the strip is part
// of the structure region, as the strip of an AppKit window is part of its frame.
// The frame of a window of the classic screen, which the Window Manager draws itself: that of the standard window definition the
// window's class and attributes stand for (documentProc and its variants for a window with a title bar, dBoxProc for a modal or
// alert window, plainDBox and altDBoxProc for the plain ones), rDocProc for a window made with it
static struct HIClassicFrame classicFrameOf(WindowRef window)
{
	struct HIClassicFrame frame = { kHIClassicFrameNone, false, false, false, 0 };

	switch (window->windowClass)
	{
		case kDocumentWindowClass:
		case kFloatingWindowClass:
		case kUtilityWindowClass:
		case kMovableModalWindowClass:
		case kMovableAlertWindowClass:
			if (window->attributes & kWindowNoTitleBarAttribute)
			{
				frame.kind = kHIClassicFramePlain;
				break;
			}
			frame.kind = window->roundDiameter ? kHIClassicFrameRounded : kHIClassicFrameDocument;
			frame.diameter = window->roundDiameter;
			frame.goAway = (window->attributes & kWindowCloseBoxAttribute) != 0;
			frame.zoom = (window->attributes & (kWindowFullZoomAttribute | kWindowHorizontalZoomAttribute | kWindowVerticalZoomAttribute)) != 0;
			frame.grow = (window->attributes & kWindowResizableAttribute) != 0;
			break;
		case kModalWindowClass:
		case kAlertWindowClass:
			frame.kind = kHIClassicFrameDBox;
			break;
		case kPlainWindowClass:
			frame.kind = kHIClassicFramePlain;
			break;
		case kAltPlainWindowClass:
			frame.kind = kHIClassicFrameAltDBox;
			break;
		default:
			break;
	}
	return frame;
}

static Rect frameOfWindow(WindowRef window)
{
	// the frame the window's own definition calculated, or that of the standard definition
	if (usesDefinition(window))
		return window->defInsets;
	if (window->screen)
	{
		struct HIClassicFrame classic = classicFrameOf(window);

		return _HIClassicFrameInsets(&classic);
	}

	return frameOfClass(window->windowClass, window->attributes);
}

static const EventTypeSpec kDefaultHandlerTypes[] = {
	{ kEventClassWindow, kEventWindowUpdate },
	{ kEventClassWindow, kEventWindowPaint },
	{ kEventClassWindow, kEventWindowClose },
	{ kEventClassCommand, kEventCommandProcess },
	{ kEventClassWindow, kEventWindowDrawContent },
	{ kEventClassWindow, kEventWindowClickContentRgn },
};

OSStatus _HIInstallStandardWindowHandler(EventTargetRef target)
{
	OSStatus status = paramErr;
	pthread_mutex_lock(&g_lock);
	for (WindowRef window = g_windows; window; window = window->next)
	{
		if (window->target != target)
			continue;

		if (window->attributes & kWindowStandardHandlerAttribute)
			status = eventHandlerAlreadyInstalledErr;
		else
		{
			// The target already has the window handler. The attribute enables its standard actions.
			window->attributes |= kWindowStandardHandlerAttribute;
			status = noErr;
		}
		break;
	}
	pthread_mutex_unlock(&g_lock);
	return status;
}

OSStatus CreateNewWindow(WindowClass cls, WindowAttributes attr, const Rect* rect, WindowRef* newWindow)
{
	if (!newWindow)
		return paramErr;

	*newWindow = NULL;

	// A NULL rectangle crashes the system's own function: it is an error here
	if (!rect)
		return paramErr;

	uint32_t style;
	OSStatus status = styleOfWindow(cls, attr, &style);

	if (status != noErr)
		return status;
	status = checkAttributesOfClass(cls, attr);
	if (status != noErr)
		return status;
	attr |= automaticAttributesOfClass(cls);

	_HIWindowsObserveWindowSystem();
	_HIObserveProcessCommands();

	// QUIRK: a rectangle with no area (or turned around) makes a window, not an error. Not documented. Evidence:
	// black-box observation on macOS 26.7.3 x86_64 (tier 2, probe-windows64.c); Mojave not observed (the window
	// system was not available to it). The window system gets at least one pixel.
	// Test: test_quirk_empty_window_rect in tests/src/carbon_windows.c
	CGPoint hostOffset = _HIClassicHostOffset();
	CGRect frame = CGRectMake(rect->left + hostOffset.x, rect->top + hostOffset.y, MAX(1, rect->right - rect->left),
		MAX(1, rect->bottom - rect->top));
	CGSRegionRef region = NULL;
	CGSWindowID wid = 0;
	// A window of the classic screen has no window of the window system: the Window Manager paints it into the screen
	bool onScreen = _HIClassicScreenOn();

	CGRect hostFrame = frame;
	CGPoint hostShift = CGPointZero;

	if (!onScreen)
	{
		hostFrame = hostFrameOfFrame(frame, &hostShift);
		if (CGSNewRegionWithRect(&hostFrame, &region) != kCGErrorSuccess)
			return memFullErr;
		CGError error = CGSNewWindow(connection(), 0, 0, 0, region, &wid);
		CGSRegionRelease(region);
		if (error != kCGErrorSuccess)
			return paramErr;
	}

	WindowRef window = _RecordNewPtr(sizeof(*window));  // a program's own code reads the record (the port, the fields of a WindowRecord)

	if (!window)
	{
		if (wid)
			CGSReleaseWindow(connection(), wid);
		return memFullErr;
	}
	window->magic = kWindowMagic;
	window->screen = onScreen;
	window->hostFrame = hostFrame;
	window->clamped = !onScreen && !CGSizeEqualToSize(hostFrame.size, frame.size);
	window->hostShift = window->clamped ? hostShift : CGPointZero;
	atomic_init(&window->retainCount, 1);
#if !__LP64__
	// as on 10.14: document windows and sheets have the scope All, floating and utility windows Independent
	window->activationScope = cls == kDocumentWindowClass || cls == kSheetWindowClass ? kWindowActivationScopeAll : kWindowActivationScopeIndependent;
#endif
	window->cgsWindow = wid;
	window->windowClass = cls;
	window->attributes = attr;
	window->content = *rect;
	window->updateRegion = NewRgn();
	window->target = _HICreateEventTarget(GetApplicationEventTarget());
	window->compositing = (attr & kWindowCompositingAttribute) != 0;
	window->controlsDirtyCount = 0;
	window->kind = 8;   // userKind
	window->alpha = 1;
	// QUIRK: the user state of a new window is its content rectangle moved up by the height of the frame above
	// the content (the title bar), so that the window is where its structure was after a zoom to the user
	// state, 22 points higher than it was made. Not documented. Evidence: black-box observation on Mojave 10.14.4
	// i386 (tier 2, probe-wm.c: GetWindowUserState() of documents made at two places).
	// Test: test_classic_zoom_window in tests/src/classic_window_manager.c
	window->userContent = *rect;
	OffsetRect(&window->userContent, 0, -frameOfClass(cls, attr).top);
	window->appContent = *rect;

	if (wid)
	{
		_CGSWindowSetStyle(connection(), wid, style);
		CGSSetWindowLevel(connection(), wid, levelOfClass(cls));
	}

#ifndef __LP64__
	// The window's port holds its pixels: transparent for an overlay, white otherwise
	short portHeight = (short) frame.size.height, portWidth = (short) frame.size.width;

	if (_QDPortInitInStorage(window->portStorage, kWindowPortStorage, &(Rect) { 0, 0, portHeight, portWidth }, &window->port) == noErr)
	{
		PixMapHandle pixMap = _QDPortPixMap(window->port);

		// The place first: the pixels of a window are the part of it that is on the screen (see the QD ports)
		QDPortSetGlobalOrigin(window->port, rect->left, rect->top);
		if (cls != kOverlayWindowClass && pixMap)
		{
			// White: all bits set in the direct depths; at 8 bits the first entry of the table, which is white in the
			// standard one (an indexed port cannot be transparent, so an overlay window is white too)
			_QDPortClearToWhite(window->port);
		}
		observePorts();
	}
#endif

	InstallEventHandler(window->target, windowDefaultHandler, sizeof(kDefaultHandlerTypes) / sizeof(kDefaultHandlerTypes[0]),
		kDefaultHandlerTypes, window, NULL);

	pthread_mutex_lock(&g_lock);
	linkWindowInFront(window);
	pthread_mutex_unlock(&g_lock);

	syncRecord(window);
	syncRecordTitle(window);
	_HIControlsWindowCreated(window);
	*newWindow = window;
	_HIMenuStripsChanged();
	return noErr;
}

// The content of a foreign window is at the bottom of its window of the window system: what is above it there (a menu
// bar inside the window) is counted as the strip
static void placeForeignContent(WindowRef window, const Rect* content)
{
	CGRect host = CGRectZero;
	short height = content->bottom - content->top, width = content->right - content->left;

	window->content = *content;
	window->stripHeight = 0;
	if (CGSGetWindowBounds(connection(), window->cgsWindow, &host) == kCGErrorSuccess && host.size.height > height)
		window->stripHeight = (int) (host.size.height - height);
#ifndef __LP64__
	if (window->port)
	{
		_QDResizePort(window->port, width, height);
		QDPortSetGlobalOrigin(window->port, content->left, content->top);
	}
#endif
}

// The WindowRef of a window that another framework made with CGSNewWindow(), for -[NSWindow windowRef]. The record has
// a port and bounds, so that the window can be drawn to with AGL; the window stays its maker's: it is not in the
// window list, gets no Carbon events, and DisposeWindow() leaves it alone.
WindowRef _HIWindowCreateForeign(CGSWindowID wid, const Rect* content)
{
	WindowRef window = _RecordNewPtr(sizeof(*window));

	if (!window)
		return NULL;
	window->magic = kWindowMagic;
	window->foreign = true;
	atomic_init(&window->retainCount, 1);
#if !__LP64__
	// a document window: the scope All (10.14)
	window->activationScope = kWindowActivationScopeAll;
#endif
	window->cgsWindow = wid;
	window->windowClass = kDocumentWindowClass;
	window->updateRegion = NewRgn();
	window->target = _HICreateEventTarget(GetApplicationEventTarget());
	window->kind = 8;   // userKind
	window->alpha = 1;
	window->userContent = *content;
	window->appContent = *content;
#ifndef __LP64__
	if (_QDPortInitInStorage(window->portStorage, kWindowPortStorage,
			&(Rect) { 0, 0, content->bottom - content->top, content->right - content->left }, &window->port) != noErr)
		window->port = NULL;
#endif
	placeForeignContent(window, content);

	pthread_mutex_lock(&g_lock);
	window->next = g_foreignWindows;
	g_foreignWindows = window;
	pthread_mutex_unlock(&g_lock);
	return window;
}

// The maker of a foreign window moved or sized it
void _HIWindowSetForeignContent(WindowRef window, const Rect* content)
{
	if (IsValidWindowPtr(window) && window->foreign)
		placeForeignContent(window, content);
}

// The maker of a foreign window is done with it
void _HIWindowDisposeForeign(WindowRef window)
{
	if (!IsValidWindowPtr(window) || !window->foreign)
		return;
	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr** link = &g_foreignWindows; *link; link = &(*link)->next)
	{
		if (*link == window)
		{
			*link = window->next;
			break;
		}
	}
	pthread_mutex_unlock(&g_lock);

	while (window->properties)
	{
		struct WindowProperty* property = window->properties;

		window->properties = property->next;
		free(property);
	}
	if (window->title)
		CFRelease(window->title);
	if (window->alternateTitle)
		CFRelease(window->alternateTitle);
	clearGroupOwners(window);
	if (window->group)
		ReleaseWindowGroup(window->group);
	if (window->updateRegion)
		DisposeRgn(window->updateRegion);
#ifndef __LP64__
	if (window->port)
		_QDPortFinishInStorage(window->port);
#endif
	_HIDestroyEventTarget(window->target);
	window->magic = 0;
	_RecordDisposePtr(window);
}

// Where the content starts in the window of the window system, for a surface on it: a foreign window has its menu bar
// above the content there; the backends place the surfaces of a window with a strip of this framework below it
CGPoint _HIWindowGetSurfaceOrigin(WindowRef window)
{
	return CGPointMake(0, IsValidWindowPtr(window) && window->foreign ? window->stripHeight : 0);
}

// Whether the event is one of the window class that is for the window (its direct object)
static Boolean eventIsForWindow(EventRef event, void* info)
{
	WindowRef window = NULL;

	return GetEventClass(event) == kEventClassWindow
		&& GetEventParameter(event, kEventParamDirectObject, typeWindowRef, NULL, sizeof(window), NULL, &window) == noErr
		&& window == info;
}

// Whether the event is a queued request to update the window. CheckUpdate takes that request out of the Carbon event queue when it
// turns it into a classic update event; making the entire update region valid does the same.
static Boolean updateEventIsForWindow(EventRef event, void* info)
{
	UInt32 kind = GetEventKind(event);

	return (kind == kEventWindowPaint || kind == kEventWindowUpdate) && eventIsForWindow(event, info);
}

static void cancelWindowUpdate(WindowRef window)
{
	window->updatePending = false;
	_HIFlushEventsMatching(GetMainEventQueue(), updateEventIsForWindow, window, NULL);
}

#ifndef __LP64__
// A window with a picture of its own (SetWindowPic) is drawn by the Window Manager: the update region is erased and the picture
// drawn into it, and no update event is generated for the program (Inside Macintosh: Toolbox Essentials, Window Manager)
static void drawWindowPicture(WindowRef window)
{
	PicHandle pic = (PicHandle) classicFields(window)->windowPic;
	GrafPtr saved;
	RgnHandle clip = NewRgn(), update = NewRgn();
	Point origin = portOrigin(window);

	GetPort(&saved);
	SetPortWindowPort(window);
	GetClip(clip);
	CopyRgn(window->updateRegion, update);
	OffsetRgn(update, origin.h, origin.v);
	SetClip(update);
	EraseRgn(update);
	DisposeRgn(update);
	if (pic && *pic)
	{
		Rect frame = (*pic)->picFrame;

		DrawPicture(pic, &frame);
	}
	SetClip(clip);
	DisposeRgn(clip);
	SetPort(saved);
	DrawControls(window);
	SetEmptyRgn(window->updateRegion);
}

Boolean _HIWindowHasPicture(WindowRef window)
{
	return IsValidWindowPtr(window) && window->port && classicFields(window)->windowPic;
}
#else
Boolean _HIWindowHasPicture(WindowRef window)
{
	return false;
}
#endif

#ifndef __LP64__
// The picture of the window (SetWindowPic) goes with it, as data; a picture that is a resource stays with the program, which releases
// it (Inside Macintosh: Toolbox Essentials, Window Manager, SetWindowPic)
static void releaseWindowPic(struct ClassicWindowFields* fields)
{
	Handle pic = fields->windowPic;

	fields->windowPic = NULL;
	if (pic && HomeResFile(pic) == -1)
		KillPicture((PicHandle) pic);
}
#endif

static void destroyWindow(WindowRef window)
{
	if (g_displayCover == window)
		g_displayCover = NULL;
	// The definition function frees what it keeps for the window (wDispose), while the window is still whole
	if (window->defProc)
		window->defProc(window->defVariation, window, kHIClassicWindowMsgDispose, 0);
#if !__LP64__
	disposeWindowExtras(window);
#endif
	_HIControlsWindowDisposing(window);
#ifndef __LP64__
	_HIForgetMouseRegions(window);
	_HIHelpForget(window);
#endif
	detachAttached(window);
	freeProxy(window);
	pthread_mutex_lock(&g_lock);
	unlinkWindow(window);
	pthread_mutex_unlock(&g_lock);

	// The events posted for the window that nobody has taken yet (the one that asks it to paint, ...) go with it: they hold the
	// window's address, which the next window can be given, and would be delivered to that one
	_HIFlushEventsMatching(GetMainEventQueue(), eventIsForWindow, window, NULL);

	if (g_activeWindow == window)
		g_activeWindow = NULL;
	if (g_stripMainChosen == window)
		g_stripMainChosen = NULL;
	if (g_userFocusWindow == window)
		g_userFocusWindow = NULL;
	if (g_mouseGrab == window)
		g_mouseGrab = NULL;
	if (g_appModalWindow == window)
		g_appModalWindow = NULL;

	if (window->cgsWindow)
	{
		// What was attached to the window is shown again before the window system forgets the window
		if (!window->screen && window->visible)
		{
			window->visible = false;
			CGSOrderWindow(connection(), window->cgsWindow, kCGSOrderOut, 0);
			windowLeftScreen(window);
		}
		CGSReleaseWindow(connection(), window->cgsWindow);
	}

	while (window->properties)
	{
		struct WindowProperty* property = window->properties;

		window->properties = property->next;
		free(property);
	}
	if (window->title)
		CFRelease(window->title);
	if (window->alternateTitle)
		CFRelease(window->alternateTitle);
	clearGroupOwners(window);
	if (window->group)
		ReleaseWindowGroup(window->group);
#if !__LP64__
	// Windows that were hidden with this one as their group's owner come back
	updateGroupVisibility(&g_rootGroup);
#endif
	if (window->updateRegion)
		DisposeRgn(window->updateRegion);
	if (window->updateSavedVisible)
		DisposeRgn(window->updateSavedVisible);
	if (window->backing)
		CGContextRelease(window->backing);
#ifndef __LP64__
	_QDPaletteWindowDisposed(window);
	if (window->port)
	{
		struct ClassicWindowFields* fields = classicFields(window);

		if (fields->strucRgn)
			DisposeRgn(fields->strucRgn);
		if (fields->contRgn)
			DisposeRgn(fields->contRgn);
		if (fields->titleHandle)
			_RecordDisposeMMHandle(fields->titleHandle);
		releaseWindowPic(fields);
		_QDPortFinishInStorage(window->port);
	}
#endif
	_HIDestroyEventTarget(window->target);
	window->magic = 0;
	_RecordDisposePtr(window);
	_HIMenuStripsChanged();
}

void DisposeWindow(WindowRef window)
{
	// (a foreign window belongs to its maker)
	if (!IsValidWindowPtr(window) || window->foreign)
		return;
	int count = atomic_load(&window->retainCount);
	do
	{
		if (count <= 0)
			return;
	} while (!atomic_compare_exchange_weak(&window->retainCount, &count, count - 1));
	if (count != 1)
		return;

	HideWindow(window);

	// QUIRK: disposing of a window sends it kEventWindowClosed. Not documented for DisposeWindow(). Evidence:
	// black-box observation on macOS 26.7.3 x86_64 (tier 2, probe-windows64.c); Mojave not observed.
	// Test: test_quirk_activation_events (the dispose check) in tests/src/carbon_windows.c
	sendWindowEvent(window, kEventWindowClosed);

	// With the window gone the one behind it is the active one
	bool wasActive = window == g_activeWindow;

	destroyWindow(window);
	if (wasActive)
	{
		WindowRef next = frontActivatable();
		if (next)
			activateWindow(next);
	}
}

OSStatus ReleaseWindow(WindowRef window)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	DisposeWindow(window);
	return noErr;
}

Boolean IsValidWindowPtr(WindowRef window)
{
	if (!window)
		return false;

	pthread_mutex_lock(&g_lock);
	bool live = isLive(window);
	pthread_mutex_unlock(&g_lock);
	return live;
}

#pragma mark Showing and order

// A window of the classic screen is painted again where it is (with what is behind and in front of it) whenever it is shown,
// hidden or restacked
static void repaintOnScreen(WindowRef window)
{
	if (!window->screen)
		return;

	Rect structure = structureOf(window);

	_HIClassicScreenInvalidate(&structure);
}

// What of each window of the classic screen is visible, to find what a change of the windows uncovers. The Window Manager of the
// classic Mac OS adds the part of a window's content that a change uncovers to the window's update region, so that the program
// gets an update event for it (Inside Macintosh volume I, Window Manager: SendBehind, HideWindow, MoveWindow, PaintOne and
// CalcVisBehind; Macintosh Toolbox Essentials, "Updating the Content Region"). The parts are in the window's local coordinates:
// a window that moves keeps what is drawn in its port.
struct ScreenVisibility
{
	ItemCount count;
	struct
	{
		WindowRef window;
		RgnHandle visible;
	} windows[];
};

#ifndef __LP64__
// (QDDrawing.c) whether the window ports of the program have the screen's memory as their portBits with windows of the window system
extern Boolean _QDWindowPortsShareScreen(void);
extern Boolean _QDWindowPortsComposeOnScreen(void);
extern Boolean _QDIsClassicEnvironment(void);
#endif

// Whether the window shares the screen's memory with the program's other windows: a window of the classic screen, or a window of the
// window system of a classic program whose window ports' portBits is the screen (_QDSetPortBitsAreScreen). As on a Mac, its port's visible
// region is the content less the windows in front of it, what those cover is drawn again when they move or go away (an update), and
// what the program writes into the screen's memory there is not its own (Inside Macintosh volume I and Macintosh Toolbox Essentials,
// Window Manager, CalcVis and "How a Window Is Drawn").
static bool sharesScreen(WindowRef window)
{
#ifndef __LP64__
	return window->screen || _QDWindowPortsShareScreen();
#else
	return window->screen;
#endif
}

// The visible part of the content of each window that shares the screen (sharesScreen), or NULL when none does (lock held)
static struct ScreenVisibility* screenVisibilityLocked(void)
{
	ItemCount count = 0;

#ifndef __LP64__
	if (!_HIClassicScreenOn() && !_QDWindowPortsShareScreen())
		return NULL;
#else
	if (!_HIClassicScreenOn())
		return NULL;
#endif
	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
		count++;

	struct ScreenVisibility* v = calloc(1, sizeof(*v) + count * sizeof(v->windows[0]));
	RgnHandle above = NewRgn(), one = NewRgn(), gray = NewRgn();

	// A window is seen only on the desktop, the gray region: the screen less the menu bar (Macintosh Toolbox Essentials, Window
	// Manager, "Windows on the Desktop")
#ifndef __LP64__
	if (gray)
		CopyRgn(GetGrayRgn(), gray);
#else
	if (gray)
	{
		DisposeRgn(gray);
		gray = NULL;
	}
#endif

	if (!v || !above || !one)
	{
		free(v);
		if (above)
			DisposeRgn(above);
		if (one)
			DisposeRgn(one);
		if (gray)
			DisposeRgn(gray);
		return NULL;
	}
	// from the front: each window's content less the structures of the windows in front of it
	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
	{
		if (!sharesScreen(w) || !w->visible || w->collapsed || w->appHidden)
			continue;

		RgnHandle visible = NewRgn();
		Rect structure = hostStructureOf(w);

		if (!visible)
			break;
		RectRgn(visible, &w->content);
		DiffRgn(visible, above, visible);
#ifndef __LP64__
		if (w->screen)
		{
			struct HIClassicFrame frame = classicFrameOf(w);

			_HIClassicFrameClipContent(&frame, &w->content, visible);
		}
#endif
		// (a window of the window system is not limited to the classic desktop)
		if (gray && w->screen)
			SectRgn(visible, gray, visible);
		OffsetRgn(visible, (short) -w->content.left, (short) -w->content.top);
		v->windows[v->count].window = w;
		v->windows[v->count].visible = visible;
		v->count++;
		RectRgn(one, &structure);
		UnionRgn(above, one, above);
	}
	DisposeRgn(above);
	DisposeRgn(one);
	if (gray)
		DisposeRgn(gray);
	return v;
}

static struct ScreenVisibility* screenVisibility(void)
{
	pthread_mutex_lock(&g_lock);
	struct ScreenVisibility* v = screenVisibilityLocked();
	pthread_mutex_unlock(&g_lock);
	return v;
}

static void freeScreenVisibility(struct ScreenVisibility* v)
{
	if (!v)
		return;
	for (ItemCount i = 0; i < v->count; i++)
		DisposeRgn(v->windows[i].visible);
	free(v);
}

// The visible region of each window's port on the classic screen (Inside Macintosh volume I and Macintosh Toolbox Essentials,
// Window Manager, CalcVis: the content less the windows in front of it; and only where the desktop is): what QuickDraw draws in
// the port is clipped to it. A window that is not in the list (hidden) gets an empty one.
static void setScreenVisRgns(const struct ScreenVisibility* v)
{
#ifndef __LP64__
	if (!v)
		return;
	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
	{
		if (!sharesScreen(w) || !w->port)
			continue;

		RgnHandle vis = NewRgn();
		Rect portRect;

		if (!vis)
			break;
		for (ItemCount i = 0; i < v->count; i++)
		{
			if (v->windows[i].window == w)
			{
				CopyRgn(v->windows[i].visible, vis);
				break;
			}
		}
		GetPortBounds(w->port, &portRect);
		OffsetRgn(vis, portRect.left, portRect.top);
		SetPortVisibleRegion(w->port, vis);
		DisposeRgn(vis);
	}
	pthread_mutex_unlock(&g_lock);
#else
	(void) v;
#endif
}

// After a change of what the windows show: the window ports of the classic launcher are the screen's memory (QDDrawing.c, "what the windows
// show, in the screen's memory"), so the memory has what is on the screen now, also the background of a window that nobody drew in yet.
// What the program writes there next replaces it, whatever value it writes.
static void composeOnScreen(void)
{
#ifndef __LP64__
	_QDWindowPortsComposeOnScreen();
#endif
}

// After a change of the windows of the classic screen: each window that was visible before gets the part of its content that it
// uncovered in its update region. A window that was not visible before (one that is shown) is all to be drawn already.
static void screenUncovered(struct ScreenVisibility* before)
{
	composeOnScreen();
	if (!before)
		return;

	struct ScreenVisibility* after = screenVisibility();

	setScreenVisRgns(after);
	for (ItemCount i = 0; after && i < after->count; i++)
	{
		for (ItemCount j = 0; j < before->count; j++)
		{
			if (before->windows[j].window != after->windows[i].window)
				continue;

			RgnHandle uncovered = NewRgn();

			if (uncovered)
			{
				DiffRgn(after->windows[i].visible, before->windows[j].visible, uncovered);
#ifndef __LP64__
				if (!EmptyRgn(uncovered) && IsValidWindowPtr(after->windows[i].window))
					invalidateContent(after->windows[i].window, uncovered);
#endif
				DisposeRgn(uncovered);
			}
			break;
		}
	}
	freeScreenVisibility(after);
	freeScreenVisibility(before);
}

// Whether the program has a window on the screen that covers the displays
static bool displayIsCovered(void)
{
	return g_displayCover && g_displayCover->visible && !g_displayCover->appHidden && !g_displayCover->screen;
}

// Whether the window list has the window behind the one that covers the displays
static bool isBehindDisplayCover(WindowRef window)
{
	bool behind = false;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w && w != window && !behind; w = w->next)
		behind = w == g_displayCover;
	pthread_mutex_unlock(&g_lock);
	return behind;
}

// Whether the window that covers the displays hides this one (_HIWindowSetCoversDisplays)
static bool isUnderDisplayCover(WindowRef window)
{
	if (!displayIsCovered() || window == g_displayCover || window->screen || window->kind == dialogKind)
		return false;
	// a floating window stays in front of every document window: the cover hides those that were shown before it
	if (layerOf(window) == 1 && window->shownSeq != 0 && window->shownSeq <= g_coverSetAt)
		return true;
	return layerOf(window) < 2 && isBehindDisplayCover(window);
}

// Shows, hides or raises the window system's window, or paints the window of the classic screen again
// The window that owns the window, for a window system that cannot place a window itself but can attach it to another one
// (see _CGSWindowSetOwner), NULL for none.
//  - A classic program keeps its windows together: all of them belong to the first one that was shown, which is the anchor
//    (the classic Window Manager gives a program one window layer, whose windows come to the front together), or to a later one
//    that the first one can be attached to and that cannot be attached to it (see attachToOwner).
//  - A floating or utility window belongs to the frontmost document window, in a classic program too: it is in front of the
//    document windows, so none of them can belong to it.
static WindowRef ownerOfWindow(WindowRef window)
{
	if (window->screen || window == g_displayCover)
		return NULL;
	if (window->sheetParent)
		return window->sheetParent;
	if (window->drawerParent && window->drawerState != 0 && window->drawerState != kWindowDrawerClosed)
		return window->drawerParent;
	// what is in front of the window that covers the displays stays in front of it
	if (displayIsCovered())
		return g_displayCover;
	if (window->classic && !isFloating(window))
		return g_classicAnchor != NULL && g_classicAnchor != window && g_classicAnchor->visible ? g_classicAnchor : NULL;
	if (!isFloating(window))
		return NULL;

	WindowRef owner = NULL;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w && !owner; w = w->next)
	{
		if (w != window && w->visible && !w->collapsed && !w->screen && w->cgsWindow && !isFloating(w) &&
			layerOfClass(w->windowClass) == 0)
			owner = w;
	}
	pthread_mutex_unlock(&g_lock);
	return owner;
}

// Whether the window has to take the place of the anchor of a classic program: it cannot be attached to the anchor, but the anchor can be
// attached to it.
static bool takesPlaceOfAnchor(WindowRef window)
{
	return window->classic && !isFloating(window) && g_classicAnchor && g_classicAnchor->visible && window != g_classicAnchor && window != g_displayCover &&
		!displayIsCovered() && !g_classicAnchor->covered && !_CGSWindowCanAttach(connection(), window->cgsWindow, g_classicAnchor->cgsWindow) &&
		_CGSWindowCanAttach(connection(), g_classicAnchor->cgsWindow, window->cgsWindow);
}

// Tells the window system which window owns the window, before the window is shown. Returns the anchor of a classic program that this
// window takes the place of, or NULL: the caller passes it to followNewAnchor() when this window is shown.
static WindowRef attachToOwner(WindowRef window)
{
	WindowRef before = NULL;

	if (window->classic && !isFloating(window) && (g_classicAnchor == NULL || !g_classicAnchor->visible))
		g_classicAnchor = window;
	else if (takesPlaceOfAnchor(window))
	{
		before = g_classicAnchor;
		g_classicAnchor = window;
	}
	if (window->shownSeq == 0)
		window->shownSeq = ++g_shownCounter;
	window->ownerWindow = ownerOfWindow(window);
	_CGSWindowSetOwner(connection(), window->cgsWindow, window->ownerWindow ? window->ownerWindow->cgsWindow : 0);
	return before;
}

static void orderWindowSystem(WindowRef window, CGSWindowOrderingMode mode);

// The window that was the anchor, and the windows that belonged to it, are shown again, attached to the new anchor. They keep their places
// in the order of the windows: the list starts at the front, and each one goes behind the one in front of it.
static void followNewAnchor(WindowRef before)
{
	WindowRef again[64];
	int count = 0;

	if (before == NULL)
		return;
	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w && count < 64; w = w->next)
	{
		if ((w == before || w->ownerWindow == before) && w != g_classicAnchor && w->visible && !w->collapsed && !w->appHidden && !w->covered &&
			!w->screen && w->cgsWindow)
			again[count++] = w;
	}
	pthread_mutex_unlock(&g_lock);
	for (int i = 0; i < count; i++)
		orderOnScreen(again[i]);
}

// A floating window that was shown before any document window had no owner to be attached to: it is shown again, attached to
// the document window that now is on the screen.
static void ownWaitingFloatingWindows(WindowRef document)
{
	WindowRef waiting[16];
	int count = 0;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w && count < 16; w = w->next)
	{
		if (w != document && w->visible && !w->collapsed && !w->screen && w->cgsWindow && !w->classic && isFloating(w) &&
			w->ownerWindow == NULL)
			waiting[count++] = w;
	}
	pthread_mutex_unlock(&g_lock);
	for (int i = 0; i < count; i++)
		orderWindowSystem(waiting[i], kCGSOrderAbove);
}

// The floating windows are in front of all documents (Window Manager Reference, kFloatingWindowClass). The window system keeps them in
// front of the window that they belong to, so they go over to the document that was just shown in front of the others.
static void floatingWindowsFollow(WindowRef document)
{
	WindowRef floating[16];
	int count = 0;

	if (document->screen || isFloating(document) || layerOfClass(document->windowClass) != 0)
		return;
	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w && count < 16; w = w->next)
	{
		if (w->visible && !w->collapsed && !w->appHidden && !w->covered && !w->screen && w->cgsWindow && isFloating(w) &&
			w->ownerWindow != document)
			floating[count++] = w;
	}
	pthread_mutex_unlock(&g_lock);
	// the one at the back first, so that they stay in their order
	while (count-- > 0)
	{
		if (ownerOfWindow(floating[count]) == document)
			orderWindowSystem(floating[count], kCGSOrderAbove);
	}
}

// A window the window system had other windows attached to is gone from the screen: they lose the attachment and are shown
// again, attached to a new owner (the next window of the program for a classic one, which becomes its anchor).
static void windowLeftScreen(WindowRef gone)
{
	WindowRef again[64];
	int count = 0;

	if (gone == g_classicAnchor)
	{
		WindowRef anchor = NULL;

		pthread_mutex_lock(&g_lock);
		for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
		{
			if (w != gone && w->classic && w->visible && !w->covered && !w->screen && w->cgsWindow && (!anchor || w->shownSeq < anchor->shownSeq))
				anchor = w;
		}
		pthread_mutex_unlock(&g_lock);
		g_classicAnchor = anchor;
		if (anchor)
			again[count++] = anchor;
	}
	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w && count < 64; w = w->next)
	{
		if (w != gone && w->ownerWindow == gone && w->visible && !w->covered && !w->screen && w->cgsWindow &&
			(w != g_classicAnchor || gone == g_displayCover))
			again[count++] = w;
	}
	pthread_mutex_unlock(&g_lock);
	for (int i = 0; i < count; i++)
	{
		// A window whose owner was the one that left has lost its role with it: showing it names the new owner
		again[i]->ownerWindow = NULL;
		orderWindowSystem(again[i], kCGSOrderAbove);
	}
}

// Takes a window that is under the one that covers the displays off the host's screen, and says so. Nothing of it can be seen, and
// the host, where the cover is as large as the program made it, would show it beside the cover or move it.
static bool keepCovered(WindowRef window)
{
	if (!isUnderDisplayCover(window))
	{
		window->covered = false;
		return false;
	}
	if (!window->covered)
	{
		window->covered = true;
		window->ownerWindow = NULL;
		CGSOrderWindow(connection(), window->cgsWindow, kCGSOrderOut, 0);
		windowLeftScreen(window);
	}
	return true;
}

// The window that covers the displays was shown, hidden or restacked
static void displayCoverChanged(void)
{
	WindowRef windows[128];
	int count = 0;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w && count < 128; w = w->next)
	{
		if (w != g_displayCover && w->visible && !w->collapsed && !w->appHidden && !w->screen && w->cgsWindow)
			windows[count++] = w;
	}
	pthread_mutex_unlock(&g_lock);
	for (int i = 0; i < count; i++)
	{
		if (windows[i]->covered || isUnderDisplayCover(windows[i]) || ownerOfWindow(windows[i]) != windows[i]->ownerWindow)
			orderOnScreen(windows[i]);
	}
}

// For DrawSprocket: the window stands for one that covers all the displays, as an active context does (Apple Game Sprockets Guide, "About
// DrawSprocket" and "Play State": the desktop and everything on it is hidden). It is the guide's blanking window and has its place in the
// order of the windows like any other: the windows behind it are not on the host's screen, and a window that the program opens or brings
// to the front afterwards is shown over it (Technical Q&A OGL02: create a window on top of the blanking window to draw in). Floating
// windows that were shown before it stay hidden; a window of the Dialog Manager or of a modal or alert class is in front of it. NULL for
// none.
void _HIWindowSetCoversDisplays(WindowRef window)
{
	if (window && !IsValidWindowPtr(window))
		return;
	g_displayCover = window;
	g_coverSetAt = g_shownCounter;
	displayCoverChanged();
}

static void orderWindowSystem(WindowRef window, CGSWindowOrderingMode mode)
{
	WindowRef before = NULL;
#if !__LP64__
	if (window->groupHidden && mode != kCGSOrderOut)
		return;
#endif

	windowsShownChanged();
	if (window->screen)
	{
		repaintOnScreen(window);
		return;
	}
	if (mode != kCGSOrderOut)
	{
		if (keepCovered(window))
			return;
		before = attachToOwner(window);
	}
	window->covered = false;
	CGSOrderWindow(connection(), window->cgsWindow, mode, 0);
	followNewAnchor(before);
	if (mode == kCGSOrderOut)
		windowLeftScreen(window);
	if (window == g_displayCover)
		displayCoverChanged();
	else if (!window->classic && !isFloating(window) && layerOfClass(window->windowClass) == 0)
		ownWaitingFloatingWindows(window);
}

// The window of the application that is directly in front of this one in the window list and on the screen, or NULL
// when there is none (the window is the frontmost one that is shown)
static WindowRef onScreenWindowInFront(WindowRef window)
{
	WindowRef front = NULL;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w && w != window; w = w->next)
	{
		if (w->visible && !w->collapsed && !w->appHidden)
			front = w;
	}
	pthread_mutex_unlock(&g_lock);
	return front;
}

// Puts the window of the window system where the window list has it: behind the window of the application that is in
// front of it and on the screen, and on top of all the windows when it is in front of them. A window system that cannot
// order a window relative to another one (xdg-shell) just shows the window on top.
static void orderOnScreen(WindowRef window)
{
	WindowRef front;
#if !__LP64__
	if (window->groupHidden)
		return;
#endif

	if (window->screen)
	{
		repaintOnScreen(window);
		return;
	}
	if (keepCovered(window))
		return;
	WindowRef before = attachToOwner(window);
	front = onScreenWindowInFront(window);
	if (front == NULL || CGSOrderWindow(connection(), window->cgsWindow, kCGSOrderBelow, front->cgsWindow) != kCGErrorSuccess)
		CGSOrderWindow(connection(), window->cgsWindow, kCGSOrderAbove, 0);
	followNewAnchor(before);
	if (window == g_displayCover)
		displayCoverChanged();
	if (!window->classic && !isFloating(window) && layerOfClass(window->windowClass) == 0)
		ownWaitingFloatingWindows(window);
}

#ifndef __LP64__
// A window that the classic Window Manager shows gets its regions from its port's rectangle, and only then: "Calculating Regions" in Inside
// Macintosh: Macintosh Toolbox Essentials (Window Manager, "Handling Requests to a Window Definition Function") says that the structure and
// content regions are based on the rectangle of the port and that they are asked for only if the window is visible. A program may
// therefore write portRect in the record of a window it has hidden, and the window has that size when it is shown.
static void takePortSize(WindowRef window)
{
	Rect port, content = window->content;

	if (!window->port || !_QDIsClassicEnvironment())
		return;
	GetPortBounds(window->port, &port);
	if (EmptyRect(&port) || (port.right - port.left == content.right - content.left && port.bottom - port.top == content.bottom - content.top))
		return;
	content.right = (short) (content.left + (port.right - port.left));
	content.bottom = (short) (content.top + (port.bottom - port.top));
	applyBounds(window, &content, 0);
}
#endif

// Whether a foreign window is on screen. Its maker orders it in and out as it likes, so the window system is asked.
static Boolean isForeignWindowOnScreen(WindowRef window)
{
	const void* number = (const void*) (uintptr_t) window->cgsWindow;
	CFArrayRef numbers = CFArrayCreate(NULL, &number, 1, NULL);
	CFArrayRef descriptions = CGWindowListCreateDescriptionFromArray(numbers);
	Boolean onScreen = false;

	if (descriptions && CFArrayGetCount(descriptions) == 1)
	{
		CFBooleanRef value = CFDictionaryGetValue(CFArrayGetValueAtIndex(descriptions, 0), kCGWindowIsOnscreen);

		onScreen = value && CFBooleanGetValue(value);
	}
	if (descriptions)
		CFRelease(descriptions);
	CFRelease(numbers);
	return onScreen;
}

void ShowWindow(WindowRef window)
{
	if (!IsValidWindowPtr(window))
		return;
	if (window->foreign)
	{
		if (!isForeignWindowOnScreen(window))
			CGSOrderWindow(connection(), window->cgsWindow, kCGSOrderAbove, 0);
		return;
	}
	if (window->visible)
		return;

	sendWindowEvent(window, kEventWindowShowing);
#ifndef __LP64__
	takePortSize(window);
#endif

	takeScreenWrites();
	struct ScreenVisibility* before = sharesScreen(window) ? screenVisibility() : NULL;

	window->visible = true;
	syncRecord(window);
	// A window that becomes the active one (see the end) and so the main window gets the strip before it is on the screen, so that
	// it appears with its frame as it stays (the window system's first frame of it is not one without the strip)
	if (_HIMenuStripsMainWindowOnly() && canActivate(window) && (!g_activeWindow || frontActivatable() == window))
		mainWindowChosen(window);
	orderOnScreen(window);
	floatingWindowsFollow(window);
	// On the classic screen the port of the window that is shown gets its visible region, and the windows behind it lose what it
	// covers (Inside Macintosh volume I, Window Manager: ShowWindow recalculates the visible regions of the window and of those
	// behind it, as CalcVisBehind does). A window that NewWindow puts behind the others is placed while it is still hidden, which
	// gives it an empty visible region until it is shown.
	screenUncovered(before);
#ifndef __LP64__
	paintDefinitionFrame(window);
#endif
	paintContentBackground(window, (CGRect) { CGPointZero, contentSize(window) });

	// Everything in it is to be drawn
	Rect all = { 0, 0, window->content.bottom - window->content.top, window->content.right - window->content.left };
	RgnHandle rect = NewRgn();

	RectRgn(rect, &all);
	UnionRgn(window->updateRegion, rect, window->updateRegion);
	DisposeRgn(rect);
#ifndef __LP64__
	// QUIRK: a window that is shown in the 32-bit API is asked to paint with kEventWindowPaint, which the
	// default handling answers with kEventWindowDrawContent; no kEventWindowUpdate comes (that is for the
	// invalidation of a shown window). Not documented. Evidence: black-box observation on Mojave 10.14.4 i386
	// (tier 2, mj.c).
	// Test: test_quirk_window_events_32bit in tests/src/carbon_windows.c
	if (window->attributes & kWindowNoUpdatesAttribute)
		scheduleUpdate(window);
	else if (!window->updatePending)
	{
		window->updatePending = true;
		postWindowEvent(window, kEventWindowPaint);
	}
#else
	scheduleUpdate(window);
#endif
	_HIMenuStripsChanged();
	sendWindowEvent(window, kEventWindowShown);

	// A window that is shown in front of the others is highlighted and activated, and the one that was active is deactivated
	// (Window Manager Reference, ShowWindow: the frontmost window that becomes visible is activated, one that is not frontmost
	// is not). With no active window the window that appears is it.
	if (!g_activeWindow || frontActivatable() == window)
	{
		activateWindow(window);
		requestKeyboardFocus(window);
	}
}

void HideWindow(WindowRef window)
{
	if (!IsValidWindowPtr(window))
		return;
	if (window->foreign)
	{
		CGSOrderWindow(connection(), window->cgsWindow, kCGSOrderOut, 0);
		return;
	}
	if (!window->visible)
		return;

	sendWindowEvent(window, kEventWindowHiding);

	takeScreenWrites();
	struct ScreenVisibility* before = sharesScreen(window) ? screenVisibility() : NULL;

	window->visible = false;
	syncRecord(window);
	// Only visible windows get update events (Inside Macintosh volume I, Window Manager, CheckUpdate): one that is still queued is
	// taken back. ShowWindow asks for the whole content to be drawn.
	if (window->updatePending)
		cancelWindowUpdate(window);
	orderWindowSystem(window, kCGSOrderOut);
	screenUncovered(before);
	_HIMenuStripsChanged();
	sendWindowEvent(window, kEventWindowHidden);

	if (window == g_activeWindow)
	{
		g_activeWindow = NULL;
		setActive(window, false);

		WindowRef next = frontActivatable();
		if (next)
			activateWindow(next);
	}
}

void ShowHide(WindowRef window, Boolean showFlag)
{
	if (showFlag)
		ShowWindow(window);
	else
		HideWindow(window);
}

Boolean IsWindowVisible(WindowRef window)
{
	if (!IsValidWindowPtr(window))
		return false;
	return window->foreign ? isForeignWindowOnScreen(window) : window->visible;
}

void SelectWindow(WindowRef window)
{
	if (!IsValidWindowPtr(window))
		return;
	if (window->foreign)
	{
		if (isForeignWindowOnScreen(window))
			CGSOrderWindow(connection(), window->cgsWindow, kCGSOrderAbove, 0);
		return;
	}

	takeScreenWrites();
	pthread_mutex_lock(&g_lock);
	struct ScreenVisibility* before = screenVisibilityLocked();
	unlinkWindow(window);
	linkWindowInFront(window);
	pthread_mutex_unlock(&g_lock);

	if (window->visible)
		orderWindowSystem(window, kCGSOrderAbove);
	screenUncovered(before);

	// A window with a sheet is selected together with it, and the sheet is the one that gets active
	WindowRef sheet = sheetOf(window);

	if (sheet && sheet->visible)
		SelectWindow(sheet);
	else
	{
		activateWindow(window);
		requestKeyboardFocus(window);
	}
}

// The window of the application that is behind this one and on the screen, or NULL
static WindowRef onScreenWindowBehind(WindowRef window)
{
	WindowRef behind = NULL;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = window->next; w; w = w->next)
	{
		if (w->visible && !w->collapsed && !w->appHidden && !w->covered && !w->screen)
		{
			behind = w;
			break;
		}
	}
	pthread_mutex_unlock(&g_lock);
	return behind;
}

// Brings the window of the window system to its place in the list without asking for the input focus. A plain raise
// makes a window manager that focuses a raised window report the window as activated, later, when the program may have
// done more; ordering above the next window of the program moves no focus.
static void orderWindowWithoutActivating(WindowRef window)
{
	WindowRef behind;

	windowsShownChanged();
	if (window->screen || onScreenWindowInFront(window) || !(behind = onScreenWindowBehind(window)))
	{
		orderOnScreen(window);
		return;
	}
	if (keepCovered(window))
		return;
	WindowRef before = attachToOwner(window);
	if (CGSOrderWindow(connection(), window->cgsWindow, kCGSOrderAbove, behind->cgsWindow) != kCGErrorSuccess)
		CGSOrderWindow(connection(), window->cgsWindow, kCGSOrderAbove, 0);
	followNewAnchor(before);
	if (!window->classic && !isFloating(window) && layerOfClass(window->windowClass) == 0)
		ownWaitingFloatingWindows(window);
}

// Moves the window to the front without highlighting or activating it (Window Manager Reference, BringToFront)
void BringToFront(WindowRef window)
{
	if (!IsValidWindowPtr(window))
		return;
#if !__LP64__
	if (bringGroupWindowsToFront(window))
		return;
#endif

	takeScreenWrites();
	pthread_mutex_lock(&g_lock);
	struct ScreenVisibility* before = screenVisibilityLocked();
	unlinkWindow(window);
	linkWindowInFront(window);
	pthread_mutex_unlock(&g_lock);
	if (window->visible)
		orderWindowWithoutActivating(window);
	screenUncovered(before);
}

void SendBehind(WindowRef window, WindowRef behindWindow)
{
	if (!IsValidWindowPtr(window))
		return;

	takeScreenWrites();
	pthread_mutex_lock(&g_lock);
	struct ScreenVisibility* before = screenVisibilityLocked();
	unlinkWindow(window);
	struct OpaqueWindowPtr** p = &g_windows;
	if (behindWindow)
	{
		while (*p && *p != behindWindow)
			p = &(*p)->next;
		if (*p)
			p = &(*p)->next;
	}
	else
	{
		while (*p)
			p = &(*p)->next;
	}
	window->next = *p;
	*p = window;
	syncListLocked();
	pthread_mutex_unlock(&g_lock);
	// A window that is on the screen is put in its new place there too
	if (window->visible && !window->collapsed && !window->appHidden)
		orderOnScreen(window);
	screenUncovered(before);
	// The active window that is sent behind another one is no longer the active one: the new front window is (Inside Macintosh
	// volume I and Macintosh Toolbox Essentials, SendBehind: the window is unhighlighted, the window that comes to the front is
	// highlighted, and the activate events are posted)
	if (window == g_activeWindow)
	{
		WindowRef front = frontActivatable();

		if (front && front != window)
			activateWindow(front);
	}
}

// The user focus is the window that gets the keys and the commands: the one SetUserFocusWindow named, if it is
// still a window, and otherwise the active window
OSStatus SetUserFocusWindow(WindowRef inWindow)
{
	if (inWindow == kUserFocusAuto)
	{
		g_userFocusWindow = NULL;
		return noErr;
	}
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	g_userFocusWindow = inWindow;
	return noErr;
}

WindowRef GetUserFocusWindow(void)
{
	if (g_userFocusWindow && IsValidWindowPtr(g_userFocusWindow))
		return g_userFocusWindow;
	return g_activeWindow;
}

EventTargetRef GetUserFocusEventTarget(void)
{
	WindowRef focus = GetUserFocusWindow();

	return focus ? focus->target : _HIApplicationEventTarget();
}

WindowRef FrontWindow(void)
{
	WindowRef found = NULL;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
	{
		if (w->visible && !w->collapsed)
		{
			found = w;
			break;
		}
	}
	pthread_mutex_unlock(&g_lock);
	return found;
}

WindowRef FrontNonFloatingWindow(void)
{
	return frontActivatable();
}

WindowRef ActiveNonFloatingWindow(void)
{
	return g_activeWindow && !isFloating(g_activeWindow) ? g_activeWindow : NULL;
}

// The next window of the window list (Inside Macintosh volume I, Window Manager, "Window Records": nextWindow).
// QUIRK: a hidden window is given like a visible one. The documentation of GetNextWindow does not say whether it is.
// Evidence: black-box observation on Mac OS X 10.14.4, i386 (tier 2).
// Test: test_show_window_activates in tests/src/carbon_windows.c
WindowRef GetNextWindow(WindowRef window)
{
	pthread_mutex_lock(&g_lock);
	WindowRef next = isLive(window) ? window->next : NULL;
	pthread_mutex_unlock(&g_lock);
	return next;
}

WindowRef GetWindowList(void)
{
	pthread_mutex_lock(&g_lock);
	WindowRef first = g_windows;
	pthread_mutex_unlock(&g_lock);
	return first;
}

WindowRef GetNextWindowOfClass(WindowRef inWindow, WindowClass inWindowClass, Boolean mustBeVisible)
{
	WindowRef next = NULL;

	pthread_mutex_lock(&g_lock);
	if (isLive(inWindow))
	{
		for (next = inWindow->next; next; next = next->next)
		{
			if ((inWindowClass == kAllWindowClasses || next->windowClass == inWindowClass) && (!mustBeVisible || next->visible))
				break;
		}
	}
	pthread_mutex_unlock(&g_lock);
	return next;
}

void GetWTitle(WindowRef window, Str255 title)
{
	title[0] = 0;
	if (IsValidWindowPtr(window) && window->title)
		CFStringGetPascalString(window->title, title, 256, kCFStringEncodingMacRoman);
}

OSStatus BeginAppModalStateForWindow(WindowRef inWindow)
{
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	// QUIRK: an invisible window cannot become application modal: windowWrongStateErr. Not documented.
	// Evidence: black-box observation on Mac OS X 10.14.4 (i386) (tier 2).
	// Test: tests/src/carbon_app_modal.c
	if (!inWindow->visible)
		return windowWrongStateErr;
	if (inWindow->appModal)
		return windowAppModalStateAlreadyExistsErr;
	inWindow->appModal = true;
	g_appModalWindow = inWindow;
	if (!inWindow->active && canActivate(inWindow))
		SelectWindow(inWindow);
	return noErr;
}

// QUIRK: ending the state of a window that is not application modal is not an error (the reference lists
// windowNoAppModalStateErr). Evidence: black-box observation on Mac OS X 10.14.4 (i386) (tier 2).
// Test: tests/src/carbon_app_modal.c
OSStatus EndAppModalStateForWindow(WindowRef inWindow)
{
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	if (inWindow->appModal)
	{
		inWindow->appModal = false;
		if (g_appModalWindow == inWindow)
		{
			// the window that was modal before it, if there is one, is modal again
			g_appModalWindow = NULL;
			for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
			{
				if (w->appModal)
				{
					g_appModalWindow = w;
					break;
				}
			}
		}
	}
	return noErr;
}

OSStatus QuitAppModalLoopForWindow(WindowRef inWindow)
{
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	// Without a loop running there is nothing to quit: the call is no error and does not stay for a loop that starts later
	// (observed on Mac OS X 10.14.4 (i386) (tier 2), tests/src/carbon_window_manager_calls.c)
	if (inWindow->appModalRunning)
	{
		inWindow->appModalQuit = true;
		// wakes the loop of RunAppModalLoopForWindow() out of its wait
		QuitEventLoop(GetCurrentEventLoop());
	}
	return noErr;
}

// Makes the window application modal (unless it is already) and handles the events of the application until
// QuitAppModalLoopForWindow() is called for the window; the state ends with the loop if this call began it.
OSStatus RunAppModalLoopForWindow(WindowRef inWindow)
{
	OSStatus status = BeginAppModalStateForWindow(inWindow);
	bool began = status == noErr;

	if (status != noErr && status != windowAppModalStateAlreadyExistsErr)
		return status;

	inWindow->appModalQuit = false;
	inWindow->appModalRunning = true;
	while (!inWindow->appModalQuit && IsValidWindowPtr(inWindow))
	{
		EventRef event;
		OSStatus received = ReceiveNextEvent(0, NULL, kEventDurationForever, true, &event);

		// QUIRK: quitting the application event loop, or the thread's event loop, does not end a modal loop;
		// only QuitAppModalLoopForWindow() does. The application loop ends afterwards, at its next event. Not
		// documented. Evidence: black-box observation on Mac OS X 10.14.4 (i386) (tier 2).
		// Test: tests/src/carbon_event_loop_quit.c
		if (received == noErr)
		{
			SendEventToEventTarget(event, GetEventDispatcherTarget());
			ReleaseEvent(event);
		}
	}
	// The wake of QuitAppModalLoopForWindow() is spent with this loop: left pending, it would end the loop outside
	_HIClearEventLoopQuit();
	if (IsValidWindowPtr(inWindow))
	{
		inWindow->appModalRunning = false;
		if (began)
			EndAppModalStateForWindow(inWindow);
	}
	return noErr;
}

Boolean IsWindowActive(WindowRef window)
{
#ifndef __LP64__
	// QUIRK: a shown overlay window is active in the 32-bit API, without being the window that is active for the
	// application. Not documented. Evidence: black-box observation on Mojave 10.14.4 i386 (tier 2, mj2.c).
	// Test: test_quirk_overlay_window_active in tests/src/carbon_windows.c
	if (IsValidWindowPtr(window) && window->windowClass == kOverlayWindowClass && window->visible)
		return true;
#endif
	return IsValidWindowPtr(window) && window->active;
}

OSStatus ActivateWindow(WindowRef window, Boolean inActivate)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;

	if (inActivate)
	{
		if (g_activeWindow && g_activeWindow != window && !isFloating(window))
			setActive(g_activeWindow, false);
		if (!isFloating(window))
			g_activeWindow = window;
		setActive(window, true);
		window->hilited = true;
		if (!isFloating(window))
			mainWindowChosen(window);
	}
	else
	{
		if (g_activeWindow == window)
			g_activeWindow = NULL;
		setActive(window, false);
		window->hilited = false;
	}
	return noErr;
}

#pragma mark Collapsing, zooming, hiding and the standard window commands

OSStatus CollapseWindow(WindowRef window, Boolean collapse)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (window->collapsed == (bool) collapse)
		return noErr;

	takeScreenWrites();
	struct ScreenVisibility* before = sharesScreen(window) ? screenVisibility() : NULL;

	window->collapsed = collapse;
#if !__LP64__
	updateGroupVisibility(&g_rootGroup);
#endif
	if (window->visible && !window->appHidden)
		orderWindowSystem(window, collapse ? kCGSOrderOut : kCGSOrderAbove);
	screenUncovered(before);
	if (collapse)
	{
		// The window behind the minimized one becomes the active one
		if (window == g_activeWindow)
		{
			g_activeWindow = NULL;
			setActive(window, false);

			WindowRef next = frontActivatable();
			if (next)
				activateWindow(next);
		}
	}
	else
		SelectWindow(window);
	return noErr;
}

Boolean IsWindowCollapsed(WindowRef window)
{
	return IsValidWindowPtr(window) && window->collapsed;
}

// The windows that Minimize All, the window list and the cycling commands work on: the visible document-like
// windows (those that can be active), front to back, minimized ones included
ItemCount _HICopyWindowList(WindowRef** outWindows)
{
	ItemCount count = 0;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
		count += w->visible && canActivate(w);

	WindowRef* list = malloc((count + 1) * sizeof(WindowRef));
	ItemCount used = 0;

	for (struct OpaqueWindowPtr* w = g_windows; list && w; w = w->next)
	{
		if (w->visible && canActivate(w))
			list[used++] = w;
	}
	pthread_mutex_unlock(&g_lock);
	*outWindows = list;
	return list ? used : 0;
}

OSStatus CollapseAllWindows(Boolean collapse)
{
	WindowRef* list;
	ItemCount count = _HICopyWindowList(&list);

	for (ItemCount i = 0; i < count; i++)
	{
		if (!collapse || (list[i]->attributes & kWindowCollapseBoxAttribute))
			CollapseWindow(list[i], collapse);
	}
	free(list);
	return noErr;
}

// The standard state of a zoomed window: the structure of the window fills the main display less the menu bar,
// inset by 3 points on every side. QUIRK: observed on Mojave 10.14.4 i386 (tier 2, probe-wm.c): the structure of a
// window zoomed out is the rectangle that GetAvailableWindowPositioningBounds() gives (there the Dock took the
// bottom of the screen and the menu bar and the line under it the top), less 3 points on each side, and the
// content is what the frame leaves of it. The Window Manager documents only that the standard state is in the
// window state structure. There is no Dock to leave room for here.
// Test: test_classic_zoom_window in tests/src/classic_window_manager.c
static Rect standardContentOf(WindowRef window)
{
	enum { kZoomInset = 3 };

	if (window->hasStandardState)
		return window->standardState;
	CGRect screen = CGDisplayBounds(CGMainDisplayID());
	Rect frame = frameOfWindow(window);
	short bar = GetMBarHeight();
	short top = (bar ? bar + 1 : 0) + kZoomInset;

	return (Rect) { top + frame.top, (short) screen.origin.x + kZoomInset + frame.left,
		(short) (screen.origin.y + screen.size.height) - kZoomInset - frame.bottom,
		(short) (screen.origin.x + screen.size.width) - kZoomInset - frame.right };
}

// A window system that does not let a program place a window (Wayland) keeps the origin it gave: then the window is
// in the standard state when it has the size of it, after ZoomWindow() asked for it
static bool inStandardState(WindowRef window)
{
	Rect standard = standardContentOf(window);

	if (EqualRect(&window->content, &standard))
		return true;
	return window->zoomedOut && window->content.right - window->content.left == standard.right - standard.left &&
		window->content.bottom - window->content.top == standard.bottom - standard.top;
}

static bool canZoom(WindowRef window)
{
	return window && (window->attributes & (kWindowFullZoomAttribute | kWindowHorizontalZoomAttribute | kWindowVerticalZoomAttribute));
}

// Puts the window in its standard state or in its user state, and tells the program (the zoom of the standard
// window handler and ZoomWindow()). Nothing happens when the window is where it is to go.
static void moveForZoom(WindowRef window, const Rect* bounds, bool standard);

static void zoomWindowTo(WindowRef window, bool standard)
{
	Rect bounds = standard ? standardContentOf(window) : window->userContent;
	Rect before = window->content;

	if (EqualRect(&bounds, &before))
		return;
	// A window that the user moved or resized in the window system goes back there; one that the program put where
	// it is (MoveWindow, SizeWindow) does not: the user state is what the program set (QUIRK: see ZoomWindow)
	if (standard && !inStandardState(window) && !EqualRect(&window->content, &window->appContent))
		window->userContent = window->content;
	moveForZoom(window, &bounds, standard);
}

static void moveForZoom(WindowRef window, const Rect* bounds, bool standard)
{
	Rect before = window->content;

	window->zoomedOut = standard;
	applyBounds(window, bounds, kWindowBoundsChangeZoom);
	// The window system kept the window as it was
	if (EqualRect(&before, &window->content))
		return;
	sendWindowEvent(window, kEventWindowZoomed);
#ifndef __LP64__
	// The whole content is drawn again, also when its size is the same
	RgnHandle all = NewRgn();

	if (all)
	{
		SetRectRgn(all, 0, 0, window->content.right - window->content.left, window->content.bottom - window->content.top);
		invalidateContent(window, all);
		DisposeRgn(all);
	}
#endif
}

// The zoom that the standard window handler does for the command or the zoom box: to the standard state, or back
// to the user state of the window; what the window was before is that user state
static void zoomWindow(WindowRef window)
{
	if (inStandardState(window))
		zoomWindowTo(window, false);
	else
	{
		window->userContent = window->content;
		zoomWindowTo(window, true);
	}
}

static bool canCollapse(WindowRef window)
{
	return window && (window->attributes & kWindowCollapseBoxAttribute) && !window->collapsed;
}

Boolean _HIWindowCommandEnabled(UInt32 command)
{
	WindowRef* list;
	ItemCount count = _HICopyWindowList(&list);
	bool enabled = false;

	switch (command)
	{
		case kHICommandClose:
			enabled = g_activeWindow != NULL;
			break;
		case kHICommandMinimizeWindow:
			enabled = canCollapse(g_activeWindow);
			break;
		case kHICommandZoomWindow:
			enabled = g_activeWindow && (g_activeWindow->attributes & kWindowFullZoomAttribute);
			break;
		case kHICommandMinimizeAll:
			for (ItemCount i = 0; i < count; i++)
				enabled = enabled || canCollapse(list[i]);
			break;
		case kHICommandRotateWindowsForward:
		case kHICommandRotateWindowsBackward:
			enabled = count > 1;
			break;
		default:
			enabled = count > 0;
			break;
	}
	free(list);
	return enabled;
}

// Brings the windows of the application to the front, keeping their order
static void bringAllToFront(void)
{
	WindowRef* list;
	ItemCount count = _HICopyWindowList(&list);

	for (ItemCount i = count; i > 0; i--)
	{
		if (!list[i - 1]->collapsed)
			BringToFront(list[i - 1]);
	}
	free(list);

	WindowRef front = frontActivatable();
	if (front)
		SelectWindow(front);
}

// Arrange in Front: the windows cascade from the top left corner of the main display, the front one on top
static void arrangeInFront(void)
{
	WindowRef* list;
	ItemCount count = _HICopyWindowList(&list);
	SInt16 offset = 0;

	for (ItemCount i = count; i > 0; i--)
	{
		WindowRef window = list[i - 1];

		if (window->collapsed)
			continue;
		MoveWindowStructure(window, 10 + offset, (SInt16) (GetMBarHeight() + 10 + offset));
		BringToFront(window);
		offset += 22;
	}
	free(list);

	WindowRef front = frontActivatable();
	if (front)
		SelectWindow(front);
}

static void cycleWindows(bool forward)
{
	WindowRef* list;
	ItemCount count = _HICopyWindowList(&list);
	WindowRef first = NULL, last = NULL;

	for (ItemCount i = 0; i < count; i++)
	{
		if (list[i]->collapsed)
			continue;
		if (!first)
			first = list[i];
		last = list[i];
	}
	free(list);
	if (first == last)
		return;
	if (forward)
	{
		// The front window goes to the back, the one behind it is the front now
		SendBehind(first, NULL);
		first = frontActivatable();
		if (first)
			SelectWindow(first);
	}
	else
		SelectWindow(last);
}

// What the window and application targets do by default with the commands of the standard menus
OSStatus _HIWindowCommand(UInt32 command, WindowRef window)
{
	WindowRef target = window && IsValidWindowPtr(window) ? window : g_activeWindow;

	switch (command)
	{
		case kHICommandClose:
			// The window's handlers decide what closing does, as with a click in the close box
			if (!target)
				return eventNotHandledErr;
			sendWindowEvent(target, kEventWindowClose);
			return noErr;
		case kHICommandMinimizeWindow:
			if (!canCollapse(target))
				return eventNotHandledErr;
			return CollapseWindow(target, true);
		case kHICommandZoomWindow:
			if (!target || !(target->attributes & kWindowFullZoomAttribute))
				return eventNotHandledErr;
			zoomWindow(target);
			return noErr;
		case kHICommandMinimizeAll:
			return CollapseAllWindows(true);
		case kHICommandBringAllToFront:
			bringAllToFront();
			return noErr;
		case kHICommandArrangeInFront:
			arrangeInFront();
			return noErr;
		case kHICommandRotateWindowsForward:
			cycleWindows(true);
			return noErr;
		case kHICommandRotateWindowsBackward:
			cycleWindows(false);
			return noErr;
		case kHICommandSelectWindow:
			if (!target)
				return eventNotHandledErr;
			if (target->collapsed)
				CollapseWindow(target, false);
			else
				SelectWindow(target);
			return noErr;
	}
	return eventNotHandledErr;
}

// Hide and Show of the application: the windows leave the screen and come back in their order. They stay
// visible windows as far as the Window Manager is concerned.
void _HIHideApplicationWindows(Boolean hide)
{
	WindowRef* list;
	ItemCount count = 0;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
		count++;
	list = malloc((count + 1) * sizeof(WindowRef));
	count = 0;
	for (struct OpaqueWindowPtr* w = g_windows; list && w; w = w->next)
		list[count++] = w;
	pthread_mutex_unlock(&g_lock);
	if (!list)
		return;

	// Back to front, so that showing the windows restores their stacking
	for (ItemCount i = count; i > 0; i--)
	{
		WindowRef w = list[i - 1];

		if (hide && w->visible && !w->appHidden)
		{
			w->appHidden = true;
			orderWindowSystem(w, kCGSOrderOut);
		}
		else if (!hide && w->appHidden && !w->floatingHidden)
		{
			w->appHidden = false;
			if (w->visible && !w->collapsed)
				orderWindowSystem(w, kCGSOrderAbove);
		}
	}
	free(list);
	if (!hide)
	{
		WindowRef front = frontActivatable();
		if (front)
			activateWindow(front);
	}
}

// Another process (ShowHideProcess() of the Process Manager) asks this application to hide, show or quit with
// a libnotify notification named after this process, see _CGSSendProcessCommand(). The notifications come as
// messages on a Mach port, which the main run loop serves.
static const struct { const char* prefix; int command; } kProcessCommands[] = {
	{ kCGSProcessHideNotificationPrefix, kCGSProcessCommandHide },
	{ kCGSProcessUnhideNotificationPrefix, kCGSProcessCommandUnhide },
	{ kCGSProcessQuitNotificationPrefix, kCGSProcessCommandQuit },
};
#define kProcessCommandCount (sizeof(kProcessCommands) / sizeof(kProcessCommands[0]))
// The registration of each command (the tokens stay registered for the life of the process)
static int g_processCommandTokens[kProcessCommandCount];

static void processCommandReceived(CFMachPortRef port, void* msg, CFIndex size, void* info)
{
	// A notification's message has the registration's token as its ID
	const mach_msg_header_t* header = msg;

	for (size_t i = 0; i < kProcessCommandCount; i++)
	{
		if (header->msgh_id != g_processCommandTokens[i])
			continue;
		if (kProcessCommands[i].command == kCGSProcessCommandQuit)
			_HIQuitApplication();
		else
		{
			_HIHideApplicationWindows(kProcessCommands[i].command == kCGSProcessCommandHide);
			_CGSSetProcessHidden(kProcessCommands[i].command == kCGSProcessCommandHide);
		}
		break;
	}
}

static void observeProcessCommands(void)
{
	mach_port_t port = MACH_PORT_NULL;

	for (size_t i = 0; i < kProcessCommandCount; i++)
	{
		char name[96];

		snprintf(name, sizeof(name), "%s%d", kProcessCommands[i].prefix, (int) getpid());
		// The first registration makes the port, the others share it
		if (notify_register_mach_port(name, &port, i == 0 ? 0 : NOTIFY_REUSE, &g_processCommandTokens[i])
				!= NOTIFY_STATUS_OK)
			g_processCommandTokens[i] = -1;
	}
	if (port == MACH_PORT_NULL)
		return;

	CFMachPortRef machPort = CFMachPortCreateWithPort(NULL, port, processCommandReceived, NULL, NULL);
	if (!machPort)
		return;

	CFRunLoopSourceRef source = CFMachPortCreateRunLoopSource(NULL, machPort, 0);
	if (source)
	{
		CFRunLoopAddSource(CFRunLoopGetMain(), source, kCFRunLoopCommonModes);
		CFRelease(source);
	}
	// The port is served for the life of the process: machPort is not released
}

void _HIObserveProcessCommands(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;

	pthread_once(&once, observeProcessCommands);
}

#pragma mark Class, attributes, title, refcon, properties

OSStatus GetWindowClass(WindowRef window, WindowClass* outClass)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!outClass)
		return paramErr;
	*outClass = window->windowClass;
	return noErr;
}

OSStatus SetWindowClass(WindowRef window, WindowClass inWindowClass)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;

	// A class that does not exist is refused the way CreateNewWindow() refuses it
	uint32_t style;
	OSStatus status = styleOfWindow(inWindowClass, window->attributes, &style);

	if (status != noErr)
		return status;
	if (inWindowClass == window->windowClass)
		return noErr;

	// GUESS: the frame attributes (close box, zoom boxes, resizing, ...) that the new class does not take are cleared, so
	// that the window keeps only attributes that CreateNewWindow() would accept for its class; the documentation says only
	// that the class changes. Not pinned by black-box observation yet.
	// Test: test_set_window_class in tests/src/carbon_windows.c
	window->attributes &= ~(kFrameAttributes & ~frameAttributesOfClass(inWindowClass));
	window->windowClass = inWindowClass;
	syncRecord(window);

	// The window is where its new layer puts it in the list of the windows, in front of those of the layer
	pthread_mutex_lock(&g_lock);
	unlinkWindow(window);
	linkWindowInFront(window);
	pthread_mutex_unlock(&g_lock);

	if (window->cgsWindow)
	{
		if (styleOfWindow(inWindowClass, window->attributes, &style) == noErr)
			_CGSWindowSetStyle(connection(), window->cgsWindow, style);
		CGSSetWindowLevel(connection(), window->cgsWindow, window->group ? window->group->level : levelOfClass(inWindowClass));
		if (window->visible)
			orderOnScreen(window);
	}

	// A window of a class that is never the active window gives up the activation
	if (window == g_activeWindow && !canActivate(window))
	{
		g_activeWindow = NULL;
		setActive(window, false);

		WindowRef next = frontActivatable();

		if (next)
			activateWindow(next);
	}
	return noErr;
}

OSStatus GetWindowAttributes(WindowRef window, WindowAttributes* outAttributes)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!outAttributes)
		return paramErr;
	*outAttributes = window->attributes;
	return noErr;
}

OSStatus ChangeWindowAttributes(WindowRef window, WindowAttributes setTheseAttributes, WindowAttributes clearTheseAttributes)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (setTheseAttributes & clearTheseAttributes)
		return paramErr;

	window->attributes = (window->attributes | setTheseAttributes) & ~clearTheseAttributes;
	syncRecord(window);

	uint32_t style;
	if (window->cgsWindow && styleOfWindow(window->windowClass, window->attributes, &style) == noErr)
		_CGSWindowSetStyle(connection(), window->cgsWindow, style);
	return noErr;
}

OSStatus SetWindowTitleWithCFString(WindowRef window, CFStringRef title)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	// QUIRK: a NULL title is an error that leaves the title as it was. Not documented. Evidence: black-box
	// observation on macOS 26.7.3 x86_64 (tier 2, probe-windows64.c); Mojave not observed.
	// Test: test_quirk_null_window_title in tests/src/carbon_windows.c
	if (!title)
		return paramErr;

	CFStringRef copy = CFStringCreateCopy(NULL, title);

	if (window->title)
		CFRelease(window->title);
	window->title = copy;
	syncRecordTitle(window);
	if (window->cgsWindow)
	{
		CGSSetWindowTitle(connection(), window->cgsWindow, copy ? copy : CFSTR(""));
		repaintFrameOnScreen(window);
	}
	else if (window->visible)
		repaintOnScreen(window);   // the frame shows the title
	return noErr;
}

OSStatus CopyWindowTitleAsCFString(WindowRef window, CFStringRef* outString)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!outString)
		return paramErr;

	*outString = window->title ? CFRetain(window->title) : CFStringCreateWithCString(NULL, "", kCFStringEncodingUTF8);
	return noErr;
}

long GetWRefCon(WindowRef window)
{
	return IsValidWindowPtr(window) ? window->refCon : 0;
}

OSStatus SetWindowProperty(WindowRef window, OSType propertyCreator, OSType propertyTag, ByteCount propertySize, const void* propertyBuffer)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	// QUIRK: a property of a size with no buffer is accepted, and holds zeros. Not documented. Evidence:
	// black-box observation on macOS 26.7.3 x86_64 (tier 2, probe-windows64.c); Mojave not observed.
	// Test: test_quirk_window_property_edges in tests/src/carbon_windows.c
	if (propertySize > SIZE_MAX - sizeof(struct WindowProperty))
		return memFullErr;
	struct WindowProperty* property = malloc(sizeof(*property) + propertySize);

	if (!property)
		return memFullErr;
	property->creator = propertyCreator;
	property->tag = propertyTag;
	property->size = propertySize;
	property->attributes = 0;
	if (propertySize)
	{
		if (propertyBuffer)
			memcpy(property->data, propertyBuffer, propertySize);
		else
		{
#ifndef __LP64__
			// QUIRK: in the 32-bit API the property has no data, and its size is 0, when the buffer is NULL.
			// Not documented. Evidence: black-box observation on Mojave 10.14.4 i386 (tier 2, mj2.c).
			// Test: test_quirk_window_property_edges in tests/src/carbon_windows.c
			property->size = 0;
#else
			memset(property->data, 0, propertySize);
#endif
		}
	}

	// A property that is already there is replaced
	for (struct WindowProperty** p = &window->properties; *p; p = &(*p)->next)
	{
		if ((*p)->creator == propertyCreator && (*p)->tag == propertyTag)
		{
			property->next = (*p)->next;
			property->attributes = (*p)->attributes;
			free(*p);
			*p = property;
			return noErr;
		}
	}
	property->next = window->properties;
	window->properties = property;
	return noErr;
}

static struct WindowProperty* findProperty(WindowRef window, OSType creator, OSType tag)
{
	for (struct WindowProperty* p = window->properties; p; p = p->next)
	{
		if (p->creator == creator && p->tag == tag)
			return p;
	}
	return NULL;
}

OSStatus GetWindowProperty(WindowRef window, OSType propertyCreator, OSType propertyTag, ByteCount bufferSize, ByteCount* actualSize, void* propertyBuffer)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;

	struct WindowProperty* property = findProperty(window, propertyCreator, propertyTag);

	if (!property)
		return errWindowPropertyNotFound;
	// QUIRK: a buffer smaller than the property is not an error: it gets the first bytes of the property and
	// actualSize the whole size, unless there is no actualSize to tell it with (paramErr). Not documented
	// this way. Evidence: black-box observation on macOS 26.7.3 x86_64 (tier 2, probe-windows64.c); Mojave
	// not observed.
	// Test: test_quirk_window_property_edges in tests/src/carbon_windows.c
	if (bufferSize < property->size && !actualSize)
		return paramErr;
	if (actualSize)
		*actualSize = property->size;
	if (property->size)
	{
		if (!propertyBuffer)
			return paramErr;
		memcpy(propertyBuffer, property->data, MIN(bufferSize, property->size));
	}
	return noErr;
}

OSStatus GetWindowPropertySize(WindowRef window, OSType propertyCreator, OSType propertyTag, ByteCount* size)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;

	struct WindowProperty* property = findProperty(window, propertyCreator, propertyTag);

	if (!property)
		return errWindowPropertyNotFound;
	if (size)
		*size = property->size;
	return noErr;
}

OSStatus RemoveWindowProperty(WindowRef window, OSType propertyCreator, OSType propertyTag)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;

	for (struct WindowProperty** p = &window->properties; *p; p = &(*p)->next)
	{
		if ((*p)->creator == propertyCreator && (*p)->tag == propertyTag)
		{
			struct WindowProperty* property = *p;

			*p = property->next;
			free(property);
			return noErr;
		}
	}
	// QUIRK: removing a property the window does not have is not an error. Evidence: black-box observation on
	// macOS 26.7.3 x86_64 (tier 2, probe-windows64.c); Mojave not observed.
	// Test: test_quirk_window_property_edges in tests/src/carbon_windows.c
	return noErr;
}

#pragma mark Position and size

// The structure region is the content with the frame the window system adds (frameOfClass()); the title
// bar is its top part (the left part of a window with a side title bar)
static bool hasTitleBar(WindowRef window)
{
	switch (window->windowClass)
	{
		case kDocumentWindowClass:
		case kFloatingWindowClass:
		case kUtilityWindowClass:
		case kMovableModalWindowClass:
		case kMovableAlertWindowClass:
			return !(window->attributes & kWindowNoTitleBarAttribute);
		default:
			return false;
	}
}

static Rect structureOf(WindowRef window)
{
	Rect frame = frameOfWindow(window);

	return (Rect) { window->content.top - frame.top, window->content.left - frame.left,
		window->content.bottom + frame.bottom, window->content.right + frame.right };
}

// What the window takes on the screen: its structure and room for the menu strip, which the window system's window holds above
// the content, under its title bar. A program does not see the strip: on a Mac the structure is the title bar and the content
// (test_strip_structure in tests/src/carbon_menu_strip.c).
static Rect hostStructureOf(WindowRef window)
{
	Rect structure = structureOf(window);

	structure.top -= window->stripHeight;
	return structure;
}

#ifndef __LP64__
// ---- The application's own window definition ----
//
// A window made with a definition function of the application ('WDEF', _HISetClassicWindowDefinitions) has no
// frame of ours: the function calculates the window's regions (wCalcRgns: the structure and content regions of the window record,
// in global coordinates), draws the frame (wDraw, into the Window Manager port, whose clipping region the Window Manager has set
// to the part that may be drawn) and says which part of the window a point is in (wHit), as Inside Macintosh volume I, Window
// Manager, "Defining Your Own Windows", describes. The structure is what the function calculated; the content is the
// program's rectangle. A window of the window system has no frame of the window system's then: it is as large as the structure.

// The structure region the definition calculates for the window (the window record's strucRgn), as how far it reaches past the
// content on each side
static void calcDefinitionRegions(WindowRef window)
{
	if (!usesDefinition(window) || window->defCalculating || !window->port)
		return;

	struct ClassicWindowFields* fields = classicFields(window);
	GrafPtr saved;
	Rect bounds;

	if (!fields->strucRgn || !fields->contRgn)
		return;
	window->defCalculating = true;
	// the definition replaces the regions; one that leaves them as they are has no frame. A definition that the program stored in
	// place of another finds the regions of the System's frame there
	RectRgn(fields->contRgn, &window->content);
	if (window->defStored)
		bounds = standardStructureOf(window);
	else
		bounds = window->content;
	RectRgn(fields->strucRgn, &bounds);
	GetPort(&saved);
	SetPortWindowPort(window);
	window->defProc(window->defVariation, window, kHIClassicWindowMsgCalcRgns, 0);
	SetPort(saved);
	window->defCalculating = false;

	// QUIRK: regions calculated with a content region of the window's size at another place are moved to the content. Seen with a
	// definition that offsets the portRect by offset 8 of the window record (portBits.bounds of a GrafPort, grafVars of a color
	// port) and runs for a color window. The documentation has both regions in global coordinates (Inside Macintosh volume I,
	// Window Manager, "The Calculate-Regions Routine") and does not say what becomes of others. Evidence: inference,
	// approved by the maintainer, not observed on a Mac (a shipped program has such a definition).
	// Test: tests/src/carbon_window_own_definition.c
	GetRegionBounds(fields->contRgn, &bounds);
	if (bounds.right - bounds.left == window->content.right - window->content.left &&
		bounds.bottom - bounds.top == window->content.bottom - window->content.top &&
		(bounds.left != window->content.left || bounds.top != window->content.top))
	{
		short dh = window->content.left - bounds.left, dv = window->content.top - bounds.top;

		OffsetRgn(fields->strucRgn, dh, dv);
		OffsetRgn(fields->contRgn, dh, dv);
	}

	GetRegionBounds(fields->strucRgn, &bounds);
	if (EmptyRect(&bounds))
		bounds = window->content;
	window->defInsets = (Rect) { (short) MAX(0, window->content.top - bounds.top), (short) MAX(0, window->content.left - bounds.left),
		(short) MAX(0, bounds.bottom - window->content.bottom), (short) MAX(0, bounds.right - window->content.right) };
}

// The structure the window has with the frame of Darling's own
static Rect standardStructureOf(WindowRef window)
{
	bool ready = window->defReady;

	window->defReady = false;

	Rect structure = structureOf(window);

	window->defReady = ready;
	return structure;
}

// wHit: the part of the window the global point is in (wNoHit and wInContent to wInZoomOut are 0 to 6)
static WindowPartCode definitionHit(WindowRef window, Point where)
{
	SInt32 result = window->defProc(window->defVariation, window, kHIClassicWindowMsgHit,
		(SInt32) (((UInt32) (UInt16) where.v << 16) | (UInt16) where.h));

	switch (result & 0xFFFF)
	{
		case 1:
			return inContent;
		case 2:
			return inDrag;
		case 3:
			return inGrow;
		case 4:
			return inGoAway;
		case 5:
			return inZoomIn;
		case 6:
			return inZoomOut;
		default:
			return inDesk;
	}
}

static void bindWMgrPortToScreen(void);
static bool trackMouseStep(Point* where);
void _HIWindowGetWMgrPort(GrafPtr* wPort);

// The bytes of the structure around the content that the definition drew in the Window Manager port, put into the window of the
// window system
static void showDefinitionFrame(WindowRef window, CGrafPtr wmgr)
{
	Rect structure = structureOf(window), content = window->content, screen;

	GetPortBounds(wmgr, &screen);

	const Rect bands[] = {
		{ structure.top, structure.left, content.top, structure.right },
		{ content.bottom, structure.left, structure.bottom, structure.right },
		{ content.top, structure.left, content.bottom, content.left },
		{ content.top, content.right, content.bottom, structure.right },
	};

	for (int i = 0; i < 4; i++)
	{
		Rect band;

		if (!SectRect(&bands[i], &screen, &band))
			continue;

		CGRect area = CGRectMake(band.left - structure.left, band.top - structure.top, band.right - band.left, band.bottom - band.top);
		CGPoint place;

		if (!clipToHostWindow(window, &area, &place))
			continue;
		band = (Rect) { (short) (structure.top + area.origin.y), (short) (structure.left + area.origin.x),
			(short) (structure.top + area.origin.y + area.size.height), (short) (structure.left + area.origin.x + area.size.width) };

		CGImageRef image = createImageOfPort(wmgr, &band);

		if (image)
		{
			_CGSWindowDrawImage(connection(), window->cgsWindow, image, place);
			CGImageRelease(image);
		}
	}
}

// Declared here, explained at _HIWindowGetWMgrPort
static CGrafPtr g_wmgrPort;

// The port that stands for the Window Manager port while the definition of a window of the window system draws its frame: a world
// of the screen's depth that covers the structure, in global coordinates, white to begin with
static CGrafPtr newFrameWorld(const Rect* structure)
{
	GDHandle device = GetMainDevice();
	GWorldPtr world = NULL;

	if (!device || !(*device)->gdPMap || _QDNewSystemGWorld(&world, (*(*device)->gdPMap)->pixelSize, structure) != noErr || !world)
		return NULL;

	CGrafPtr savedPort;
	GDHandle savedDevice;

	LockPixels(GetGWorldPixMap(world));
	GetGWorld(&savedPort, &savedDevice);
	SetGWorld(world, NULL);
	EraseRect(structure);
	SetGWorld(savedPort, savedDevice);
	return world;
}

// wDraw: the definition draws the window's frame, or with part (wInGoAway, wInZoomIn, wInZoomOut) highlights that box. The
// Window Manager port is the current port and its clipping region the part that may be drawn in clip (global coordinates), as
// the Window Manager's ClipAbove sets it up for the classic Window Manager. On the classic screen the port's pixels are the
// screen's; else the port is a world of the frame's size (the whole frame is drawn first, then the box highlighted), which is
// shown in the window of the window system. The definition may leave the port, its pen and its colors as it likes.
static void drawWithDefinition(WindowRef window, const Rect* clip, SInt32 part)
{
	GrafPtr wmgr = NULL;
	CGrafPtr savedPort;
	GDHandle savedDevice;
	RgnHandle savedClip = NewRgn(), area = NewRgn();

	CGrafPtr screenPort = g_wmgrPort, world = NULL;
	Rect structure = structureOf(window);

	if (!window->screen)
	{
		world = newFrameWorld(&structure);
		if (world)
		{
			g_wmgrPort = world;
			wmgr = (GrafPtr) world;
		}
	}
	else
		_HIWindowGetWMgrPort(&wmgr);
	if (wmgr && savedClip && area)
	{
		PenState pen;
		RGBColor fore, back;

		if (window->screen)
			bindWMgrPortToScreen();
		GetGWorld(&savedPort, &savedDevice);
		SetGWorld((CGrafPtr) wmgr, NULL);
		GetPortClipRegion((CGrafPtr) wmgr, savedClip);
		GetPenState(&pen);
		GetForeColor(&fore);
		GetBackColor(&back);
		RectRgn(area, clip);
		SetPortClipRegion((CGrafPtr) wmgr, area);
		PenNormal();
		window->defProc(window->defVariation, window, kHIClassicWindowMsgDraw, window->screen ? part : 0);
		if (!window->screen && part)
		{
			SetGWorld((CGrafPtr) wmgr, NULL);
			window->defProc(window->defVariation, window, kHIClassicWindowMsgDraw, part);
		}
		SetGWorld((CGrafPtr) wmgr, NULL);
		SetPenState(&pen);
		RGBForeColor(&fore);
		RGBBackColor(&back);
		SetPortClipRegion((CGrafPtr) wmgr, savedClip);
		_HIRestorePortAndDevice(savedPort, savedDevice);
		if (world && window->cgsWindow)
			showDefinitionFrame(window, world);
	}
	if (world)
	{
		g_wmgrPort = screenPort;
		DisposeGWorld(world);
	}
	if (savedClip)
		DisposeRgn(savedClip);
	if (area)
		DisposeRgn(area);
}

// The frame of a window of the window system that has a definition of its own, all of it
static void paintDefinitionFrame(WindowRef window)
{
	if (window->screen || !usesDefinition(window) || !window->visible || window->collapsed || window->appHidden)
		return;

	Rect structure = structureOf(window);

	drawWithDefinition(window, &structure, 0);
}

// The window of the window system of a window that has a definition of its own, once the definition can be asked: without a
// frame of the window system's, and as large as the structure
static void adoptDefinitionFrame(WindowRef window)
{
	if (window->screen || !usesDefinition(window) || !window->cgsWindow)
		return;
	_CGSWindowSetStyle(connection(), window->cgsWindow, kCGSWindowStyleBorderless);
	syncRecord(window);
	applyBounds(window, &window->content, 0);
}

// For the classic screen's painter (ClassicScreen.c): the definition draws the frame of the window in clip
void _HIWindowDrawWithDefinition(WindowRef window, const Rect* clip)
{
	if (IsValidWindowPtr(window) && window->screen && usesDefinition(window))
		drawWithDefinition(window, clip, 0);
}

// DrawGrowIcon: the definition draws the window's size box (wDrawGIcon) in the window's port
static void drawGrowIconWithDefinition(WindowRef window)
{
	GrafPtr saved;

	GetPort(&saved);
	SetPortWindowPort(window);
	window->defProc(window->defVariation, window, kHIClassicWindowMsgDrawGrowIcon, 0);
	SetPort(saved);
}

// TrackGoAway and TrackBox of a window with a definition: the box (the part the definition's wHit gives) is highlighted by the
// definition (wDraw with the part, which inverts the box) while the mouse is in it with the button down; true when the button goes
// up in it
static Boolean trackBoxWithDefinition(WindowRef window, Point start, WindowPartCode part)
{
	Rect everything = structureOf(window);
	Point where = start;
	bool lit = false;

	for (bool down = true; down;)
	{
		WindowPartCode now = definitionHit(window, where);
		bool in = now == part || (part == inZoomOut && now == inZoomIn);

		if (in != lit)
		{
			// the classic screen's box is inverted again to put it out; the frame of a window of the window system is drawn anew
			drawWithDefinition(window, &everything, !window->screen && !in ? 0 : part == inGoAway ? 4 : (now == inZoomIn ? 5 : 6));
			lit = in;
		}
		down = trackMouseStep(&where);
	}
	WindowPartCode last = definitionHit(window, where);
	bool inLast = last == part || (part == inZoomOut && last == inZoomIn);

	if (lit)
		drawWithDefinition(window, &everything, !window->screen ? 0 : part == inGoAway ? 4 : (last == inZoomIn ? 5 : 6));
	return inLast;
}

// Back to the frame the window was made with: the one of its own definition, or Darling's
static void restoreMadeDefinition(WindowRef window)
{
	Rect before = structureOf(window);
	uint32_t style;

	window->defStored = false;
	window->defProc = window->madeDefProc;
	window->defVariation = window->madeDefVariation;
	window->defReady = window->madeDefReady;
	if (window->defProc)
	{
		syncRecord(window);
		adoptDefinitionFrame(window);
		paintDefinitionFrame(window);
	}
	else
	{
		if (!window->screen && window->cgsWindow && styleOfWindow(window->windowClass, window->attributes, &style) == noErr)
		{
			_CGSWindowSetStyle(connection(), window->cgsWindow, style);
			applyBounds(window, &window->content, 0);
		}
		syncRecord(window);
	}
	if (window->screen && window->visible)
	{
		Rect after = structureOf(window);

		_HIClassicScreenInvalidate(&before);
		_HIClassicScreenInvalidate(&after);
	}
}

// The program stored the definition function proc in windowDefProc (Inside Macintosh volume I, Window Manager, "Defining Your Own
// Windows": the Window Manager calls the function whose handle the field holds): it calculates the regions now, and draws and
// hit-tests the frame from then on. One that leaves the regions as the System's definition made them (it calls that definition, or
// does nothing) keeps Darling's frame.
static void useStoredDefinition(WindowRef window, HIClassicWindowDefProc proc, SInt16 variation)
{
	if (window->defStored)
		restoreMadeDefinition(window);
	if (!proc)
		return;
	// the menu strip goes before the regions are calculated: it is not part of the System's frame
	_HIWindowsUpdateStrips();
	syncRecord(window);

	Rect standard = standardStructureOf(window);

	window->madeDefProc = window->defProc;
	window->madeDefVariation = window->defVariation;
	window->madeDefReady = window->defReady;
	window->defStored = true;
	window->defProc = proc;
	if (variation >= 0)
		window->defVariation = variation;
	window->defReady = true;
	calcDefinitionRegions(window);

	struct ClassicWindowFields* fields = window->port ? classicFields(window) : NULL;
	Rect structure = standard, content = window->content;

	if (fields && fields->strucRgn && fields->contRgn)
	{
		GetRegionBounds(fields->strucRgn, &structure);
		GetRegionBounds(fields->contRgn, &content);
	}
	if (EqualRect(&structure, &standard) && EqualRect(&content, &window->content))
	{
		window->defStored = false;
		window->defProc = window->madeDefProc;
		window->defVariation = window->madeDefVariation;
		window->defReady = window->madeDefReady;
		syncRecord(window);
		return;
	}
	syncRecord(window);
	adoptDefinitionFrame(window);
	paintDefinitionFrame(window);
	if (window->screen && window->visible)
	{
		Rect after = structureOf(window);

		_HIClassicScreenInvalidate(&standard);
		_HIClassicScreenInvalidate(&after);
	}
}
#endif

static Rect titleBarOf(WindowRef window)
{
	Rect structure = structureOf(window);

	if (window->attributes & kWindowSideTitlebarAttribute)
		return (Rect) { window->content.top, structure.left, window->content.bottom, window->content.left };
	return (Rect) { structure.top, window->content.left, window->content.top, window->content.right };
}

static bool pointInRect(const Rect* r, Point p)
{
	return p.h >= r->left && p.h < r->right && p.v >= r->top && p.v < r->bottom;
}

// The strip is in the frame between the title bar and the content
static Rect stripOf(WindowRef window)
{
	return (Rect) { window->content.top - window->stripHeight, window->content.left, window->content.top, window->content.right };
}

OSStatus GetWindowBounds(WindowRef window, WindowRegionCode regionCode, Rect* globalBounds)
{
	// QUIRK: a NULL window is paramErr here, not errInvalidWindowPtr. Evidence: black-box observation on
	// macOS 26.7.3 x86_64 (tier 2, probe-windows64.c); Mojave not observed.
	// Test: test_quirk_get_window_bounds_null_window in tests/src/carbon_windows.c
	if (!window)
		return paramErr;
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!globalBounds)
		return paramErr;

	switch (regionCode)
	{
		case kWindowContentRgn:
		case kWindowGlobalPortRgn:
			*globalBounds = window->content;
			return noErr;
		case kWindowStructureRgn:
			*globalBounds = structureOf(window);
			return noErr;
		case kWindowTitleBarRgn:
			if (!hasTitleBar(window))
			{
#ifndef __LP64__
				// QUIRK: the title bar region of an alert or modal dialog window, which has no title bar, is an
				// empty rectangle in the 32-bit API, not an error; the other classes without a title bar give
				// errWindowRegionCodeInvalid (so does the 64-bit API of macOS 26.7.3). Not documented. Evidence:
				// black-box observation on Mojave 10.14.4 i386 (tier 2, mj.c: every class).
				// Test: test_quirk_window_structure_of_class in tests/src/carbon_windows.c
				if (window->windowClass == kAlertWindowClass || window->windowClass == kModalWindowClass)
				{
					*globalBounds = (Rect) { 0, 0, 0, 0 };
					return noErr;
				}
#endif
				return errWindowRegionCodeInvalid;
			}
			*globalBounds = titleBarOf(window);
			return noErr;
		default:
			return errWindowRegionCodeInvalid;
	}
}

static OSStatus applyBounds(WindowRef window, const Rect* content, UInt32 flags)
{
	if (content->right <= content->left || content->bottom <= content->top)
		return paramErr;
	if (window->screen)
	{
		// A window of the classic screen is where the Window Manager says: the screen is painted again where it was and where
		// it is now
		Rect before = structureOf(window);
		Rect now = *content;
		struct ScreenVisibility* visible = screenVisibility();

		window->appContent = now;
		windowBoundsChanged(window, &now, flags);
		if (window->visible && !window->collapsed && !window->appHidden)
		{
			Rect after = structureOf(window);

			_HIClassicScreenInvalidate(&before);
			_HIClassicScreenInvalidate(&after);
		}
		screenUncovered(visible);
		return noErr;
	}

	// The window system's window holds the strip above the content, or the frame of the window's own definition around it
	CGPoint hostOffset = _HIClassicHostOffset();
	Rect margins = hostMarginsOf(window);
	CGRect frame = CGRectMake(content->left - margins.left + hostOffset.x, content->top - margins.top + hostOffset.y,
		content->right - content->left + margins.left + margins.right, content->bottom - content->top + margins.top + margins.bottom);
	CGSRegionRef region = NULL;
	CGRect before = window->hostFrame;
	CGRect asked = setHostFrame(window, frame);

	if (CGSNewRegionWithRect(&asked, &region) != kCGErrorSuccess)
		return memFullErr;
	CGError error = CGSSetWindowShape(connection(), window->cgsWindow, 0, 0, region);

	// A strip coming or going moves the top of the window system's window but not the content. Where the window cannot be
	// moved, only the recorded origin follows, so that the content is where the program saw it
	if (error == kCGErrorNotImplemented && window->stripMoving &&
		_CGSWindowRecordOrigin(connection(), window->cgsWindow, &asked.origin) == kCGErrorSuccess)
	{
		error = CGSSetWindowShape(connection(), window->cgsWindow, 0, 0, region);
		// A report of the frame from before may still be on its way
		window->staleHostFrame = before;
		window->staleHostPending = !CGRectEqualToRect(before, asked);
	}
	CGSRegionRelease(region);

	Rect now = *content;

	if (error == kCGErrorNotImplemented)
	{
		// A window system that does not let a program move a window (Wayland) keeps the place it gave
		// the window: the size is asked for there, and that place is what the program sees afterwards
		CGRect realized;

		if (CGSGetWindowBounds(connection(), window->cgsWindow, &realized) == kCGErrorSuccess)
		{
			CGRect place = CGRectMake(realized.origin.x, realized.origin.y, asked.size.width, asked.size.height);

			if (CGSNewRegionWithRect(&place, &region) == kCGErrorSuccess)
			{
				CGSSetWindowShape(connection(), window->cgsWindow, 0, 0, region);
				CGSRegionRelease(region);
			}
			// A report of the frame from before may still be on its way
			window->staleHostFrame = before;
			window->staleHostPending = !CGRectEqualToRect(before, place);
			if (window->clamped)
			{
				// the window keeps its size; the place the window system gave moves the window as far as it moved the frame
				now = *content;
				OffsetRect(&now, (short) (place.origin.x - asked.origin.x), (short) (place.origin.y - asked.origin.y));
				window->hostFrame = place;
			}
			else
			{
				window->hostFrame = place;
				now = (Rect) { (short) (place.origin.y - hostOffset.y) + margins.top, (short) (place.origin.x - hostOffset.x) + margins.left,
					(short) (place.origin.y - hostOffset.y + place.size.height) - margins.bottom,
					(short) (place.origin.x - hostOffset.x + place.size.width) - margins.right };

				// The window system's place is only where it shows the window: a window that is partly outside the screens there has no
				// pixels outside (the pixels of a window of the classic Mac OS are the screen's memory under it), so when the place the
				// program asked for is on the screens, the program's place is the window's place
				CGRect screens = screensBounds();

				if (!CGRectIsNull(screens) && !CGRectContainsRect(screens, place) && CGRectContainsRect(screens, asked))
					now = *content;
			}
		}
	}

	// Programmatic changes are reported at once, as the Window Manager does; the window system's own
	// report of the same change is then not a change any more
	window->appContent = now;
	windowBoundsChanged(window, &now, flags);
	// a window that is shown and then moved or sized past the anchor
	if (window->visible && !window->collapsed && !window->appHidden && !window->covered && takesPlaceOfAnchor(window))
		orderOnScreen(window);
	return noErr;
}

OSStatus SetWindowBounds(WindowRef window, WindowRegionCode regionCode, const Rect* globalBounds)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!globalBounds)
		return paramErr;

	Rect content = *globalBounds;

	switch (regionCode)
	{
		case kWindowContentRgn:
		case kWindowGlobalPortRgn:
			break;
		case kWindowStructureRgn:
		{
			Rect frame = frameOfWindow(window);

			content = (Rect) { content.top + frame.top, content.left + frame.left, content.bottom - frame.bottom, content.right - frame.right };
			break;
		}
		default:
			return errWindowRegionCodeInvalid;
	}
	return applyBounds(window, &content, 0);
}

OSStatus MoveWindowStructure(WindowRef window, SInt16 hGlobal, SInt16 vGlobal)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;

	Rect content = window->content;

	OffsetRect(&content, hGlobal - content.left, vGlobal + frameOfWindow(window).top - content.top);
	return applyBounds(window, &content, 0);
}

void MoveWindow(WindowRef window, short hGlobal, short vGlobal, Boolean front)
{
	if (!IsValidWindowPtr(window))
		return;

	Rect content = window->content;

	OffsetRect(&content, hGlobal - content.left, vGlobal - content.top);
	applyBounds(window, &content, 0);
	if (front)
		SelectWindow(window);
}

void SizeWindow(WindowRef window, short w, short h, Boolean fUpdate)
{
	if (!IsValidWindowPtr(window))
		return;

	Rect content = window->content;

	content.right = content.left + w;
	content.bottom = content.top + h;
	applyBounds(window, &content, 0);
}

OSStatus RepositionWindow(WindowRef window, WindowRef parentWindow, WindowPositionMethod method)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;

	CGDirectDisplayID display = CGMainDisplayID();
	CGRect screen = CGDisplayBounds(display);
	Rect content = window->content;
	short width = content.right - content.left, height = content.bottom - content.top;
	short left, top;

	switch (method)
	{
		case kWindowCenterOnMainScreen:
		case kWindowCenterOnParentWindow:
		case kWindowCenterOnParentWindowScreen:
			left = (short) (screen.origin.x + (screen.size.width - width) / 2);
			top = (short) (screen.origin.y + (screen.size.height - height) / 2);
			break;
		case kWindowCascadeOnMainScreen:
		case kWindowCascadeOnParentWindow:
		case kWindowCascadeOnParentWindowScreen:
		case kWindowCascadeStartAtParentWindowScreen:
			left = (short) (screen.origin.x + 40);
			top = (short) (screen.origin.y + 60);
			break;
		case kWindowAlertPositionOnMainScreen:
		case kWindowAlertPositionOnParentWindow:
		case kWindowAlertPositionOnParentWindowScreen:
			left = (short) (screen.origin.x + (screen.size.width - width) / 2);
			top = (short) (screen.origin.y + (screen.size.height - height) / 3);
			break;
		default:
			return paramErr;
	}
	OffsetRect(&content, left - content.left, top - content.top);
	return applyBounds(window, &content, 0);
}

Rect* GetWindowPortBounds(WindowRef window, Rect* bounds)
{
	if (!bounds)
		return NULL;
	if (!IsValidWindowPtr(window))
	{
		SetRect(bounds, 0, 0, 0, 0);
		return bounds;
	}
	SetRect(bounds, 0, 0, window->content.right - window->content.left, window->content.bottom - window->content.top);
	return bounds;
}

#pragma mark Event target

EventTargetRef GetWindowEventTarget(WindowRef window)
{
	return IsValidWindowPtr(window) ? window->target : NULL;
}

#pragma mark Drawing for the Control Manager

static CGSize contentSize(WindowRef window)
{
	return CGSizeMake(window->content.right - window->content.left, window->content.bottom - window->content.top);
}

bool _HIWindowIsCompositing(WindowRef window)
{
	return window->compositing;
}

CGRect _HIWindowGetContentRect(WindowRef window)
{
	return CGRectMake(window->content.left, window->content.top, window->content.right - window->content.left,
		window->content.bottom - window->content.top);
}

// The depth of the window's port in bits per pixel (0 for a window without one)
SInt16 _HIWindowPortDepth(WindowRef window)
{
#ifndef __LP64__
	PixMapHandle pixMap = window->port ? _QDPortPixMap(window->port) : NULL;

	if (pixMap && *pixMap)
		return (*pixMap)->pixelSize;
#endif
	return 0;
}

bool _HIWindowControlsActive(WindowRef window)
{
	// The floating windows of the active application show their controls as active
	return window->active || isFloating(window);
}

bool _HIWindowIsShown(WindowRef window)
{
	return window->visible;
}

CGFloat _HIWindowStructureTop(WindowRef window)
{
	return frameOfClass(window->windowClass, window->attributes).top;
}

ControlRef _HIWindowGetRootControl(WindowRef window)
{
	return window->rootControl;
}

void _HIWindowSetRootControl(WindowRef window, ControlRef root)
{
	window->rootControl = root;
#ifndef __LP64__
	if (!root)
		_HIWindowSetControlList(window, NULL);
#endif
}

#ifndef __LP64__
void _HIWindowSetControlList(WindowRef window, ControlRef first)
{
	if (window->port)
		classicFields(window)->controlList = (Handle) first;
}

static HIProgramAddressMap g_addressForProgram, g_addressFromProgram;

void _HISetProgramWindowAddresses(HIProgramAddressMap forProgram, HIProgramAddressMap fromProgram)
{
	g_addressForProgram = forProgram;
	g_addressFromProgram = fromProgram;
}

void* _HIAddressForProgram(void* windowOrPort)
{
	void* mapped = g_addressForProgram && windowOrPort ? g_addressForProgram(windowOrPort) : NULL;

	return mapped ? mapped : windowOrPort;
}

void* _HIAddressFromProgram(void* windowOrPort)
{
	void* mapped = g_addressFromProgram && windowOrPort ? g_addressFromProgram(windowOrPort) : NULL;

	return mapped ? mapped : windowOrPort;
}

void _HIWindowProgramAddressChanged(WindowRef window)
{
	if (!IsValidWindowPtr(window))
		return;
	_HIControlsProgramAddressChanged(window);
	_HIDialogsProgramAddressChanged(window);
}
#endif

void _HIWindowSetBackgroundBrush(WindowRef window, SInt16 brush)
{
	window->hasBrush = true;
	window->brush = brush;
}

void _HIWindowReleaseMouseGrab(void)
{
	g_mouseGrab = NULL;
}

CGColorRef _HIWindowCopyBackgroundColor(WindowRef window)
{
	CGColorRef color = NULL;

	if (window->hasBrush)
	{
		if (HIThemeBrushCreateCGColor(window->brush, &color) == noErr)
			return color;
		return NULL;
	}
	if (window->hasContentColor)
	{
		CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
		CGFloat components[4] = { window->contentColor.red / 65535.0, window->contentColor.green / 65535.0,
			window->contentColor.blue / 65535.0, 1 };

		color = CGColorCreate(space, components);
		CGColorSpaceRelease(space);
		return color;
	}
	if (!window->compositing || window->windowClass == kOverlayWindowClass)
		return NULL;
	// The standard backgrounds of the classes: white for documents, the utility brush for the floating ones
	if (isFloating(window))
		HIThemeBrushCreateCGColor(window->active ? kThemeBrushUtilityWindowBackgroundActive : kThemeBrushUtilityWindowBackgroundInactive, &color);
	else if (window->windowClass == kAlertWindowClass || window->windowClass == kMovableAlertWindowClass ||
		window->windowClass == kModalWindowClass || window->windowClass == kMovableModalWindowClass)
		HIThemeBrushCreateCGColor(kThemeBrushDialogBackgroundActive, &color);
	if (!color)
	{
		CGColorSpaceRef space = CGColorSpaceCreateDeviceGray();
		CGFloat white[2] = { 1, 1 };

		color = CGColorCreate(space, white);
		CGColorSpaceRelease(space);
	}
	return color;
}

// The context that draws the window's pixels: its origin is the top left of the content
CGContextRef _HIWindowBeginDrawing(WindowRef window)
{
	CGSize size = contentSize(window);
	CGContextRef context = NULL;

#ifndef __LP64__
	if (!window->port || QDBeginCGContext(window->port, &context) != noErr)
		return NULL;
#else
	int width = (int) size.width, height = (int) size.height;

	if (width <= 0 || height <= 0)
		return NULL;
	if (!window->backing || window->backingWidth != width || window->backingHeight != height)
	{
		CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();

		if (window->backing)
			CGContextRelease(window->backing);
		window->backing = CGBitmapContextCreate(NULL, width, height, 8, width * 4, space,
			kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);
		CGColorSpaceRelease(space);
		window->backingWidth = width;
		window->backingHeight = height;
		if (!window->backing)
			return NULL;

		// What was drawn is gone: everything is to be drawn again
		Rect all = { 0, 0, (short) height, (short) width };
		RgnHandle rect = NewRgn();

		RectRgn(rect, &all);
		UnionRgn(window->updateRegion, rect, window->updateRegion);
		DisposeRgn(rect);
	}
	context = CGContextRetain(window->backing);
#endif
	CGContextSaveGState(context);
	CGContextTranslateCTM(context, 0, size.height);
	CGContextScaleCTM(context, 1, -1);
	return context;
}

void _HIWindowEndDrawing(WindowRef window, CGContextRef context, CGRect drawn)
{
	CGContextRestoreGState(context);
#ifndef __LP64__
	QDEndCGContext(window->port, &context);
#else
	CGContextFlush(context);
	if (window->backing && window->visible)
	{
		CGImageRef image = CGBitmapContextCreateImage(window->backing);

		if (image)
		{
			CGRect part = CGRectIntersection(CGRectIntegral(drawn), CGRectMake(0, 0, window->backingWidth, window->backingHeight));

			CGRect inFrame = CGRectOffset(part, 0, window->stripHeight);
			CGPoint place;

			if (!CGRectIsNull(part) && clipToHostWindow(window, &inFrame, &place))
			{
				CGImageRef piece = CGImageCreateWithImageInRect(image, CGRectOffset(inFrame, 0, -window->stripHeight));

				if (piece)
				{
					_CGSWindowDrawImage(connection(), window->cgsWindow, piece, place);
					CGImageRelease(piece);
				}
			}
			CGImageRelease(image);
		}
	}
	CGContextRelease(context);
#endif
}

void _HIWindowInvalidateRect(WindowRef window, CGRect rect)
{
	if (!IsValidWindowPtr(window) || CGRectIsNull(rect) || CGRectIsEmpty(rect))
		return;
	if (window->compositing)
	{
		Rect box = { (short) floor(rect.origin.y), (short) floor(rect.origin.x),
			(short) ceil(rect.origin.y + rect.size.height), (short) ceil(rect.origin.x + rect.size.width) };
		RgnHandle region = NewRgn();

		RectRgn(region, &box);
		UnionRgn(window->updateRegion, region, window->updateRegion);
		DisposeRgn(region);
		scheduleUpdate(window);
	}
	else if (window->visible)
	{
		// A window that is not shown has nothing to repaint (ShowWindow draws all of it). For one that is, each control that changed has
		// its own area: the window is not drawn over in the space between them, where the application drew (the items of a dialog that
		// are not controls). With more areas than there is room for, the last one grows to take the others.
		for (int i = 0; i < window->controlsDirtyCount; i++)
		{
			if (CGRectContainsRect(window->controlsDirty[i], rect))
				return;
		}
		if (window->controlsDirtyCount == kMaxControlsDirty)
		{
			window->controlsDirty[kMaxControlsDirty - 1] = CGRectUnion(window->controlsDirty[kMaxControlsDirty - 1], rect);
			return;
		}
		window->controlsDirty[window->controlsDirtyCount++] = rect;
	}
}

static void renderCompositing(WindowRef window)
{
	Rect box;

	if (EmptyRgn(window->updateRegion))
		return;
	GetRegionBounds(window->updateRegion, &box);
	SetEmptyRgn(window->updateRegion);
#if !__LP64__
	if (window->hasContentPattern)
		erasePortPattern(window, &box);
#endif
	CGContextRef context = _HIWindowBeginDrawing(window);

	if (!context)
		return;

	CGRect dirty = CGRectMake(box.left, box.top, box.right - box.left, box.bottom - box.top);
	CGColorRef color = _HIWindowCopyBackgroundColor(window);
#if !__LP64__
	if (window->hasContentPattern)
	{
		if (color)
			CGColorRelease(color);
		_HIControlsDrawWindow(window, context, dirty);
		_HIWindowEndDrawing(window, context, dirty);
		return;
	}
#endif
	CGContextSaveGState(context);
	CGContextClipToRect(context, dirty);
	if (window->windowClass == kOverlayWindowClass || !color)
		CGContextClearRect(context, dirty);
	if (color)
	{
		CGContextSetFillColorWithColor(context, color);
		CGContextFillRect(context, dirty);
		CGColorRelease(color);
	}
	CGContextRestoreGState(context);
	_HIControlsDrawWindow(window, context, dirty);
	_HIWindowEndDrawing(window, context, dirty);
}

void _HIWindowRenderNow(WindowRef window)
{
	if (!IsValidWindowPtr(window) || !window->visible)
		return;
	if (window->compositing)
	{
		if (!window->inUpdate)
			renderCompositing(window);
		return;
	}
#ifndef __LP64__
	if (window->controlsDirtyCount == 0 || !window->rootControl)
		return;

	CGRect areas[kMaxControlsDirty], all = CGRectNull;
	int count = window->controlsDirtyCount;
	CGContextRef context = _HIWindowBeginDrawing(window);

	memcpy(areas, window->controlsDirty, count * sizeof(CGRect));
	window->controlsDirtyCount = 0;
	if (!context)
		return;
	// The controls erase what they draw over with the window's background
	CGColorRef color = _HIWindowCopyBackgroundColor(window);

	// The change shows through the clip region of the port, as a control drawn by a call does (macOS 10.14.4: HideControl,
	// ShowControl, HiliteControl, SetControlValue and MoveControl draw only inside it)
	_HIControlsClipToPort(context, window);
	for (int i = 0; i < count; i++)
	{
		CGContextSaveGState(context);
		CGContextClipToRect(context, areas[i]);
		if (color)
			CGContextSetFillColorWithColor(context, color);
		else
			CGContextSetRGBFillColor(context, 1, 1, 1, 1);
		CGContextFillRect(context, areas[i]);
		CGContextRestoreGState(context);
		_HIControlsDrawWindow(window, context, areas[i]);
		all = CGRectUnion(all, areas[i]);
	}
	CGColorRelease(color);
	_HIWindowEndDrawing(window, context, all);
#endif
}

#ifndef __LP64__
// A window with a background brush has its update region erased to it before the application draws
static void eraseUpdateRegion(WindowRef window)
{
	if ((!window->hasBrush && !window->hasContentPattern) || EmptyRgn(window->updateRegion))
		return;

	Rect box;
	if (window->hasContentPattern)
	{
		GetRegionBounds(window->updateRegion, &box);
		erasePortPattern(window, &box);
		return;
	}
	CGColorRef color = _HIWindowCopyBackgroundColor(window);
	CGContextRef context;

	GetRegionBounds(window->updateRegion, &box);
	if (!color || !(context = _HIWindowBeginDrawing(window)))
	{
		CGColorRelease(color);
		return;
	}

	CGRect dirty = CGRectMake(box.left, box.top, box.right - box.left, box.bottom - box.top);

	CGContextSetFillColorWithColor(context, color);
	CGContextFillRect(context, dirty);
	CGColorRelease(color);
	_HIWindowEndDrawing(window, context, dirty);
}

OSStatus SetThemeWindowBackground(WindowRef window, ThemeBrush brush, Boolean update)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	// paramErr (brush 0) and kHIThemeNoBrushErr (unknown brush) are both the Appearance Manager's bad brush
	CGColorRef color = NULL;
	if (HIThemeBrushCreateCGColor(brush, &color) != noErr)
		return themeInvalidBrushErr;
	CGColorRelease(color);
	_HIWindowSetBackgroundBrush(window, brush);
	if (update)
		_HIWindowInvalidateRect(window, CGRectMake(0, 0, contentSize(window).width, contentSize(window).height));
	return noErr;
}
#endif

#ifndef __LP64__
// The window whose paint or update event WaitNextEvent() offers to the handlers (the main thread's)
static WindowRef g_eventManagerUpdate;
#endif

// The default handling of events for which a window's handlers did nothing
static OSStatus windowDefaultHandler(EventHandlerCallRef call, EventRef event, void* userData)
{
	WindowRef window = userData;

	if (!IsValidWindowPtr(window))
		return eventNotHandledErr;

	// The commands that act on one window: minimize and zoom
	if (GetEventClass(event) == kEventClassCommand)
	{
		HICommand command;

		if (GetEventKind(event) != kEventCommandProcess ||
			GetEventParameter(event, kEventParamDirectObject, typeHICommand, NULL, sizeof(command), NULL, &command) != noErr)
			return eventNotHandledErr;
		if (command.commandID != kHICommandMinimizeWindow && command.commandID != kHICommandZoomWindow)
			return eventNotHandledErr;
		return _HIWindowCommand(command.commandID, window);
	}

	switch (GetEventKind(event))
	{
		case kEventWindowPaint:
		case kEventWindowUpdate:
			window->updatePending = false;
#if !__LP64__
			if (window->contentPaint)
				return paintWindowContent(window);
#endif
#ifndef __LP64__
			if (window == g_eventManagerUpdate)
			{
				// The program gets the update event unless a handler takes it (_HIWindowOfferUpdate). The paint event
				// of a window that is shown is offered as an update event too, and then as a draw-content event.
				if (GetEventKind(event) == kEventWindowPaint &&
					(sendWindowEvent(window, kEventWindowUpdate) == noErr ||
						sendWindowEvent(window, kEventWindowDrawContent) == noErr))
					return noErr;
				return eventNotHandledErr;
			}
#endif
			if (window->compositing)
			{
				// The views of the window draw it
				renderCompositing(window);
				return noErr;
			}
#ifndef __LP64__
			if (_HIWindowHasPicture(window))
			{
				// The Window Manager draws the window's own picture instead of asking the program (SetWindowPic)
				drawWindowPicture(window);
				return noErr;
			}
			BeginUpdate(window);
			eraseUpdateRegion(window);
#endif
			// The drawing is asked of the handlers
			sendWindowEvent(window, kEventWindowDrawContent);
#ifndef __LP64__
			EndUpdate(window);
#endif
			return noErr;
		case kEventWindowDrawContent:
			// What the handlers left to the standard handler: the controls of the window
#ifndef __LP64__
			if (window == g_eventManagerUpdate)
				return eventNotHandledErr;
			DrawControls(window);
#endif
			return noErr;
		case kEventWindowClickContentRgn:
		{
			Point global;
			UInt32 modifiers = 0;

			if (GetEventParameter(event, kEventParamMouseLocation, typeQDPoint, NULL, sizeof(global), NULL, &global) != noErr)
				return eventNotHandledErr;
			GetEventParameter(event, kEventParamKeyModifiers, typeUInt32, NULL, sizeof(modifiers), NULL, &modifiers);

			Point local = { (short) (global.v - window->content.top), (short) (global.h - window->content.left) };

			return _HIControlsWindowClick(window, local, modifiers) ? noErr : eventNotHandledErr;
		}
		case kEventWindowClose:
			// A window with the standard handler closes itself
			if (window->attributes & kWindowStandardHandlerAttribute)
			{
				DisposeWindow(window);
				return noErr;
			}
			return eventNotHandledErr;
	}
	return eventNotHandledErr;
}

#pragma mark Invalidation (32-bit)

#ifndef __LP64__
// The local coordinates of the window's port at its top left corner, which SetOrigin() chooses. The update region is kept in the
// coordinates of the content, with (0, 0) there; the callers of the Window Manager give and get the port's local coordinates.
// QUIRK: the areas of InvalWindowRect() and the like are in the port's coordinates at the time of the call, and stay at their place in
// the window when the origin changes, before BeginUpdate() or between it and EndUpdate(), which gives the visible region back at the
// origin of that moment. The documentation says "local coordinates" and nothing of a change. Evidence: black-box observation on Mac OS X
// 10.14.4 i386 (tier 2). Test: tests/src/carbon_window_update_origin.c
static Point portOrigin(WindowRef window)
{
	Rect bounds = { 0, 0, 0, 0 };

	if (window->port)
		GetPortBounds(window->port, &bounds);
	return (Point) { .v = bounds.top, .h = bounds.left };
}

static short shortOf(int value)
{
	return (short) (value < -32768 ? -32768 : value > 32767 ? 32767 : value);
}

static void invalidateContent(WindowRef window, RgnHandle region)
{
	UnionRgn(window->updateRegion, region, window->updateRegion);
	scheduleUpdate(window);
}

static void validateContent(WindowRef window, RgnHandle region)
{
	DiffRgn(window->updateRegion, region, window->updateRegion);
	if (EmptyRgn(window->updateRegion))
		cancelWindowUpdate(window);
}

// Hands the rectangle or the region, which is in the port's coordinates, to change() in those of the content
static OSStatus changeUpdateRegion(WindowRef window, const Rect* bounds, RgnHandle region, void (*change)(WindowRef, RgnHandle))
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!bounds && !region)
		return paramErr;

	Point origin = portOrigin(window);
	RgnHandle area = NewRgn();

	if (!area)
		return memFullErr;
	if (bounds)
	{
		// a rectangle as large as the coordinates allow stays one
		SetRectRgn(area, shortOf(bounds->left - origin.h), shortOf(bounds->top - origin.v), shortOf(bounds->right - origin.h),
			shortOf(bounds->bottom - origin.v));
	}
	else
	{
		CopyRgn(region, area);
		OffsetRgn(area, (short) -origin.h, (short) -origin.v);
	}
	change(window, area);
	DisposeRgn(area);
	return noErr;
}

OSStatus InvalWindowRect(WindowRef window, const Rect* bounds)
{
	return changeUpdateRegion(window, bounds, NULL, invalidateContent);
}

OSStatus InvalWindowRgn(WindowRef window, RgnHandle region)
{
	return changeUpdateRegion(window, NULL, region, invalidateContent);
}

OSStatus ValidWindowRect(WindowRef window, const Rect* bounds)
{
	return changeUpdateRegion(window, bounds, NULL, validateContent);
}

OSStatus ValidWindowRgn(WindowRef window, RgnHandle region)
{
	return changeUpdateRegion(window, NULL, region, validateContent);
}

// Finds the first visible window, front to back, whose update region is not empty. A window picture is drawn by the Window Manager
// itself and the scan continues; otherwise the pending request becomes a classic update event (Inside Macintosh: Macintosh Toolbox
// Essentials, Window Manager, CheckUpdate).
Boolean CheckUpdate(EventRecord* event)
{
	if (!event)
		return false;

	for (WindowRef window = GetWindowList(); window; window = GetNextWindow(window))
	{
		if (!window->visible || window->collapsed || window->appHidden || EmptyRgn(window->updateRegion))
			continue;
		cancelWindowUpdate(window);
		if (_HIWindowHasPicture(window))
		{
			drawWindowPicture(window);
			continue;
		}

		memset(event, 0, sizeof(*event));
		event->what = updateEvt;
		event->message = (UInt32) window;
		event->when = TickCount();
		GetGlobalMouse(&event->where);
		event->modifiers = (EventModifiers) GetCurrentKeyModifiers();
		if (!(GetCurrentButtonState() & 1))
			event->modifiers |= btnState;
		return true;
	}
	return false;
}

// The Window Manager calls of the QuickDraw era that act on the window of the current port. A window's port is its drawing port; a
// classic caller may also have made the window itself current (a WindowPtr is a GrafPtr in the old interfaces).
static WindowRef windowOfCurrentPort(void)
{
	GrafPtr port;

	GetPort(&port);
	if (!port)
		return NULL;
	WindowRef window = GetWindowFromPort((CGrafPtr) port);
	if (!window && IsValidWindowPtr((WindowRef) port))
		window = (WindowRef) port;
	return window;
}

void InvalRect(const Rect* badRect)
{
	WindowRef window = windowOfCurrentPort();

	if (window)
		InvalWindowRect(window, badRect);
}

void InvalRgn(RgnHandle badRgn)
{
	WindowRef window = windowOfCurrentPort();

	if (window)
		InvalWindowRgn(window, badRgn);
}

void ValidRect(const Rect* goodRect)
{
	WindowRef window = windowOfCurrentPort();

	if (window)
		ValidWindowRect(window, goodRect);
}

void ValidRgn(RgnHandle goodRgn)
{
	WindowRef window = windowOfCurrentPort();

	if (window)
		ValidWindowRgn(window, goodRgn);
}

void BeginUpdate(WindowRef window)
{
	if (!IsValidWindowPtr(window) || window->inUpdate || !window->port)
		return;

	RgnHandle saved = NewRgn();
	RgnHandle clipped = NewRgn();
	if (!saved || !clipped)
	{
		if (saved)
			DisposeRgn(saved);
		if (clipped)
			DisposeRgn(clipped);
		return;
	}

	Point origin = portOrigin(window);

	GetPortVisibleRegion(window->port, saved);
	CopyRgn(window->updateRegion, clipped);
	OffsetRgn(clipped, origin.h, origin.v);
	SectRgn(saved, clipped, clipped);
	SetPortVisibleRegion(window->port, clipped);
	OffsetRgn(saved, (short) -origin.h, (short) -origin.v);
	DisposeRgn(clipped);
	SetEmptyRgn(window->updateRegion);
	// An update event comes from a region that is not empty (Inside Macintosh volume I, Window Manager, BeginUpdate): one that was
	// asked for before and has not been given yet is not needed any more
	cancelWindowUpdate(window);
	window->updateSavedVisible = saved;
	window->inUpdate = true;
}

void EndUpdate(WindowRef window)
{
	if (!IsValidWindowPtr(window))
		return;
	if (!window->inUpdate)
		return;
	if (window->port && window->updateSavedVisible)
	{
		Point origin = portOrigin(window);

		OffsetRgn(window->updateSavedVisible, origin.h, origin.v);
		SetPortVisibleRegion(window->port, window->updateSavedVisible);
	}
	if (window->updateSavedVisible)
		DisposeRgn(window->updateSavedVisible);
	window->updateSavedVisible = NULL;
	window->inUpdate = false;
}

CGrafPtr GetWindowPort(WindowRef window)
{
	return IsValidWindowPtr(window) ? window->port : NULL;
}

WindowRef GetWindowFromPort(CGrafPtr port)
{
	WindowRef found = NULL;

	if (!port)
		return NULL;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
	{
		if (w->port == port)
		{
			found = w;
			break;
		}
	}
	for (struct OpaqueWindowPtr* w = g_foreignWindows; w && !found; w = w->next)
	{
		if (w->port == port)
			found = w;
	}
	pthread_mutex_unlock(&g_lock);
	return found;
}

void SetPortWindowPort(WindowRef window)
{
	if (IsValidWindowPtr(window) && window->port)
		SetPort(window->port);
}

void SetWindowPic(WindowRef window, PicHandle pic)
{
	if (IsValidWindowPtr(window) && window->port)
		classicFields(window)->windowPic = (Handle) pic;
}

// The variation code of the window definition ID that the window was made with (Inside Macintosh: Macintosh Toolbox Essentials,
// Window Manager, "GetWVariant")
SInt16 GetWVariant(WindowRef window)
{
	return IsValidWindowPtr(window) ? window->defVariation : 0;
}

PicHandle GetWindowPic(WindowRef window)
{
	return IsValidWindowPtr(window) && window->port ? (PicHandle) classicFields(window)->windowPic : NULL;
}

void SetWRefCon(WindowRef window, long data)
{
	if (IsValidWindowPtr(window))
	{
		window->refCon = data;
		syncRecord(window);
	}
}
#endif

#pragma mark Mouse events

// The events of the mouse go to the window they are for: that of the pointer, and from a mouse down to
// the next mouse up that of the mouse down. A click in a window makes it the active one.
const EventTypeSpec _HIStandardWindowEventTypes[kHIStandardWindowEventTypeCount] = {
	{ kEventClassMouse, kEventMouseDown },
	{ kEventClassMouse, kEventMouseUp },
	{ kEventClassMouse, kEventMouseDragged },
	{ kEventClassMouse, kEventMouseMoved },
	{ kEventClassMouse, kEventMouseWheelMoved },
	{ kEventClassKeyboard, kEventRawKeyDown },
	{ kEventClassKeyboard, kEventRawKeyRepeat },
	{ kEventClassKeyboard, kEventRawKeyUp },
	{ kEventClassKeyboard, kEventRawKeyModifiersChanged },
	{ kEventClassWindow, kEventWindowUpdate },
	{ kEventClassWindow, kEventWindowPaint },
	{ kEventClassWindow, kEventWindowDrawContent },
	{ kEventClassWindow, kEventWindowClose },
	{ kEventClassWindow, kEventWindowClosed },
	{ kEventClassWindow, kEventWindowActivated },
	{ kEventClassWindow, kEventWindowDeactivated },
	{ kEventClassWindow, kEventWindowBoundsChanged },
	{ kEventClassWindow, kEventWindowShown },
	{ kEventClassWindow, kEventWindowHidden },
	{ kEventClassCommand, kEventCommandProcess },
	{ kEventClassCommand, kEventCommandUpdateStatus },
};

static bool keyHasCommandModifier(EventRef event)
{
	UInt32 modifiers = 0;

	return GetEventParameter(event, kEventParamKeyModifiers, typeUInt32, NULL, sizeof(modifiers), NULL, &modifiers) == noErr && (modifiers & cmdKey);
}

OSStatus _HIStandardWindowEventHandler(EventHandlerCallRef call, EventRef event, void* userData)
{
	OSType eventClass = GetEventClass(event);
	UInt32 kind = GetEventKind(event);

	// The events that are made for a window (they name it)
	if (eventClass == kEventClassWindow)
	{
		WindowRef window = NULL;

		if (GetEventParameter(event, kEventParamDirectObject, typeWindowRef, NULL, sizeof(window), NULL, &window) != noErr ||
			!IsValidWindowPtr(window))
			return eventNotHandledErr;
		return SendEventToEventTargetWithOptions(event, window->target, kEventTargetDontPropagate);
	}

	// Keys and commands (those of the menus, ProcessHICommand()) go to the user focus: the active window. The
	// application's own handler gets a command that the window did not handle (or when there is no active window).
	if (eventClass == kEventClassKeyboard || eventClass == kEventClassCommand)
	{
		// QUIRK: the menu bar's Command-key equivalents are matched before the key event goes to the active
		// window: a window handler that takes every raw key down as handled (one that returns the status of
		// its GetEventParameter call, for example) does not keep the menu commands from running. Not
		// documented as such. Evidence: inference (tier 5; the maintainer approved inference-tier quirks for
		// the Carbon work): a sample application published by the platform vendor has such a window handler
		// and its Command-key menu items work on macOS; the documented IsMenuKeyEvent checks a key event for
		// a menu key equivalent, which puts the check in the dispatch of the event. A black-box confirmation
		// on macOS is still to be recorded.
		// Test: test_quirk_menu_key_before_window in tests/src/carbon_key_events.c
		if ((kind == kEventRawKeyDown || kind == kEventRawKeyRepeat) && keyHasCommandModifier(event))
		{
			OSStatus result = _HIHandleKeyEquivalent(event);

			if (result != eventNotHandledErr)
				return result;
		}
		WindowRef focus = GetUserFocusWindow();

		if (focus && sheetOf(focus) && sheetOf(focus)->visible)
			focus = sheetOf(focus);
		if (!focus)
			return eventNotHandledErr;

		OSStatus result = eventNotHandledErr;
#ifndef __LP64__
		ControlRef control = NULL;
		if (GetKeyboardFocus(focus, &control) == noErr && control)
			result = SendEventToEventTargetWithOptions(event, GetControlEventTarget(control), kEventTargetDontPropagate);
#endif
		if (result == eventNotHandledErr && IsValidWindowPtr(focus))
			result = SendEventToEventTargetWithOptions(event, focus->target, kEventTargetDontPropagate);

#ifndef __LP64__
		// A key that nothing took: the default and cancel buttons of the window
		if (result == eventNotHandledErr && eventClass == kEventClassKeyboard && kind == kEventRawKeyDown)
		{
			char character = 0;
			UInt32 modifiers = 0;

			GetEventParameter(event, kEventParamKeyMacCharCodes, typeChar, NULL, sizeof(character), NULL, &character);
			GetEventParameter(event, kEventParamKeyModifiers, typeUInt32, NULL, sizeof(modifiers), NULL, &modifiers);
			if (_HIControlsHandleButtonKey(focus, modifiers, character))
				return noErr;
		}
#endif
		return result;
	}

	// The mouse
	CGEventRef cgEvent = CopyEventCGEvent(event);

	if (!cgEvent)
		return eventNotHandledErr;

	WindowRef window = windowForCGSWindow((CGSWindowID) CGEventGetIntegerValueField(cgEvent, kCGMouseEventWindowUnderMousePointer));
	CGPoint location = CGEventGetLocation(cgEvent);
	CFRelease(cgEvent);

#if !__LP64__
	_HITrackMouseRegions(window, location, GetEventTime(event));
	_HIUpdateViewTrackingAreas(window, location, GetEventTime(event));
	if (window && !IsValidWindowPtr(window))
		window = NULL;
#endif
	if (kind != kEventMouseDown && g_mouseGrab && IsValidWindowPtr(g_mouseGrab))
		window = g_mouseGrab;
	if (!window)
		return eventNotHandledErr;

	// The other windows of the application take no clicks while a window is application modal
	if (g_appModalWindow && window != g_appModalWindow)
	{
		if (kind == kEventMouseDown && IsValidWindowPtr(g_appModalWindow))
			SelectWindow(g_appModalWindow);
		return noErr;
	}

	// A window with a sheet takes no clicks: the sheet is window modal
	WindowRef sheet = sheetOf(window);

	if (sheet && sheet->visible)
	{
		if (kind == kEventMouseDown)
			SelectWindow(window);
		return noErr;
	}

	if (kind == kEventMouseDown)
	{
		if (!g_eventManagerMouse && !window->active && canActivate(window) && !(window->attributes & kWindowIgnoreClicksAttribute))
			SelectWindow(window);

		// A click in the menu strip is not for the window: the application's handlers come next, and the
		// standard one tracks the menus (see _HIHandleMenuBarMouseDown())
		Rect strip = stripOf(window);

		if (window->stripHeight && pointInRect(&strip, (Point) { (short) location.y, (short) location.x }))
			return eventNotHandledErr;
		g_mouseGrab = window;
	}
	else if (kind == kEventMouseUp)
		g_mouseGrab = NULL;

	HIPoint inWindow = { location.x - window->content.left, location.y - window->content.top };
	WindowPartCode part = inContent;

	SetEventParameter(event, kEventParamWindowRef, typeWindowRef, sizeof(window), &window);
	SetEventParameter(event, kEventParamWindowPartCode, typeWindowPartCode, sizeof(part), &part);
	SetEventParameter(event, kEventParamWindowMouseLocation, typeHIPoint, sizeof(inWindow), &inWindow);

	// Only the window's own handlers: the application's come next in the dispatcher's chain
	OSStatus result = SendEventToEventTargetWithOptions(event, window->target, kEventTargetDontPropagate);

	if (result == eventNotHandledErr && kind == kEventMouseDown)
	{
		// Nobody wanted the click: it is a click in the content region, for the handlers of that
		Point global = { (short) location.y, (short) location.x };
		UInt32 modifiers = 0;
		EventMouseButton button = kEventMouseButtonPrimary;
		UInt32 clicks = 1;

		GetEventParameter(event, kEventParamKeyModifiers, typeUInt32, NULL, sizeof(modifiers), NULL, &modifiers);
		GetEventParameter(event, kEventParamMouseButton, typeMouseButton, NULL, sizeof(button), NULL, &button);
		GetEventParameter(event, kEventParamClickCount, typeUInt32, NULL, sizeof(clicks), NULL, &clicks);

		EventRef click = createWindowEvent(window, kEventWindowClickContentRgn);

		if (click)
		{
			SetEventParameter(click, kEventParamMouseLocation, typeQDPoint, sizeof(global), &global);
			SetEventParameter(click, kEventParamKeyModifiers, typeUInt32, sizeof(modifiers), &modifiers);
			SetEventParameter(click, kEventParamMouseButton, typeMouseButton, sizeof(button), &button);
			SetEventParameter(click, kEventParamClickCount, typeUInt32, sizeof(clicks), &clicks);
		}
		result = sendWindowEventRef(window, click);
	}
	return result;
}

#pragma mark Menu strips

// Whether a window of the classic environment has a window definition function of the program's own: one of its 'WDEF' resources
// (a window definition ID of its own), or one it stored in the window's record (windowDefProc, _HIWindowSetProgramDefinition). On a Mac
// that function decides the window's shape and its frame (Inside Macintosh: Macintosh Toolbox Essentials, Window Manager, "Writing Your
// Own Window Definition Function"), and a program uses one for the windows that are not the document windows of the system: palettes,
// floating windows, windows of a look of its own. It is not a document window of the system, so it does not carry the menu bar.
static bool classicOwnDefinition(WindowRef window)
{
	return window->classic && (window->defProc || window->programDefinition);
}

// Whether the window can carry the menu bar as a strip: a document window with the in-window menu attribute and
// a title bar on top (as AppKit's +hasMainMenuForStyleMask: asks for a titled window, with no side title bar). It
// carries it while the strips are wanted, and with the strip in the main window only, while it is the main window
// (see stripMainWindow).
static bool windowCanCarryStrip(WindowRef window)
{
	// (the classic screen has its menu bar along the top of the screen)
	return !window->screen && (window->attributes & kWindowInWindowMenuAttribute) && hasTitleBar(window) &&
		!(window->attributes & kWindowSideTitlebarAttribute) && !classicOwnDefinition(window);
}

enum { kStripHeight = 22 };

// The number of windows of the application, with the lock held
static int windowCountLocked(void)
{
	int count = 0;

	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
		count++;
	return count;
}

// Whether the window is shown and could carry the strip, with the lock held
static bool canCarryShownStripLocked(WindowRef window)
{
	return window->visible && !window->collapsed && windowCanCarryStrip(window);
}

// With the strip in the main window only: the window that carries it. The main window of a Carbon application is its
// active window (ActiveNonFloatingWindow: Window Manager Reference, and Apple's Window Programming Guide on main and key
// windows). While the active window cannot carry the strip (a dialog, or there is none) the window that was the main
// window most recently and could carry it keeps it, as long as it is shown; a window of another framework of the process
// that was made main more recently takes it (_HIMenuStripGoesToMainWindow). NULL when no window of this framework
// carries it.
static WindowRef stripMainWindow(bool wanted)
{
	WindowRef chosen = g_stripMainChosen;
	bool madeMain = false;
	WindowRef found = NULL;

	g_stripMainChosen = NULL;
	if (!wanted)
	{
		_HIMenuStripGoesToMainWindow(false, false);
		return NULL;
	}

	WindowRef active = ActiveNonFloatingWindow();

	pthread_mutex_lock(&g_lock);
	// The window made main since the last check, or else an active window that was never numbered (it was made main while there
	// was no menu bar to show)
	if (!(chosen && isLive(chosen) && canCarryShownStripLocked(chosen)))
		chosen = active && isLive(active) && canCarryShownStripLocked(active) && active->stripMainSeq == 0 ? active : NULL;
	if (chosen)
	{
		if (chosen->stripMainSeq != g_stripMainSeq || g_stripMainSeq == 0)
			chosen->stripMainSeq = ++g_stripMainSeq;
		madeMain = true;
	}
	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
	{
		if (w->stripMainSeq && canCarryShownStripLocked(w) && (!found || w->stripMainSeq > found->stripMainSeq))
			found = w;
	}
	pthread_mutex_unlock(&g_lock);
	return _HIMenuStripGoesToMainWindow(found != NULL, madeMain) ? found : NULL;
}

bool _HIWindowsUpdateStrips(void)
{
	bool wanted = _HIMenuStripsWanted();
	bool mainOnly = _HIMenuStripsMainWindowOnly();
	WindowRef mainWindow = mainOnly ? stripMainWindow(wanted) : NULL;
	int count = 0;

	pthread_mutex_lock(&g_lock);
	WindowRef* change = calloc(windowCountLocked() + 1, sizeof(WindowRef));

	for (struct OpaqueWindowPtr* w = g_windows; change && w; w = w->next)
	{
		bool carries = wanted && windowCanCarryStrip(w) && (!mainOnly || w == mainWindow);

		if (carries != (w->stripHeight != 0))
			change[count++] = w;
	}
	pthread_mutex_unlock(&g_lock);

	for (int i = 0; i < count; i++)
	{
		WindowRef window = change[i];

		if (!IsValidWindowPtr(window))
			continue;
		Rect content = window->content;

		window->stripResizePending = !window->screen && !window->clamped;
		window->stripStaleSize = CGSizeMake(content.right - content.left, content.bottom - content.top + window->stripHeight);
		window->stripResizeRetries = 1;
		window->stripHeight = (wanted && windowCanCarryStrip(window) && (!mainOnly || window == mainWindow)) ? kStripHeight : 0;

		// The window system's window changes with the strip, not the content: it is put where it
		// was, and everything in the content is drawn again (it moved in the window system's window)

		window->stripMoving = true;
		applyBounds(window, &content, 0);
		window->stripMoving = false;
		// the structure region of the record has the strip or not (a program reads strucRgn)
		syncRecord(window);

		Rect all = { 0, 0, content.bottom - content.top, content.right - content.left };
		RgnHandle rect = NewRgn();

		RectRgn(rect, &all);
		UnionRgn(window->updateRegion, rect, window->updateRegion);
		DisposeRgn(rect);
		if (window->visible)
			scheduleUpdate(window);
	}
	free(change);
	return count > 0;
}

// The classic layer saw the program store a window definition function of its own in the window's record (windowDefProc), or the one
// the window was made with again (own false): see classicOwnDefinition. proc calls the function that is stored (NULL when there is
// none to call), with the variation code of the field, or -1 to keep the window's.
void _HIWindowSetProgramDefinition(WindowRef window, Boolean own, HIClassicWindowDefProc proc, SInt16 variation)
{
	if (!IsValidWindowPtr(window))
		return;

	bool changed = window->programDefinition != (bool) own;

	window->programDefinition = own;
#ifndef __LP64__
	if (!window->definitionObject && (window->defStored || (own && proc)))
		useStoredDefinition(window, own ? proc : NULL, variation);
#endif
	if (changed)
		_HIMenuBarChanged();
}

bool _HIWindowsAnyStripVisible(void)
{
	bool any = false;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
	{
		if (w->stripHeight && w->visible && !w->collapsed)
		{
			any = true;
			break;
		}
	}
	pthread_mutex_unlock(&g_lock);
	return any;
}

void _HIWindowsForEachStrip(void (*callback)(WindowRef window, CGRect strip, void* context), void* context)
{
	int count = 0;

	pthread_mutex_lock(&g_lock);

	int capacity = windowCountLocked() + 1;
	WindowRef* windows = calloc(capacity, sizeof(WindowRef));
	CGRect* strips = calloc(capacity, sizeof(CGRect));

	for (struct OpaqueWindowPtr* w = g_windows; windows && strips && w; w = w->next)
	{
		if (w->stripHeight && w->visible && !w->collapsed)
		{
			Rect strip = stripOf(w);

			windows[count] = w;
			strips[count++] = CGRectMake(strip.left, strip.top, strip.right - strip.left, strip.bottom - strip.top);
		}
	}
	pthread_mutex_unlock(&g_lock);
	for (int i = 0; i < count; i++)
	{
		if (IsValidWindowPtr(windows[i]))
			callback(windows[i], strips[i], context);
	}
	free(windows);
	free(strips);
}

bool _HIWindowsStripAtPoint(CGPoint point, CGRect* strip)
{
	Point where = { (short) point.y, (short) point.x };
	bool found = false;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
	{
		if (!w->visible || w->collapsed)
			continue;

		Rect structure = hostStructureOf(w);

		if (!pointInRect(&structure, where))
			continue;

		// The window that has the point in its frame is the one that decides
		Rect rect = stripOf(w);

		if (w->stripHeight && pointInRect(&rect, where))
		{
			found = true;
			if (strip)
				*strip = CGRectMake(rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top);
		}
		break;
	}
	pthread_mutex_unlock(&g_lock);
	return found;
}

void _HIWindowDrawStrip(WindowRef window, CGImageRef image)
{
	if (IsValidWindowPtr(window) && window->stripHeight && window->visible)
	{
		CGRect strip = CGRectMake(0, 0, CGImageGetWidth(image), CGImageGetHeight(image));
		CGPoint place;

		if (!clipToHostWindow(window, &strip, &place))
			return;
		if (!CGRectEqualToRect(strip, CGRectMake(0, 0, CGImageGetWidth(image), CGImageGetHeight(image))))
		{
			CGImageRef piece = CGImageCreateWithImageInRect(image, strip);

			if (piece)
			{
				_CGSWindowDrawImage(connection(), window->cgsWindow, piece, place);
				CGImageRelease(piece);
			}
			return;
		}
		_CGSWindowDrawImage(connection(), window->cgsWindow, image, place);
	}
}

#pragma mark Other

// Shows, hides, moves or resizes the window. There is no animation: the effect is not used.
OSStatus TransitionWindowWithOptions(WindowRef window, WindowTransitionEffect effect, WindowTransitionAction action,
	const HIRect* bounds, Boolean async, TransitionWindowOptions* options)
{
	Rect structure;

	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (action < kWindowShowTransitionAction || action > kWindowResizeTransitionAction)
		return paramErr;
	if (action == kWindowMoveTransitionAction || action == kWindowResizeTransitionAction)
	{
		if (!bounds)
			return paramErr;
		structure = (Rect) { (short) bounds->origin.y, (short) bounds->origin.x,
			(short) (bounds->origin.y + bounds->size.height), (short) (bounds->origin.x + bounds->size.width) };
	}

	sendWindowEvent(window, kEventWindowTransitionStarted);

	OSStatus status = noErr;

	switch (action)
	{
		case kWindowShowTransitionAction:
			ShowWindow(window);
			break;
		case kWindowHideTransitionAction:
			HideWindow(window);
			break;
		case kWindowMoveTransitionAction:
			status = MoveWindowStructure(window, structure.left, structure.top);
			break;
		case kWindowResizeTransitionAction:
			status = SetWindowBounds(window, kWindowStructureRgn, &structure);
			break;
	}
	if (IsValidWindowPtr(window))
		sendWindowEvent(window, kEventWindowTransitionCompleted);
	return status;
}

OSStatus TransitionWindow(WindowRef window, WindowTransitionEffect effect, WindowTransitionAction action, const Rect* rect)
{
	HIRect bounds = CGRectZero;

	if (rect)
		bounds = CGRectMake(rect->left, rect->top, rect->right - rect->left, rect->bottom - rect->top);
	return TransitionWindowWithOptions(window, effect, action, rect ? &bounds : NULL, false, NULL);
}

#pragma mark Screens and zooming

// The display that has the largest part of the rectangle (the main one when none has any of it)
static CGRect greatestAreaDisplay(const Rect* r)
{
	CGRect wanted = CGRectMake(r->left, r->top, r->right - r->left, r->bottom - r->top);
	CGRect best = CGDisplayBounds(CGMainDisplayID());
	CGDirectDisplayID displays[16];
	uint32_t count = 0;
	CGFloat area = 0;

	if (CGGetActiveDisplayList(16, displays, &count) != kCGErrorSuccess)
		return best;
	for (uint32_t i = 0; i < count; i++)
	{
		CGRect bounds = CGDisplayBounds(displays[i]);
		CGRect common = CGRectIntersection(bounds, wanted);

		if (!CGRectIsNull(common) && common.size.width * common.size.height > area)
		{
			area = common.size.width * common.size.height;
			best = bounds;
		}
	}
	return best;
}

static Rect rectOfDisplay(CGRect display)
{
	return (Rect) { (short) display.origin.y, (short) display.origin.x, (short) (display.origin.y + display.size.height),
		(short) (display.origin.x + display.size.width) };
}

// The part of a display that windows are placed in: below the menu bar on the main one
static Rect availableOfDisplay(CGRect display)
{
	Rect area = rectOfDisplay(display);
	short bar = GetMBarHeight();

	if (bar && CGRectEqualToRect(display, CGDisplayBounds(CGMainDisplayID())))
		area.top += bar + 1;
	return area;
}

#ifndef __LP64__
// The part of the screen of a device (the main one for NULL) that windows can be put in: below the menu bar and a line
// under it (there is no Dock here to leave room for). Observed on Mojave 10.14.4 i386: NULL answers as the main device.
OSStatus GetAvailableWindowPositioningBounds(GDHandle device, Rect* availableRect)
{
	if (!availableRect)
		return paramErr;
	if (!device)
		device = GetMainDevice();
	if (!device || !*device)
		return paramErr;

	*availableRect = availableOfDisplay(greatestAreaDisplay(&(*device)->gdRect));
	return noErr;
}
#endif

OSStatus GetWindowGreatestAreaDevice(WindowRef window, WindowRegionCode region, void* outDevice, Rect* outDeviceRect)
{
	Rect bounds;
	OSStatus status = GetWindowBounds(window, region, &bounds);

	if (status != noErr)
		return status;

	Rect device = rectOfDisplay(greatestAreaDisplay(&bounds));

	if (outDeviceRect)
		*outDeviceRect = device;
#ifndef __LP64__
	if (outDevice)
	{
		GDHandle found = GetMainDevice();

		for (GDHandle d = GetDeviceList(); d; d = GetNextDevice(d))
		{
			if ((*d)->gdRect.left == device.left && (*d)->gdRect.top == device.top)
			{
				found = d;
				break;
			}
		}
		*(GDHandle*) outDevice = found;
	}
#else
	if (outDevice)
		*(void**) outDevice = NULL;
#endif
	return noErr;
}

// Moves a range of the given length the least that puts it between low and high (at low if it does not fit)
static short keepInside(short start, int length, short low, short high)
{
	if (start + length > high)
		start = (short) (high - length);
	return start < low ? low : start;
}

// The content of the standard state for an ideal content size: that size as far as the screen with the largest part
// of the window has room for it, moved as little as possible
static Rect idealContentOf(WindowRef window, Point ideal)
{
	Rect area = availableOfDisplay(greatestAreaDisplay(&window->content));
	Rect frame = frameOfWindow(window);
	int width = MIN(ideal.h, area.right - area.left - frame.left - frame.right);
	int height = MIN(ideal.v, area.bottom - area.top - frame.top - frame.bottom);
	short left = keepInside(window->content.left - frame.left, width + frame.left + frame.right, area.left, area.right) + frame.left;
	short top = keepInside(window->content.top - frame.top, height + frame.top + frame.bottom, area.top, area.bottom) + frame.top;

	return (Rect) { top, left, (short) (top + height), (short) (left + width) };
}

static bool isAtStandard(WindowRef window, const Rect* standard)
{
	if (EqualRect(&window->content, standard))
		return true;
	// A window system that does not let a program place a window keeps the origin it gave
	return window->zoomedOut && window->content.right - window->content.left == standard->right - standard->left &&
		window->content.bottom - window->content.top == standard->bottom - standard->top;
}

Boolean IsWindowInStandardState(WindowRef window, const Point* idealSize, Rect* outStandardState)
{
	if (!IsValidWindowPtr(window))
		return false;

	Rect standard = idealSize ? idealContentOf(window, *idealSize) : standardContentOf(window);

	if (outStandardState)
		*outStandardState = standard;
	return idealSize ? isAtStandard(window, &standard) : inStandardState(window);
}

OSStatus ZoomWindowIdeal(WindowRef window, WindowPartCode part, Point* idealSize)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!idealSize || (part != inZoomIn && part != inZoomOut))
		return paramErr;

	if (part == inZoomOut)
	{
		if (idealSize->h <= 0 || idealSize->v <= 0)
			return paramErr;

		Rect standard = idealContentOf(window, *idealSize);

		if (!isAtStandard(window, &standard))
		{
			window->userContent = window->content;
			moveForZoom(window, &standard, true);
		}
	}
	else
	{
		Rect user = window->userContent;

		moveForZoom(window, &user, false);
	}
	idealSize->h = window->content.right - window->content.left;
	idealSize->v = window->content.bottom - window->content.top;
	return noErr;
}

OSStatus ConstrainWindowToScreen(WindowRef window, WindowRegionCode region, WindowConstrainOptions options,
	const Rect* screenRect, Rect* outStructure)
{
	Rect bounds;
	OSStatus status = GetWindowBounds(window, region, &bounds);

	if (status != noErr)
		return status;

	Rect screen = screenRect ? *screenRect : availableOfDisplay(greatestAreaDisplay(&bounds));
	Rect structure = structureOf(window);
	int width = bounds.right - bounds.left, height = bounds.bottom - bounds.top;
	int screenWidth = screen.right - screen.left, screenHeight = screen.bottom - screen.top;
	bool partial = bounds.right > screen.left && bounds.left < screen.right && bounds.bottom > screen.top && bounds.top < screen.bottom;

	if (!((options & kWindowConstrainAllowPartial) && partial))
	{
		int dx = 0, dy = 0, dw = 0, dh = 0;
		bool fits = width <= screenWidth && height <= screenHeight;

		if (!fits && (options & kWindowConstrainMayResize))
		{
			dw = MAX(0, width - screenWidth);
			dh = MAX(0, height - screenHeight);
			fits = true;
		}
		if (fits || (options & kWindowConstrainMoveRegardlessOfFit))
		{
			dx = keepInside(bounds.left, width - dw, screen.left, screen.right) - bounds.left;
			dy = keepInside(bounds.top, height - dh, screen.top, screen.bottom) - bounds.top;
		}
		structure.left += dx;
		structure.top += dy;
		structure.right += dx - dw;
		structure.bottom += dy - dh;
		if (!(options & kWindowConstrainCalcOnly) && (dx || dy || dw || dh))
		{
			status = SetWindowBounds(window, kWindowStructureRgn, &structure);
			if (status != noErr)
				return status;
		}
	}
	if (outStructure)
		*outStructure = structure;
	return noErr;
}

#pragma mark Alpha and modified state

OSStatus SetWindowAlpha(WindowRef window, CGFloat alpha)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	window->alpha = alpha < 0 ? 0 : alpha > 1 ? 1 : alpha;
	if (window->cgsWindow)
		CGSSetWindowAlpha(connection(), window->cgsWindow, (float) window->alpha);
	return noErr;
}

OSStatus GetWindowAlpha(WindowRef window, CGFloat* outAlpha)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!outAlpha)
		return paramErr;
	*outAlpha = window->alpha;
	return noErr;
}

// The window system has no mark for unsaved changes on its title bars, so the state is only kept
OSStatus SetWindowModified(WindowRef window, Boolean modified)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	window->modified = modified;
	return noErr;
}

Boolean IsWindowModified(WindowRef window)
{
	return IsValidWindowPtr(window) && window->modified;
}

#pragma mark Proxy icons

static void freeProxy(WindowRef window)
{
	struct WindowProxy* proxy = window->proxy;

	if (!proxy)
		return;
	if (proxy->alias)
		DisposeHandle((Handle) proxy->alias);
	if (proxy->icon)
		ReleaseIconRef(proxy->icon);
	free(proxy);
	window->proxy = NULL;
}

// The proxy of the window with what stood for its file before taken away (the icon stays)
static struct WindowProxy* newProxy(WindowRef window)
{
	struct WindowProxy* proxy = window->proxy;

	if (!proxy)
		return window->proxy = calloc(1, sizeof(*proxy));
	if (proxy->alias)
		DisposeHandle((Handle) proxy->alias);
	proxy->alias = NULL;
	return proxy;
}

OSStatus SetWindowProxyCreatorAndType(WindowRef window, OSType creator, OSType type, SInt16 volume)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;

	struct WindowProxy* proxy = newProxy(window);

	if (!proxy)
		return memFullErr;
	proxy->kind = kProxyCreatorAndType;
	proxy->creator = creator;
	proxy->type = type;
	proxy->volume = volume;
	return noErr;
}

#ifndef __LP64__
OSStatus SetWindowProxyFSSpec(WindowRef window, const FSSpec* file)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!file)
		return paramErr;

	struct WindowProxy* proxy = newProxy(window);

	if (!proxy)
		return memFullErr;
	proxy->kind = kProxyFSSpec;
	proxy->spec = *file;
	return noErr;
}
#endif

OSStatus HIWindowSetProxyFSRef(WindowRef window, const FSRef* ref)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!ref)
		return paramErr;

	struct WindowProxy* proxy = newProxy(window);

	if (!proxy)
		return memFullErr;
	proxy->kind = kProxyFSRef;
	proxy->ref = *ref;
	return noErr;
}

OSStatus SetWindowProxyAlias(WindowRef window, AliasHandle alias)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!alias)
		return paramErr;

	Handle copy = (Handle) alias;
	OSStatus status = HandToHand(&copy);

	if (status != noErr)
		return status;

	struct WindowProxy* proxy = newProxy(window);

	if (!proxy)
	{
		DisposeHandle(copy);
		return memFullErr;
	}
	proxy->kind = kProxyAlias;
	proxy->alias = (AliasHandle) copy;
	return noErr;
}

// The proxy of the window that stands for a file
static OSStatus fileProxyOf(WindowRef window, struct WindowProxy** outProxy)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!window->proxy || window->proxy->kind == kProxyCreatorAndType)
		return errWindowDoesNotHaveProxy;
	*outProxy = window->proxy;
	return noErr;
}

#ifndef __LP64__
OSStatus GetWindowProxyFSSpec(WindowRef window, FSSpec* outFile)
{
	struct WindowProxy* proxy;
	OSStatus status = fileProxyOf(window, &proxy);
	Boolean changed;

	if (status != noErr)
		return status;
	if (!outFile)
		return paramErr;
	switch (proxy->kind)
	{
		case kProxyFSRef:
			return FSGetCatalogInfo(&proxy->ref, kFSCatInfoNone, NULL, NULL, outFile, NULL);
		case kProxyAlias:
			return ResolveAlias(NULL, proxy->alias, outFile, &changed);
		default:
			*outFile = proxy->spec;
			return noErr;
	}
}
#endif

#ifndef __LP64__
OSStatus TrackWindowProxyDrag(WindowRef window, Point startPt)
{
	RgnHandle outline = NewRgn();
	if (!outline)
		return memFullErr;
	DragRef drag;
	OSStatus status = BeginWindowProxyDrag(window, &drag, outline);
	if (status == noErr)
	{
		// The window keeps the drag: hold it while the application's drag handlers run
		RetainWindow(window);
		SetRectRgn(outline, startPt.h - 8, startPt.v - 8, startPt.h + 8, startPt.v + 8);
		status = TrackWindowProxyFromExistingDrag(window, startPt, drag, outline);
		EndWindowProxyDrag(window, drag);
		ReleaseWindow(window);
	}
	DisposeRgn(outline);
	return status;
}

#endif

#ifndef __LP64__
// A Command-click in the title of a window asks for its path menu (Window Manager Reference,
// IsWindowPathSelectClick and WindowPathSelect)
Boolean IsWindowPathSelectClick(WindowRef window, const EventRecord* event)
{
	WindowRef hit = NULL;

	if (!IsValidWindowPtr(window) || !event || event->what != mouseDown || !(event->modifiers & cmdKey))
		return false;

	WindowPartCode part = FindWindow(event->where, &hit);

	return hit == window && (part == inDrag || part == inProxyIcon);
}

// The default menu lists the file of the window's proxy and the folders that hold it, the file first;
// choosing one opens it in the Finder
static OSStatus windowPathMenu(WindowRef window, MenuRef* outMenu, CFMutableArrayRef urls)
{
	FSRef ref;
	OSStatus status = HIWindowGetProxyFSRef(window, &ref);
	CFURLRef url;

	if (status != noErr)
		return status;
	url = CFURLCreateFromFSRef(NULL, &ref);
	if (!url)
		return fnfErr;
	status = CreateNewMenu(32000, 0, outMenu);
	while (status == noErr && url)
	{
		CFStringRef name = CFURLCopyLastPathComponent(url);
		CFStringRef path = CFURLCopyFileSystemPath(url, kCFURLPOSIXPathStyle);
		CFURLRef parent = NULL;

		if (name)
			status = AppendMenuItemTextWithCFString(*outMenu, name, 0, 0, NULL);
		CFArrayAppendValue(urls, url);
		if (path && !CFEqual(path, CFSTR("/")))
			parent = CFURLCreateCopyDeletingLastPathComponent(NULL, url);
		if (name)
			CFRelease(name);
		if (path)
			CFRelease(path);
		CFRelease(url);
		url = parent;
	}
	if (url)
		CFRelease(url);
	return status;
}

OSStatus WindowPathSelect(WindowRef window, MenuRef menu, SInt32* outMenuResult)
{
	MenuRef path = NULL;
	CFMutableArrayRef urls = NULL;

	if (outMenuResult)
		*outMenuResult = 0;
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!menu)
	{
		urls = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);

		OSStatus status = windowPathMenu(window, &path, urls);

		if (status != noErr)
		{
			if (path)
				DisposeMenu(path);
			CFRelease(urls);
			return status;
		}
		menu = path;
	}

	// The menu is shown over the title, in the menu list only while it is tracked
	Boolean insert = GetMenuHandle(GetMenuID(menu)) != menu;

	if (insert)
		InsertMenu(menu, kInsertHierarchicalMenu);

	long choice = PopUpMenuSelect(menu, window->content.top - 22, (window->content.left + window->content.right) / 2 - 50, 0);

	if (insert)
		DeleteMenu(GetMenuID(menu));
	if (path)
	{
		CFIndex item = choice & 0xffff;

		FSRef ref;

		if ((choice >> 16) != 0 && item >= 1 && item <= CFArrayGetCount(urls)
			&& CFURLGetFSRef(CFArrayGetValueAtIndex(urls, item - 1), &ref))
			LSOpenFSRef(&ref, NULL);
		DisposeMenu(path);
		CFRelease(urls);
	}
	else if (outMenuResult)
		*outMenuResult = choice;
	return noErr;
}
#endif

OSStatus HIWindowGetProxyFSRef(WindowRef window, FSRef* outRef)
{
	struct WindowProxy* proxy;
	OSStatus status = fileProxyOf(window, &proxy);
	Boolean changed;

	if (status != noErr)
		return status;
	if (!outRef)
		return paramErr;
	switch (proxy->kind)
	{
#ifndef __LP64__
		case kProxyFSSpec:
			return FSpMakeFSRef(&proxy->spec, outRef);
#endif
		case kProxyAlias:
			return FSResolveAlias(NULL, proxy->alias, outRef, &changed);
		default:
			*outRef = proxy->ref;
			return noErr;
	}
}

// The alias that is returned is the caller's
OSStatus GetWindowProxyAlias(WindowRef window, AliasHandle* outAlias)
{
	struct WindowProxy* proxy;
	OSStatus status = fileProxyOf(window, &proxy);

	if (status != noErr)
		return status;
	if (!outAlias)
		return paramErr;
	switch (proxy->kind)
	{
#ifndef __LP64__
		case kProxyFSSpec:
			return NewAlias(NULL, &proxy->spec, outAlias);
#endif
		case kProxyFSRef:
			return FSNewAlias(NULL, &proxy->ref, outAlias);
		default:
		{
			Handle copy = (Handle) proxy->alias;

			status = HandToHand(&copy);
			if (status == noErr)
				*outAlias = (AliasHandle) copy;
			return status;
		}
	}
}

OSStatus SetWindowProxyIcon(WindowRef window, IconRef icon)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!icon)
		return paramErr;
	if (!window->proxy && !newProxy(window))
		return memFullErr;
	AcquireIconRef(icon);
	if (window->proxy->icon)
		ReleaseIconRef(window->proxy->icon);
	window->proxy->icon = icon;
	return noErr;
}

OSStatus GetWindowProxyIcon(WindowRef window, IconRef* outIcon)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!outIcon)
		return paramErr;
	if (!window->proxy || !window->proxy->icon)
		return errWindowDoesNotHaveProxy;
	AcquireIconRef(window->proxy->icon);
	*outIcon = window->proxy->icon;
	return noErr;
}

OSStatus RemoveWindowProxy(WindowRef window)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!window->proxy)
		return errWindowDoesNotHaveProxy;
	freeProxy(window);
	return noErr;
}

#pragma mark Sheets and drawers

// The sheet that is on the window, or NULL
static WindowRef sheetOf(WindowRef window)
{
	WindowRef sheet = NULL;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w && !sheet; w = w->next)
	{
		if (w->sheetParent == window)
			sheet = w;
	}
	pthread_mutex_unlock(&g_lock);
	return sheet;
}

// The sheets and drawers that belong to the window
static int attachedTo(WindowRef window, WindowRef* list, int max)
{
	int count = 0;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w && count < max; w = w->next)
	{
		if (w->sheetParent == window || w->drawerParent == window)
			list[count++] = w;
	}
	pthread_mutex_unlock(&g_lock);
	return count;
}

static bool drawerIsOut(WindowRef drawer)
{
	return drawer->drawerState == kWindowDrawerOpen || drawer->drawerState == kWindowDrawerClosing;
}

// A sheet hangs from the top of its parent's content, centered
static void layoutSheet(WindowRef sheet)
{
	const Rect* parent = &sheet->sheetParent->content;
	int width = sheet->content.right - sheet->content.left, height = sheet->content.bottom - sheet->content.top;
	short left = (short) (parent->left + (parent->right - parent->left - width) / 2);
	Rect place = { parent->top, left, (short) (parent->top + height), (short) (left + width) };

	applyBounds(sheet, &place, 0);
}

// A drawer lies against an edge of its parent's frame, as long as that edge less the offsets
static void layoutDrawer(WindowRef drawer)
{
	Rect outer = structureOf(drawer->drawerParent);
	Rect inner = drawer->drawerParent->content;
	int width = drawer->content.right - drawer->content.left, height = drawer->content.bottom - drawer->content.top;
	short leading = (short) drawer->drawerLeading, trailing = (short) drawer->drawerTrailing;
	Rect place;

	if (drawer->drawerEdge == kWindowEdgeLeft || drawer->drawerEdge == kWindowEdgeRight)
	{
		place.top = inner.top + leading;
		place.bottom = inner.bottom - trailing;
		place.left = (short) (drawer->drawerEdge == kWindowEdgeLeft ? outer.left - width : outer.right);
		place.right = (short) (place.left + width);
	}
	else
	{
		place.left = inner.left + leading;
		place.right = inner.right - trailing;
		place.top = (short) (drawer->drawerEdge == kWindowEdgeTop ? outer.top - height : outer.bottom);
		place.bottom = (short) (place.top + height);
	}
	applyBounds(drawer, &place, 0);
}

static void layoutAttached(WindowRef window)
{
	WindowRef list[8];
	int count = attachedTo(window, list, 8);

	for (int i = 0; i < count; i++)
	{
		if (list[i]->sheetParent)
			layoutSheet(list[i]);
		else if (drawerIsOut(list[i]))
			layoutDrawer(list[i]);
	}
}

// A sheet or a drawer has no frame of the window system while it is attached
static void setAttachedStyle(WindowRef window, bool attached, WindowClass levelClass)
{
	uint32_t style;

	if (!window->cgsWindow || styleOfWindow(window->windowClass, window->attributes, &style) != noErr)
		return;
	_CGSWindowSetStyle(connection(), window->cgsWindow, attached ? style | kCGSWindowStyleBorderless : style);
	CGSSetWindowLevel(connection(), window->cgsWindow, levelOfClass(levelClass));
}

// An event of a sheet or a drawer goes to it, to its parent and to the application. userCanceledErr from any of
// them asks for the change not to happen (for the events that come before it).
static OSStatus sendAttachedEvent(WindowRef window, WindowRef parent, UInt32 kind)
{
	EventTargetRef targets[] = { window->target, parent->target, GetApplicationEventTarget() };
	OSStatus result = noErr;

	for (int i = 0; i < 3; i++)
	{
		EventRef event = createWindowEvent(window, kind);

		if (!event)
			return memFullErr;
		if (SendEventToEventTargetWithOptions(event, targets[i], kEventTargetDontPropagate) == userCanceledErr)
			result = userCanceledErr;
		ReleaseEvent(event);
	}
	return result;
}

static void detachSheet(WindowRef sheet)
{
	sheet->sheetParent = NULL;
	setAttachedStyle(sheet, false, sheet->windowClass);
	if (sheet->cgsWindow)
		_CGSWindowSetOwner(connection(), sheet->cgsWindow, 0);
	sheet->ownerWindow = NULL;
}

OSStatus ShowSheetWindow(WindowRef sheet, WindowRef parent)
{
	if (!IsValidWindowPtr(sheet) || !IsValidWindowPtr(parent))
		return errInvalidWindowPtr;
	if ((sheet->windowClass != kSheetWindowClass && sheet->windowClass != kSheetAlertWindowClass) || sheet == parent ||
		sheet->sheetParent || sheetOf(parent))
		return paramErr;
	if (sendAttachedEvent(sheet, parent, kEventWindowSheetOpening) == userCanceledErr)
		return userCanceledErr;

	sheet->sheetParent = parent;
	setAttachedStyle(sheet, true, parent->windowClass);
	layoutSheet(sheet);
	ShowWindow(sheet);
	SelectWindow(sheet);
	sendAttachedEvent(sheet, parent, kEventWindowSheetOpened);
	return noErr;
}

OSStatus HideSheetWindow(WindowRef sheet)
{
	if (!IsValidWindowPtr(sheet))
		return errInvalidWindowPtr;

	WindowRef parent = sheet->sheetParent;

	if (!parent)
		return paramErr;
	if (sendAttachedEvent(sheet, parent, kEventWindowSheetClosing) == userCanceledErr)
		return userCanceledErr;
	HideWindow(sheet);
	detachSheet(sheet);
	if (IsValidWindowPtr(parent))
	{
		sendAttachedEvent(sheet, parent, kEventWindowSheetClosed);
		if (parent->visible)
			SelectWindow(parent);
	}
	return noErr;
}

OSStatus DetachSheetWindow(WindowRef sheet)
{
	if (!IsValidWindowPtr(sheet))
		return errInvalidWindowPtr;
	if (!sheet->sheetParent)
		return paramErr;
	detachSheet(sheet);
	return noErr;
}

OSStatus GetSheetWindowParent(WindowRef sheet, WindowRef* outParent)
{
	if (!IsValidWindowPtr(sheet))
		return errInvalidWindowPtr;
	if (!outParent || !sheet->sheetParent)
		return paramErr;
	*outParent = sheet->sheetParent;
	return noErr;
}

static bool isDrawer(WindowRef window)
{
	return IsValidWindowPtr(window) && window->windowClass == kDrawerWindowClass;
}

static void cancelDrawerTimer(WindowRef drawer)
{
	if (drawer->drawerTimer)
		RemoveEventLoopTimer(drawer->drawerTimer);
	drawer->drawerTimer = NULL;
}

static void finishOpening(WindowRef drawer)
{
	cancelDrawerTimer(drawer);
	drawer->drawerState = kWindowDrawerOpen;
	setAttachedStyle(drawer, true, drawer->drawerParent->windowClass);
	layoutDrawer(drawer);
	ShowWindow(drawer);
	sendAttachedEvent(drawer, drawer->drawerParent, kEventWindowDrawerOpened);
}

static void finishClosing(WindowRef drawer)
{
	WindowRef parent = drawer->drawerParent;

	cancelDrawerTimer(drawer);
	drawer->drawerState = kWindowDrawerClosed;
	HideWindow(drawer);
	sendAttachedEvent(drawer, parent, kEventWindowDrawerClosed);
}

static void drawerTimerFired(EventLoopTimerRef timer, void* context)
{
	WindowRef drawer = context;

	if (drawer->drawerState == kWindowDrawerOpening)
		finishOpening(drawer);
	else if (drawer->drawerState == kWindowDrawerClosing)
		finishClosing(drawer);
}

// Whether a drawer of that edge is on the screen of its parent
static bool drawerHasRoom(WindowRef drawer, OptionBits edge)
{
	Rect outer = structureOf(drawer->drawerParent);
	Rect area = availableOfDisplay(greatestAreaDisplay(&outer));
	int width = drawer->content.right - drawer->content.left, height = drawer->content.bottom - drawer->content.top;

	switch (edge)
	{
		case kWindowEdgeLeft: return outer.left - width >= area.left;
		case kWindowEdgeRight: return outer.right + width <= area.right;
		case kWindowEdgeTop: return outer.top - height >= area.top;
		default: return outer.bottom + height <= area.bottom;
	}
}

static OptionBits oppositeEdge(OptionBits edge)
{
	return edge == kWindowEdgeLeft ? kWindowEdgeRight : edge == kWindowEdgeRight ? kWindowEdgeLeft :
		edge == kWindowEdgeTop ? kWindowEdgeBottom : kWindowEdgeTop;
}

static bool isEdge(OptionBits edge)
{
	return edge == kWindowEdgeTop || edge == kWindowEdgeLeft || edge == kWindowEdgeBottom || edge == kWindowEdgeRight;
}

OSStatus SetDrawerParent(WindowRef drawer, WindowRef parent)
{
	if (!isDrawer(drawer) || (parent && (!IsValidWindowPtr(parent) || parent == drawer)))
		return paramErr;
	if (drawer->drawerParent == parent)
		return noErr;
	if (drawer->drawerParent)
	{
		cancelDrawerTimer(drawer);
		drawer->drawerState = kWindowDrawerClosed;
		HideWindow(drawer);
		setAttachedStyle(drawer, false, drawer->windowClass);
		if (drawer->cgsWindow)
			_CGSWindowSetOwner(connection(), drawer->cgsWindow, 0);
		drawer->ownerWindow = NULL;
	}
	drawer->drawerParent = parent;
	return noErr;
}

WindowRef GetDrawerParent(WindowRef drawer)
{
	return isDrawer(drawer) ? drawer->drawerParent : NULL;
}

OSStatus SetDrawerPreferredEdge(WindowRef drawer, OptionBits edge)
{
	if (!isDrawer(drawer) || (edge != kWindowEdgeDefault && !isEdge(edge)))
		return paramErr;
	drawer->drawerPreferredEdge = edge;
	return noErr;
}

OptionBits GetDrawerPreferredEdge(WindowRef drawer)
{
	return isDrawer(drawer) ? drawer->drawerPreferredEdge : kWindowEdgeDefault;
}

OptionBits GetDrawerCurrentEdge(WindowRef drawer)
{
	return isDrawer(drawer) ? drawer->drawerEdge : kWindowEdgeDefault;
}

WindowDrawerState GetDrawerState(WindowRef drawer)
{
	return isDrawer(drawer) && drawer->drawerState ? drawer->drawerState : kWindowDrawerClosed;
}

OSStatus SetDrawerOffsets(WindowRef drawer, CGFloat leading, CGFloat trailing)
{
	if (!isDrawer(drawer))
		return paramErr;
	if (leading != kWindowOffsetUnchanged)
		drawer->drawerLeading = leading;
	if (trailing != kWindowOffsetUnchanged)
		drawer->drawerTrailing = trailing;
	if (drawer->drawerParent && drawerIsOut(drawer))
		layoutDrawer(drawer);
	return noErr;
}

OSStatus OpenDrawer(WindowRef drawer, OptionBits edge, Boolean async)
{
	if (!isDrawer(drawer) || !drawer->drawerParent || (edge != kWindowEdgeDefault && !isEdge(edge)))
		return paramErr;
	if (drawer->drawerState == kWindowDrawerOpen || drawer->drawerState == kWindowDrawerOpening)
		return noErr;
	if (edge == kWindowEdgeDefault)
		edge = drawer->drawerPreferredEdge != kWindowEdgeDefault ? drawer->drawerPreferredEdge : kWindowEdgeLeft;
	if (sendAttachedEvent(drawer, drawer->drawerParent, kEventWindowDrawerOpening) == userCanceledErr)
		return userCanceledErr;

	cancelDrawerTimer(drawer);
	drawer->drawerEdge = !drawerHasRoom(drawer, edge) && drawerHasRoom(drawer, oppositeEdge(edge)) ? oppositeEdge(edge) : edge;
	drawer->drawerState = kWindowDrawerOpening;
	if (!async || InstallEventLoopTimer(GetMainEventLoop(), 0, 0, drawerTimerFired, drawer, &drawer->drawerTimer) != noErr)
		finishOpening(drawer);
	return noErr;
}

OSStatus CloseDrawer(WindowRef drawer, Boolean async)
{
	if (!isDrawer(drawer) || !drawer->drawerParent)
		return paramErr;
	if (!drawer->drawerState || drawer->drawerState == kWindowDrawerClosed || drawer->drawerState == kWindowDrawerClosing)
		return noErr;
	if (sendAttachedEvent(drawer, drawer->drawerParent, kEventWindowDrawerClosing) == userCanceledErr)
		return userCanceledErr;

	cancelDrawerTimer(drawer);
	drawer->drawerState = kWindowDrawerClosing;
	if (!async || InstallEventLoopTimer(GetMainEventLoop(), 0, 0, drawerTimerFired, drawer, &drawer->drawerTimer) != noErr)
		finishClosing(drawer);
	return noErr;
}

OSStatus ToggleDrawer(WindowRef drawer)
{
	WindowDrawerState state = GetDrawerState(drawer);

	if (state == kWindowDrawerOpen || state == kWindowDrawerOpening)
		return CloseDrawer(drawer, true);
	return OpenDrawer(drawer, kWindowEdgeDefault, true);
}

// The window is going away: it leaves its parent, and its sheet and drawers lose theirs
static void detachAttached(WindowRef window)
{
	WindowRef list[8];
	int count = attachedTo(window, list, 8);

	cancelDrawerTimer(window);
	window->sheetParent = NULL;
	window->drawerParent = NULL;
	for (int i = 0; i < count; i++)
	{
		if (list[i]->sheetParent)
		{
			HideWindow(list[i]);
			detachSheet(list[i]);
		}
		else
			SetDrawerParent(list[i], NULL);
	}
}

#pragma mark Custom windows

// A window of a definition. A definition function gets its wNew message, and its wDispose with the window; on the
// classic screen it also calculates the regions and draws the frame. A window of the window system has the frame of
// its class. Definitions that are object classes are not supported.
OSStatus CreateCustomWindow(const WindowDefSpec* def, WindowClass cls, WindowAttributes attributes, const Rect* bounds,
	WindowRef* outWindow)
{
	if (!def || !outWindow)
		return paramErr;
	*outWindow = NULL;

	switch (def->defType)
	{
		case kWindowDefProcID:
		{
#ifndef __LP64__
			WindowClass procClass;
			WindowAttributes procAttributes;

			// the class is the caller's; the definition ID only has to be a standard one
			if (!classicWindowOfProc(def->u.procID, &procClass, &procAttributes))
				return paramErr;
#endif
			return CreateNewWindow(cls, attributes, bounds, outWindow);
		}
		case kWindowDefProcPtr:
		{
			if (!def->u.defProc)
				return paramErr;

			OSStatus status = CreateNewWindow(cls, attributes, bounds, outWindow);

			if (status != noErr)
				return status;

			WindowRef window = *outWindow;

			window->defProc = (HIClassicWindowDefProc) def->u.defProc;
			window->defVariation = 0;
			window->defProc(0, window, kHIClassicWindowMsgNew, 0);
			window->defReady = true;
			syncRecord(window);
			return noErr;
		}
		case kWindowDefObjectClass:
		case kWindowDefHIView:
		{
#if !__LP64__
			HIObjectRef definition = NULL;
			OSStatus status;
			if (def->defType == kWindowDefObjectClass)
			{
				CFStringRef classID = _HIObjectCopyRegisteredClassID(def->u.classRef);
				if (!classID)
					return paramErr;
				status = HIObjectCreate(classID, NULL, &definition);
				CFRelease(classID);
			}
			else
			{
				HIViewRef view = def->u.rootView;
				// only a view made through HIObject can be counted; the standard controls are not CF objects here
				if (!_HIViewIsObject(view) || HIViewGetSuperview(view) || HIViewGetWindow(view))
					return paramErr;
				definition = (HIObjectRef) CFRetain(view);
				attributes |= kWindowCompositingAttribute;
				status = noErr;
			}
			if (status != noErr)
				return status;
			status = CreateNewWindow(cls, attributes, bounds, outWindow);
			if (status == noErr)
			{
				WindowRef window = *outWindow;
				window->definitionObject = definition;
				if (def->defType == kWindowDefHIView)
				{
					HIViewRef view = (HIViewRef) definition;
					// one reference for the root view to take over, the other stays with the window
					CFRetain(view);
					status = HIViewAddSubview(HIViewGetRoot(window), view);
					if (status != noErr)
					{
						CFRelease(view);
						DisposeWindow(window);
						*outWindow = NULL;
						return status;
					}
					const HIRect frame = { CGPointZero, contentSize(window) };
					HIViewSetFrame(view, &frame);
					HIViewSetZOrder(view, kHIViewZOrderBelow, NULL);
					HIViewSetVisible(view, true);
				}
				window->defProc = eventWindowDefinition;
				window->defProc(0, window, kHIClassicWindowMsgNew, 0);
				window->defReady = true;
				syncRecord(window);
				adoptDefinitionFrame(window);
			}
			else
				CFRelease(definition);
			return status;
#else
			return unimpErr;
#endif
		}
		default:
			return paramErr;
	}
}

// For the code that needs the CoreGraphics window of a Carbon window
CGSWindowID _HIWindowGetCGSWindowID(WindowRef window)
{
	return IsValidWindowPtr(window) ? window->cgsWindow : 0;
}

#pragma mark Window groups

// The windows of a class are in the default group of that class until they are put in another group. A
// group keeps the level of its windows: the window system stacks windows by their level.
#define kClassGroupCount 32
static WindowGroupRef g_classGroups[kClassGroupCount];

static WindowGroupRef newGroup(WindowGroupAttributes attributes)
{
	WindowGroupRef group = calloc(1, sizeof(*group));

	if (group)
	{
		atomic_init(&group->retainCount, 1);
		group->attributes = attributes;
		pthread_mutex_lock(&g_groupLock);
		group->nextGroup = g_groups;
		g_groups = group;
		pthread_mutex_unlock(&g_groupLock);
	}
	return group;
}

WindowGroupRef GetWindowGroupOfClass(WindowClass windowClass)
{
	if (windowClass >= kClassGroupCount)
		return NULL;

	pthread_mutex_lock(&g_lock);
	if (!g_classGroups[windowClass])
	{
		g_classGroups[windowClass] = newGroup(0);
		if (g_classGroups[windowClass])
		{
			// The class groups are the system's: they live as long as the process
			atomic_fetch_add(&g_classGroups[windowClass]->retainCount, 1);
			g_classGroups[windowClass]->level = levelOfClass(windowClass);
		}
	}
	WindowGroupRef group = g_classGroups[windowClass];
	pthread_mutex_unlock(&g_lock);
	return group;
}

OSStatus CreateWindowGroup(WindowGroupAttributes attributes, WindowGroupRef* outGroup)
{
	if (!outGroup)
		return paramErr;
	*outGroup = newGroup(attributes);
	if (!*outGroup)
		return memFullErr;
	(*outGroup)->level = kCGNormalWindowLevel;
	return noErr;
}

WindowGroupRef GetWindowGroup(WindowRef window)
{
	if (!IsValidWindowPtr(window))
		return NULL;
	return window->group ? window->group : GetWindowGroupOfClass(window->windowClass);
}

OSStatus SetWindowGroup(WindowRef window, WindowGroupRef group)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;

	// QUIRK: no group is windowGroupInvalidErr, and the window stays in its group (it does not go back to the
	// default group of its class; to do that a program passes that group). Not documented. Evidence: black-box
	// observation on Mojave 10.14.4 i386 (tier 2). Test: test_classic_window_groups in
	// tests/src/classic_window_manager.c
	if (!group)
		return windowGroupInvalidErr;
	RetainWindowGroup(group);
	if (window->group)
		ReleaseWindowGroup(window->group);
	window->group = group;
#if !__LP64__
	applyWindowGroupLevel(window);
	updateGroupVisibility(group);
#else
	CGSSetWindowLevel(connection(), window->cgsWindow, group->level);
#endif
	return noErr;
}

OSStatus SetWindowGroupLevel(WindowGroupRef group, SInt32 level)
{
	if (!group)
		return windowGroupInvalidErr;
	group->level = level;
	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
	{
		WindowGroupRef of = w->group ? w->group : (w->windowClass < kClassGroupCount ? g_classGroups[w->windowClass] : NULL);

		if (of == group)
		{
#if !__LP64__
			applyWindowGroupLevel(w);
#else
			CGSSetWindowLevel(connection(), w->cgsWindow, level);
#endif
		}
	}
	pthread_mutex_unlock(&g_lock);
	return noErr;
}

OSStatus GetWindowGroupLevel(WindowGroupRef group, SInt32* level)
{
	if (!group)
		return windowGroupInvalidErr;
	if (!level)
		return paramErr;
	*level = group->level;
	return noErr;
}

// The group that contains the groups that were given no other one. It is not counted: a program gets it from
// GetWindowGroupParent() and may release it.
static struct OpaqueWindowGroupRef g_rootGroup = { .retainCount = 1 };

OSStatus RetainWindowGroup(WindowGroupRef group)
{
	if (!group)
		return windowGroupInvalidErr;
	if (group != &g_rootGroup)
		atomic_fetch_add(&group->retainCount, 1);
	return noErr;
}

OSStatus ReleaseWindowGroup(WindowGroupRef group)
{
	if (!group)
		return windowGroupInvalidErr;
	if (group != &g_rootGroup && atomic_fetch_sub(&group->retainCount, 1) == 1)
	{
		pthread_mutex_lock(&g_groupLock);
		WindowGroupRef* link = &g_groups;
		while (*link && *link != group)
			link = &(*link)->nextGroup;
		if (*link)
			*link = group->nextGroup;
		pthread_mutex_unlock(&g_groupLock);
		if (group->parent)
			ReleaseWindowGroup(group->parent);
		if (group->name)
			CFRelease(group->name);
		free(group);
	}
	return noErr;
}

static bool groupHasWindows(WindowGroupRef group)
{
	bool found = false;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w && !found; w = w->next)
	{
		WindowGroupRef of = w->group ? w->group : (w->windowClass < kClassGroupCount ? g_classGroups[w->windowClass] : NULL);

		found = of == group;
	}
	pthread_mutex_unlock(&g_lock);
	return found;
}

// The parent is only recorded: it has no effect yet on the order or the level of the windows of the group.
OSStatus SetWindowGroupParent(WindowGroupRef group, WindowGroupRef newParent)
{
	// a group with windows cannot be moved (as documented for this function)
	if (!group || !newParent || group == &g_rootGroup || groupHasWindows(group))
		return windowGroupInvalidErr;
	// A group may be made to contain itself, directly or not (as on Mac OS X 10.14.4); it is then never freed.
	// Nothing follows the chain of parents.
	if (newParent != &g_rootGroup)
		atomic_fetch_add(&newParent->retainCount, 1);
	else
		newParent = NULL;
	WindowGroupRef oldParent = group->parent;
	group->parent = newParent;
	if (oldParent)
		ReleaseWindowGroup(oldParent);
	return noErr;
}

WindowGroupRef GetWindowGroupParent(WindowGroupRef group)
{
	if (!group || group == &g_rootGroup)
		return NULL;
	return group->parent ? group->parent : &g_rootGroup;
}

// A window of ours is drawn when its program flushes it, so there is nothing to hold back: the pair only says that
// several windows are about to change together.
OSStatus DisableScreenUpdates(void)
{
	return noErr;
}

OSStatus EnableScreenUpdates(void)
{
	return noErr;
}

#pragma mark Content color

OSStatus SetWindowContentColor(WindowRef window, const RGBColor* color)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!color)
		return paramErr;
	window->contentColor = *color;
	window->hasContentColor = true;
	return noErr;
}

OSStatus GetWindowContentColor(WindowRef window, RGBColor* color)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!color)
		return paramErr;
	// White, until the program sets one
	*color = window->hasContentColor ? window->contentColor : (RGBColor) { 0xFFFF, 0xFFFF, 0xFFFF };
	return noErr;
}

Boolean _HIEventIsInForeignWindow(EventRef event)
{
	CGEventRef cgEvent = CopyEventCGEvent(event);

	if (!cgEvent)
		return false;

	CGSWindowID wid = (CGSWindowID) CGEventGetIntegerValueField(cgEvent, kCGMouseEventWindowUnderMousePointer);

	CFRelease(cgEvent);
	// (no window: a synthetic event, or the windows of the classic screen, which have none)
	return wid != 0 && !windowForCGSWindow(wid) && !_HIClassicScreenIsSurface(wid) && !_HIMenuIsBarWindow(wid);
}

#pragma mark Classic Window Manager (32-bit)

// The position words of the resources of dialogs, alerts and windows: where the Window Manager puts the window
// (the window is shown after it was put there)
void _HIWindowPositionByWord(WindowRef window, WindowRef parent, UInt16 position)
{
	static const struct { UInt16 position; WindowPositionMethod method; bool needsParent; } kPositions[] = {
		{ 0x280A, kWindowCenterOnMainScreen, false }, { 0x300A, kWindowAlertPositionOnMainScreen, false },
		{ 0x380A, kWindowCascadeOnMainScreen, false }, { 0xA80A, kWindowCenterOnParentWindow, true },
		{ 0xB00A, kWindowAlertPositionOnParentWindow, true }, { 0xB80A, kWindowCascadeOnParentWindow, true },
		{ 0x680A, kWindowCenterOnParentWindowScreen, true }, { 0x700A, kWindowAlertPositionOnParentWindowScreen, true },
		{ 0x780A, kWindowCascadeOnParentWindowScreen, true },
	};

	for (size_t i = 0; i < sizeof(kPositions) / sizeof(kPositions[0]); i++)
	{
		if (kPositions[i].position != position)
			continue;
		if (kPositions[i].needsParent && !parent)
			RepositionWindow(window, NULL, kPositions[i].method == kWindowAlertPositionOnParentWindow || kPositions[i].method == kWindowAlertPositionOnParentWindowScreen
				? kWindowAlertPositionOnMainScreen : kWindowCenterOnMainScreen);
		else
			RepositionWindow(window, parent, kPositions[i].method);
		return;
	}
}

#ifndef __LP64__

SInt16 GetWindowKind(WindowRef window)
{
	if (!IsValidWindowPtr(window))
		return 0;
	return window->port && classicFields(window)->windowKind != 0 ? classicFields(window)->windowKind : window->kind;
}

void SetWindowKind(WindowRef window, SInt16 kind)
{
	if (IsValidWindowPtr(window))
	{
		window->kind = kind;
		if (window->port)
			classicFields(window)->windowKind = kind;
		syncRecord(window);
	}
}

Boolean _HIWindowIsClassic(WindowRef window)
{
	return window && window->classic;
}

// A window of the Dialog Manager is a Window Manager window the program owns, as one made by NewWindow: the events of
// its mouse, keys, updates and activation go to the program (WaitNextEvent), which hands them to DialogSelect
// For a window of the Dialog Manager whose events the program takes from the Carbon Event Manager (a sheet)
void _HIWindowClearClassic(WindowRef window)
{
	if (IsValidWindowPtr(window))
		window->classic = false;
}

void _HIWindowSetClassic(WindowRef window)
{
	if (IsValidWindowPtr(window))
		window->classic = true;
}

// QUIRK: a window of the Window Manager that has neither the standard handler nor the compositing attribute, whoever made
// it, is updated through the Event Manager: its paint and update events go to the handlers first, and when none takes one
// the program gets updateEvt from WaitNextEvent() for the window. Not documented. Evidence: black-box observation on Mac OS X
// 10.14.4 i386 (tier 2): CreateNewWindow() windows with and without the standard handler, compositing, and handlers of
// kEventWindowUpdate and kEventWindowDrawContent that did or did not take the event.
// Test: test_quirk_update_event_of_carbon_windows in tests/src/classic_event_manager_carbon_updates.c
Boolean _HIWindowUpdatesThroughEventManager(WindowRef window)
{
	return IsValidWindowPtr(window) && (window->classic ||
		(!window->compositing && !(window->attributes & kWindowStandardHandlerAttribute)));
}

// Sends the paint or update event of such a window to its handlers; eventNotHandledErr when the program gets updateEvt
OSStatus _HIWindowOfferUpdate(WindowRef window, EventRef event)
{
	WindowRef outer = g_eventManagerUpdate;
	OSStatus status;

	g_eventManagerUpdate = window;
	status = SendEventToEventTarget(event, GetEventDispatcherTarget());
	g_eventManagerUpdate = outer;
	return status;
}

void _HIWindowHoldUpdate(WindowRef window)
{
	if (IsValidWindowPtr(window))
	{
		window->updatePending = false;
		window->updateHeld = true;
	}
}

void _HIWindowsPostHeldUpdates(void)
{
	for (WindowRef window = GetWindowList(); window; window = GetNextWindow(window))
	{
		if (window->updateHeld && !EmptyRgn(window->updateRegion))
			scheduleUpdate(window);
		window->updateHeld = false;
	}
}

void _HIWindowUpdateReported(WindowRef window)
{
	if (IsValidWindowPtr(window))
		window->updatePending = false;
}

static bool isMenuBarClick(EventRef event)
{
	HIPoint location;

	if (GetEventParameter(event, kEventParamMouseLocation, typeHIPoint, NULL, sizeof(location), NULL, &location) != noErr)
		return false;
	Point point = { (short) location.y, (short) location.x };
	return _HIMenuBarWindowAtPoint(point) || _HIWindowsStripAtPoint(CGPointMake(location.x, location.y), NULL);
}

// For the classic Event Manager: whether an event is one for a window of the program that is classic, or for no
// window of the program that has handlers of its own. A mouse event goes to the window under the pointer (or the one
// that had the mouse down), a key event to the user focus window.
Boolean _HIEventIsForCarbonWindow(EventRef event)
{
	// (a mouse down in the menu bar is not for a window: the program tracks the menu)
	if (GetEventKind(event) == kEventMouseDown && isMenuBarClick(event))
		return false;

	CGEventRef cgEvent = CopyEventCGEvent(event);
	WindowRef window = NULL;

	if (cgEvent)
	{
		window = windowForCGSWindow((CGSWindowID) CGEventGetIntegerValueField(cgEvent, kCGMouseEventWindowUnderMousePointer));
		CFRelease(cgEvent);
	}
	if (g_mouseGrab && IsValidWindowPtr(g_mouseGrab) && GetEventKind(event) != kEventMouseDown)
		window = g_mouseGrab;
	return window && !window->classic;
}

Boolean _HIEventIsForClassicWindow(EventRef event)
{
	WindowRef window = NULL;

	if (GetEventClass(event) == kEventClassKeyboard)
		window = GetUserFocusWindow();
	else
	{
		// A mouse down in the menu bar, on the screen or carried by a window, is for no window: the program finds it
		// with FindWindow() and tracks it with MenuSelect()
		if (GetEventKind(event) == kEventMouseDown && isMenuBarClick(event))
			return true;

		CGEventRef cgEvent = CopyEventCGEvent(event);

		if (cgEvent)
		{
			window = windowForCGSWindow((CGSWindowID) CGEventGetIntegerValueField(cgEvent, kCGMouseEventWindowUnderMousePointer));
			CFRelease(cgEvent);
		}
		if (g_mouseGrab && IsValidWindowPtr(g_mouseGrab) && GetEventKind(event) != kEventMouseDown)
			window = g_mouseGrab;
		// A click in another window of the application is that window's
		if (!window && _HIEventIsInForeignWindow(event))
			return false;
	}
	// (the input of a Carbon window too: see _HIWindowOfferMouse(); only the mouse downs of a window with the
	// standard handler stay with its handlers)
	return window == NULL || window->classic || !(window->attributes & kWindowStandardHandlerAttribute) ||
		GetEventClass(event) == kEventClassKeyboard || GetEventKind(event) == kEventMouseUp;
}

Boolean _HIKeyUpIsOfferedToHandlers(void)
{
	WindowRef window = GetUserFocusWindow();

	return window && (window->attributes & kWindowStandardHandlerAttribute);
}

// QUIRK: a program that reads its events with WaitNextEvent() gets the mouse downs, mouse ups and keys of Carbon
// windows too, not only those of the Window Manager's classic windows. The handlers of the window and of the
// application come first; what they do not take is returned, and the window is left as it is (the program selects
// it, as it does after FindWindow()). The standard handler takes the mouse down (and selects the window), but the
// mouse up and the keys are still returned. Not documented. Evidence: black-box observation on Mac OS X 10.14.4
// (tier 2) of compositing windows with and without the standard handler, with window handlers that took the event or
// did not; a 64-bit program, which can only make compositing windows. For the non-compositing windows of a 32-bit
// program this is inference from that and from their update and activate events (10.14.4 i386).
// Test: tests/src/carbon_window_event_manager_input.c
OSStatus _HIWindowOfferMouse(EventRef event)
{
	bool outer = g_eventManagerMouse;
	OSStatus status;

	g_eventManagerMouse = true;
	status = SendEventToEventTarget(event, GetEventDispatcherTarget());
	g_eventManagerMouse = outer;
	return status;
}

// The window definition IDs of NewWindow(): the pre-Appearance ones (documentProc, ...) and the Appearance ones
// (kWindowDocumentProc, ...), as the class and the attributes of the window they stand for. QUIRK: the
// attributes are those that GetWindowAttributes() reports on Mojave 10.14.4 i386 for a window made by each ID
// (tier 2, wprobe.c): a document window always has the collapse box, the grow variants are resizable, the zoom
// variants have the zoom boxes, and a window definition that the system does not have (rDocProc) makes no window.
// Test: test_classic_window_definitions in tests/src/classic_window_manager.c
static bool classicWindowOfProc(short procID, WindowClass* cls, WindowAttributes* attributes)
{
	*attributes = 0;
	switch (procID)
	{
		case 0: // documentProc
			*cls = kDocumentWindowClass;
			*attributes = kWindowCollapseBoxAttribute | kWindowResizableAttribute;
			return true;
		case 1: // dBoxProc
			*cls = kModalWindowClass;
			return true;
		case 2: // plainDBox
			*cls = kPlainWindowClass;
			return true;
		case 3: // altDBoxProc
			*cls = kAltPlainWindowClass;
			return true;
		case 4: // noGrowDocProc
			*cls = kDocumentWindowClass;
			*attributes = kWindowCollapseBoxAttribute;
			return true;
		case 5: // movableDBoxProc
			*cls = kMovableModalWindowClass;
			return true;
		case 8: // zoomDocProc
			*cls = kDocumentWindowClass;
			*attributes = kWindowCollapseBoxAttribute | kWindowResizableAttribute | kWindowFullZoomAttribute;
			return true;
		case 12: // zoomNoGrow
			*cls = kDocumentWindowClass;
			*attributes = kWindowCollapseBoxAttribute | kWindowFullZoomAttribute;
			return true;
	}
	// The floating windows: the variant (grow, zoom, side title bar) is in the low bits
	if (procID >= 1985 && procID <= 1999 && (procID & 1))
	{
		int variant = procID - 1985;

		*cls = kFloatingWindowClass;
		if (variant & 2)
			*attributes |= kWindowResizableAttribute;
		if (variant & 4)
			*attributes |= kWindowFullZoomAttribute;
		if (variant & 8)
			*attributes |= kWindowSideTitlebarAttribute;
		return true;
	}
	// The Appearance document windows: 1024 + grow (1), vertical zoom (2), horizontal zoom (4)
	if (procID >= 1024 && procID <= 1031)
	{
		int variant = procID - 1024;

		*cls = kDocumentWindowClass;
		*attributes = kWindowCollapseBoxAttribute;
		if (variant & 1)
			*attributes |= kWindowResizableAttribute;
		if (variant & 2)
			*attributes |= kWindowVerticalZoomAttribute;
		if (variant & 4)
			*attributes |= kWindowHorizontalZoomAttribute;
		return true;
	}
	// The Appearance floating windows: 1057 + grow (2), vertical zoom (4), horizontal zoom (8), side title bar (16)
	if (procID >= 1057 && procID <= 1087 && (procID & 1))
	{
		int variant = procID - 1057;

		*cls = kFloatingWindowClass;
		if (variant & 2)
			*attributes |= kWindowResizableAttribute;
		if (variant & 4)
			*attributes |= kWindowVerticalZoomAttribute;
		if (variant & 8)
			*attributes |= kWindowHorizontalZoomAttribute;
		if (variant & 16)
			*attributes |= kWindowSideTitlebarAttribute;
		return true;
	}
	switch (procID)
	{
		case 1040: *cls = kPlainWindowClass; return true;           // kWindowPlainDialogProc
		case 1041: *cls = kAltPlainWindowClass; return true;        // kWindowShadowDialogProc
		case 1042: *cls = kModalWindowClass; return true;           // kWindowModalDialogProc
		case 1043: *cls = kMovableModalWindowClass; return true;    // kWindowMovableModalDialogProc
		case 1044: *cls = kAlertWindowClass; return true;           // kWindowAlertProc
		case 1045: *cls = kMovableAlertWindowClass; return true;    // kWindowMovableAlertProc
		case 1046:                                                  // kWindowMovableModalGrowProc
			*cls = kMovableModalWindowClass;
			*attributes = kWindowResizableAttribute;
			return true;
		case 1088: *cls = kSheetWindowClass; return true;           // kWindowSheetProc
		case 1120: *cls = kSheetAlertWindowClass; return true;      // kWindowSheetAlertProc
	}
	return false;
}

// The window definitions of the classic environment, if there is one (_HISetClassicWindowDefinitions)
static HIClassicWindowDefResolver g_classicDefinitions;

// The class and attributes of a window made with a window definition ID, for the Dialog Manager, which makes its windows from the IDs that
// NewWindow() takes: the standard ones, and the window definition functions of the classic environment
bool _HIWindowClassOfProcID(SInt16 procID, WindowClass* cls, WindowAttributes* attributes)
{
	HIClassicWindowDefProc defProc = NULL;

	return classicWindowOfProc(procID, cls, attributes) || (g_classicDefinitions && g_classicDefinitions(procID, &defProc, cls, attributes));
}

extern void _CGDisplaySetBlankFramebufferShown(CGDirectDisplayID display, boolean_t shown);

void _HISetClassicWindowDefinitions(HIClassicWindowDefResolver resolver)
{
	g_classicDefinitions = resolver;
#ifndef __LP64__
	// A classic program that is not on the classic screen shares the screen with others (its windows are windows of the window system): the
	// white screen of a 1-bit display is not put over the desktop
	if (resolver && !_HIClassicScreenOn())
		_CGDisplaySetBlankFramebufferShown(CGMainDisplayID(), false);
#endif
}

// Gives a window that the Dialog Manager made the definition function of its window definition ID, if the classic environment has one,
// as NewWindow() does: it gets its wNew message before the window is shown
void _HIWindowUseClassicDefinition(WindowRef window, SInt16 procID)
{
	HIClassicWindowDefProc defProc = NULL;
	WindowClass cls;
	WindowAttributes attributes;

	if (!window || !g_classicDefinitions || classicWindowOfProc(procID, &cls, &attributes)
		|| !g_classicDefinitions(procID, &defProc, &cls, &attributes) || !defProc)
		return;
	window->defProc = defProc;
	window->defVariation = (SInt16) (procID & 15);
	syncRecord(window);
	window->defProc(window->defVariation, window, kHIClassicWindowMsgNew, 0);
	window->defReady = true;
	syncRecord(window);
	adoptDefinitionFrame(window);
}

// NewCWindow() with the position word of a window resource (0: none), which moves the window before it is shown
static WindowRef newClassicWindow(const Rect* boundsRect, ConstStr255Param title, Boolean visible, short procID,
	WindowRef behind, Boolean goAwayFlag, SRefCon refCon, UInt16 position)
{
	WindowClass cls;
	WindowAttributes attributes;
	WindowRef window = NULL;
	WindowRef parent = FrontNonFloatingWindow();

	// rDocProc (16 to 23): the classic screen has its rounded document windows, the corners' diameter given by the variation code
	// (Inside Macintosh volume I, Window Manager, "Window Definition IDs")
	static const short kRoundDiameters[8] = { 16, 4, 6, 8, 10, 12, 20, 24 };
	short roundDiameter = 0;
	HIClassicWindowDefProc defProc = NULL;

	if (!boundsRect)
		return NULL;
	const WindowDefSpec* registered = registeredWindowDefinitionSpec(procID >> 4);
	WindowDefSpec spec;
	if (registered)
	{
		spec = *registered;
		cls = kDocumentWindowClass;
		attributes = 0;
		if (spec.defType == kWindowDefProcPtr)
			defProc = (HIClassicWindowDefProc) spec.u.defProc;
	}
	else if (_HIClassicScreenOn() && procID >= 16 && procID <= 23)
	{
		cls = kDocumentWindowClass;
		attributes = 0;
		roundDiameter = kRoundDiameters[procID - 16];
	}
	else if (!classicWindowOfProc(procID, &cls, &attributes)
		&& !(g_classicDefinitions && g_classicDefinitions(procID, &defProc, &cls, &attributes)))
		return NULL;
	// Only a window with a title bar has a close box to ask for
	if (goAwayFlag && (cls == kDocumentWindowClass || cls == kFloatingWindowClass))
		attributes |= kWindowCloseBoxAttribute;
	OSStatus status = registered && spec.defType != kWindowDefProcPtr ?
		CreateCustomWindow(&spec, cls, attributes, boundsRect, &window) : CreateNewWindow(cls, attributes, boundsRect, &window);
	if (status != noErr)
		return NULL;

	// The program owns the storage it passes, which the window does not use: the window is a Window Manager object
	window->classic = true;
	window->roundDiameter = roundDiameter;
	window->refCon = (long) refCon;
	if (!window->definitionObject)
		window->defProc = defProc;
	window->defVariation = (SInt16) (procID & 15);
	syncRecord(window);
	if (title && title[0])
	{
		CFStringRef string = CFStringCreateWithPascalString(NULL, title, kCFStringEncodingMacRoman);

		if (string)
		{
			SetWindowTitleWithCFString(window, string);
			CFRelease(string);
		}
	}
	// The definition function gets its wNew message once the record is complete, before the window is shown (Inside Macintosh
	// volume I, Window Manager, "The Window Definition Function": "wNew", for the data the window's definition keeps)
	if (window->defProc && !window->defReady)
	{
		window->defProc(window->defVariation, window, kHIClassicWindowMsgNew, 0);
		window->defReady = true;
		// the structure the definition calculates (the window is not shown yet)
		syncRecord(window);
		adoptDefinitionFrame(window);
	}
	if (position)
		_HIWindowPositionByWord(window, parent, position);

	// (WindowRef) -1 is in front of all the windows, which CreateNewWindow() did; NULL is behind them all
	if (behind == NULL)
		SendBehind(window, NULL);
	else if (behind != (WindowRef) -1)
		SendBehind(window, behind);
	if (visible)
	{
		ShowWindow(window);
		if (behind == (WindowRef) -1)
			SelectWindow(window);
	}
	return window;
}

WindowRef NewCWindow(void* wStorage, const Rect* boundsRect, ConstStr255Param title, Boolean visible, short procID,
	WindowRef behind, Boolean goAwayFlag, SRefCon refCon)
{
	return newClassicWindow(boundsRect, title, visible, procID, behind, goAwayFlag, refCon, 0);
}

// The window port of a window that NewWindow or GetNewWindow made for a program of the classic launcher (the one that gave the Window
// Manager its window definitions) is a GrafPort of the kind such a program reads (QDPorts.c); NewCWindow and GetNewCWindow keep the
// CGrafPort. A program of Mac OS X sees no difference.
extern void _QDPortUseGrafPortLayout(CGrafPtr port);

static WindowRef withGrafPort(WindowRef window)
{
#ifndef __LP64__
	if (window && g_classicDefinitions)
		_QDPortUseGrafPortLayout(GetWindowPort(window));
#endif
	return window;
}

WindowRef NewWindow(void* wStorage, const Rect* boundsRect, ConstStr255Param title, Boolean visible, short procID,
	WindowRef behind, Boolean goAwayFlag, SRefCon refCon)
{
	return withGrafPort(newClassicWindow(boundsRect, title, visible, procID, behind, goAwayFlag, refCon, 0));
}

static unsigned be16(const unsigned char* p)
{
	return (unsigned) p[0] << 8 | p[1];
}

// The content color of a window from a window color table resource, or a dialog or alert color table, which have the
// same format (Inside Macintosh: Macintosh Toolbox Essentials, Dialog Manager)
void _HIWindowApplyColorTable(WindowRef window, OSType type, short resID)
{
	// The color table: its header is the seed (4), flags (2) and the number of entries less one (2), then the
	// entries of a part code and a color each; the part 0 is the content
	Handle colors = GetResource(type, resID);

	if (colors && *colors && GetHandleSize(colors) >= 8)
	{
		Size n = GetHandleSize(colors);
		unsigned char* table = malloc(n);

		if (table)
		{
			memcpy(table, *colors, n);
			unsigned count = be16(table + 6) + 1;

			for (unsigned i = 0; i < count && 8 + (i + 1) * 8 <= (unsigned) n; i++)
			{
				const unsigned char* entry = table + 8 + i * 8;

				if (be16(entry) == 0)
				{
					RGBColor color = { be16(entry + 2), be16(entry + 4), be16(entry + 6) };

					SetWindowContentColor(window, &color);
					break;
				}
			}
			free(table);
		}
	}
}

// A window from a 'WIND' resource: bounds, procID, visibility, close box, reference constant and title, and
// the position word that may end it (Macintosh Toolbox Essentials, 'WIND' resource), then the window as
// NewWindow() makes it. The 'wctb' resource of the same ID gives the color of the content (entry 0). The storage
// is not used. QUIRK: GetNewWindow() uses the 'wctb' resource as GetNewCWindow() does (documented as unused by
// GetNewWindow); a color window and a monochrome one are the same here. Evidence: black-box observation on Mojave
// 10.14.4 i386 (tier 2, probe-wm.c: GetWindowContentColor() of the window of each call; without the resource the
// color is white).
// Test: test_classic_get_new_window in tests/src/classic_window_manager.c
static WindowRef windowFromResource(short windowID, WindowRef behind)
{
	Handle resource = GetResource('WIND', windowID);

	if (!resource || !*resource)
		return NULL;

	Size size = GetHandleSize(resource);

	if (size < 19)
		return NULL;

	unsigned char* raw = malloc(size);
	WindowRef window = NULL;

	if (!raw)
		return NULL;
	memcpy(raw, *resource, size);
	if (raw[18] <= size - 19)
	{
		Rect bounds = { (short) be16(raw), (short) be16(raw + 2), (short) be16(raw + 4), (short) be16(raw + 6) };
		Size tail = 19 + raw[18];
		UInt16 position = 0;

		if (tail & 1)
			tail++;
		if (tail + 2 <= size)
			position = (UInt16) be16(raw + tail);

		SRefCon refCon = (SRefCon) (uintptr_t) ((UInt32) be16(raw + 14) << 16 | be16(raw + 16));

		window = newClassicWindow(&bounds, raw + 18, raw[10] != 0, (short) be16(raw + 8), behind, raw[12] != 0, refCon, position);
	}
	free(raw);
	if (!window)
		return NULL;

	_HIWindowApplyColorTable(window, 'wctb', windowID);
	return window;
}

WindowRef GetNewWindow(short windowID, void* wStorage, WindowRef behind)
{
	return withGrafPort(windowFromResource(windowID, behind));
}

WindowRef GetNewCWindow(short windowID, void* wStorage, WindowRef behind)
{
	return windowFromResource(windowID, behind);
}

void SetWTitle(WindowRef window, ConstStr255Param title)
{
	if (!IsValidWindowPtr(window) || !title)
		return;

	CFStringRef string = CFStringCreateWithPascalString(NULL, title, kCFStringEncodingMacRoman);

	if (string)
	{
		SetWindowTitleWithCFString(window, string);
		CFRelease(string);
	}
}

#pragma mark Geometry of the frame

// The parts of the frame, in global coordinates. The window system draws the frame, so only its geometry is
// known here: the title bar is the top of the structure region (the left side of it for a window with a side
// title bar), the boxes sit in it at fixed places and the grow box is the bottom right corner of the content.
// QUIRK: the places of the boxes are those observed on Mojave 10.14.4 i386 (tier 2, wprobe.c: GetWindowRegion() of
// each region and FindWindow() along a row of the title bar of a document window): the close box 14 wide at 7
// from the left of the title bar, the collapse box at 27, the zoom box at 47, all 16 high at 4 below the top of
// the title bar; the grow box 15 by 15.
// Test: test_classic_window_regions in tests/src/classic_window_manager.c
enum { kBoxWidth = 14, kBoxHeight = 16, kCloseBoxLeft = 7, kCollapseBoxLeft = 27, kZoomBoxLeft = 47, kBoxTop = 4, kGrowSize = 15 };

static Rect boxOf(WindowRef window, int left)
{
	Rect bar = titleBarOf(window);

	if (window->attributes & kWindowSideTitlebarAttribute)
		return (Rect) { bar.top + left, bar.left + 1, bar.top + left + kBoxWidth, bar.left + kBoxHeight - 1 };
	return (Rect) { bar.top + kBoxTop, bar.left + left, bar.top + kBoxTop + kBoxHeight, bar.left + left + kBoxWidth };
}

static Rect growBoxOf(WindowRef window)
{
	return (Rect) { window->content.bottom - kGrowSize, window->content.right - kGrowSize, window->content.bottom, window->content.right };
}

static bool inRect(const Rect* r, Point p)
{
	return p.h >= r->left && p.h < r->right && p.v >= r->top && p.v < r->bottom;
}

OSStatus GetWindowRegion(WindowRef window, WindowRegionCode code, RgnHandle region)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!region)
		return paramErr;

	Rect box = { 0, 0, 0, 0 };
	bool resizable = (window->attributes & kWindowResizableAttribute) != 0;

	switch (code)
	{
		case kWindowTitleBarRgn:
		case kWindowDragRgn:
			if (hasTitleBar(window))
				box = titleBarOf(window);
			break;
		case kWindowTitleTextRgn:
		{
			// QUIRK: the title text region is centred in the title bar, 16 high; its width is only an
			// estimate here (the window system draws the text): 5 points a character. Observed on Mojave
			// 10.14.4 i386 for a one-character title (wprobe.c, tier 2).
			// Test: test_classic_window_regions in tests/src/classic_window_manager.c
			if (hasTitleBar(window))
			{
				Rect bar = titleBarOf(window);
				CFIndex length = window->title ? CFStringGetLength(window->title) : 0;
				short width = (short) (length * 5);

				box = (Rect) { bar.top + 3, (bar.left + bar.right - width) / 2, bar.top + 3 + kBoxHeight, (bar.left + bar.right + width) / 2 };
			}
			break;
		}
		case kWindowCloseBoxRgn:
			if (hasTitleBar(window))
				box = boxOf(window, kCloseBoxLeft);
			break;
		case kWindowCollapseBoxRgn:
			if (hasTitleBar(window))
				box = boxOf(window, kCollapseBoxLeft);
			break;
		case kWindowZoomBoxRgn:
			if (hasTitleBar(window))
				box = boxOf(window, kZoomBoxLeft);
			break;
		case kWindowGrowRgn:
			if (!resizable)
				return errWindowRegionCodeInvalid;
			box = growBoxOf(window);
			break;
		case kWindowTitleProxyIconRgn:
			break;
		case kWindowStructureRgn:
			box = structureOf(window);
			break;
		case kWindowContentRgn:
		case kWindowOpaqueRgn:
		case kWindowGlobalPortRgn:
			box = window->content;
			break;
		case kWindowUpdateRgn:
			CopyRgn(window->updateRegion, region);
			OffsetRgn(region, window->content.left, window->content.top);
			return noErr;
		default:
			return errWindowRegionCodeInvalid;
	}
	RectRgn(region, &box);
	return noErr;
}

// What part of the screen or of a window a point is in. The windows are searched from the front; a window that is
// not on the screen has no part. A window without a title bar (a plain or modal window) is all content.
// QUIRK: the two top rows of a title bar are cut in at the corners (2 and 1 points), and what is cut off is
// inDesk, and no window; a box that its window has no attribute for is part of the frame (inStructure), and
// the zoom box is inZoomOut (inZoomIn when the window is in its standard state). Observed on Mojave 10.14.4 i386
// (tier 2, wprobe.c: FindWindow() along the rows of the title bar of a zoomable document window).
// Test: test_classic_find_window in tests/src/classic_window_manager.c
static WindowPartCode findWindowOfClass(Point thePoint, WindowClass cls, WindowRef* window)
{
	if (window)
		*window = NULL;

	WindowRef found = NULL;
	WindowPartCode part = inDesk;
	bool askDefinition = false;

	// On the classic screen the menu bar is along its top, in front of every window (Inside Macintosh volume I, Window
	// Manager: FindWindow)
	if (_HIClassicScreenOn() && thePoint.v >= 0 && thePoint.v < GetMBarHeight())
		return inMenuBar;
	// The same when the menu bar is a window of the window system along the top of the display (no window carries it as a strip)
	if (_HIMenuBarWindowAtPoint(thePoint))
		return inMenuBar;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
	{
		if (!w->visible || w->collapsed || w->appHidden ||
#if !__LP64__
			w->groupHidden ||
#endif
			(cls != kAllWindowClasses && w->windowClass != cls))
			continue;

		Rect structure = hostStructureOf(w);

		if (!inRect(&structure, thePoint))
			continue;
		found = w;
		if (usesDefinition(w))
		{
			// The application's own definition says what part the point is in (asked below, without the lock)
			askDefinition = true;
			break;
		}
		if (w->screen)
		{
			// The frame that the Window Manager draws on the classic screen; a point in it that is in no part is in the desk
			struct HIClassicFrame frame = classicFrameOf(w);

			part = _HIClassicFrameHit(&frame, &w->content, w->hilited, frame.zoom && inStandardState(w), thePoint);
			if (part == inDesk)
				found = NULL;
			break;
		}
		if (inRect(&w->content, thePoint))
		{
			part = (w->attributes & kWindowResizableAttribute) && w->windowClass != kSheetWindowClass &&
				hasTitleBar(w) && inRect(&(Rect) { w->content.bottom - kGrowSize, w->content.right - kGrowSize, w->content.bottom, w->content.right }, thePoint)
				? inGrow : inContent;
			break;
		}
		if (!hasTitleBar(w))
		{
			part = inContent;
			break;
		}

		// A click in the menu strip is a click in the menu bar, as in the menu bar along the top of the screen
		Rect strip = stripOf(w);

		if (w->stripHeight && inRect(&strip, thePoint))
		{
			part = inMenuBar;
			break;
		}

		Rect bar = titleBarOf(w);
		Point at = thePoint;

		// The window system's title bar is above the strip: a point of it is the same point of the program's title bar
		if (w->stripHeight && at.v < w->content.top - w->stripHeight)
			at.v += w->stripHeight;

		if (!inRect(&bar, at))
		{
			part = inStructure;
			break;
		}
		if (!(w->attributes & kWindowSideTitlebarAttribute))
		{
			int inset = at.v == bar.top ? 2 : (at.v == bar.top + 1 ? 1 : 0);

			if (at.h < bar.left + inset || at.h >= bar.right - inset)
			{
				// what is cut off belongs to no window
				found = NULL;
				part = inDesk;
				break;
			}
		}

		Rect close = boxOf(w, kCloseBoxLeft), collapse = boxOf(w, kCollapseBoxLeft), zoom = boxOf(w, kZoomBoxLeft);

		if (inRect(&close, at))
			part = (w->attributes & kWindowCloseBoxAttribute) ? inGoAway : inStructure;
		else if (inRect(&collapse, at))
			part = (w->attributes & kWindowCollapseBoxAttribute) ? inCollapseBox : inStructure;
		else if (inRect(&zoom, at))
			part = (w->attributes & kWindowFullZoomAttribute) ? (inStandardState(w) ? inZoomIn : inZoomOut) : inStructure;
		else
			part = inDrag;
		break;
	}
	pthread_mutex_unlock(&g_lock);

#ifndef __LP64__
	if (askDefinition)
	{
		part = definitionHit(found, thePoint);
		if (part == inDesk)
			found = NULL;
	}
#endif
	if (window)
		*window = found;
	return part;
}

WindowPartCode FindWindow(Point thePoint, WindowRef* window)
{
	return findWindowOfClass(thePoint, kAllWindowClasses, window);
}

OSStatus FindWindowOfClass(const Point* where, WindowClass inWindowClass, WindowRef* outWindow, WindowPartCode* outWindowPart)
{
	if (!where || !outWindow || !outWindowPart)
		return paramErr;
	*outWindowPart = findWindowOfClass(*where, inWindowClass, outWindow);
	return noErr;
}

#pragma mark Tracking

// Follows the mouse one step: *where is where it is now; false once the button is up (or tracking is over)
static bool trackMouseStep(Point* where)
{
	MouseTrackingResult result = 0;
	Point at;

	// the global coordinates of the classic screen, whatever the current port is: (GrafPtr) -1
	if (TrackMouseLocation((GrafPtr) -1, &at, &result) != noErr)
		return false;
	*where = at;
	return result != kMouseTrackingMouseUp && result != kMouseTrackingUserCancelled;
}

// Follows the mouse until the button is up; the point the button went up at is the result
static Point trackUntilMouseUp(Point start)
{
	Point where = start;

	while (trackMouseStep(&where))
		;
	return where;
}

// DragWindow on the classic screen (Inside Macintosh volume I, DragWindow and DragGrayRgn; Macintosh Toolbox Essentials,
// DragWindow): a dotted gray outline of the window follows the mouse while the button is down, and goes away while the mouse
// is outside boundsRect. When the button goes up inside boundsRect the window moves there, and becomes the active window
// unless the Command key was down; outside it nothing happens.
static void dragOnScreen(WindowRef window, Point start, const Rect* boundsRect)
{
	bool select = !(GetCurrentKeyModifiers() & cmdKey);
	Rect outline = structureOf(window), shown = { 0, 0, 0, 0 };
	Point where = start;
	bool showing = false;

	for (bool down = true; down;)
	{
		bool inside = !boundsRect || PtInRect(where, boundsRect);
		Rect next = outline;

		OffsetRect(&next, (short) (where.h - start.h), (short) (where.v - start.v));
		if (showing && (!inside || !EqualRect(&next, &shown)))
		{
			_HIClassicScreenGrayOutline(&shown, -1, -1, -1);
			showing = false;
		}
		if (inside && !showing)
		{
			_HIClassicScreenGrayOutline(&next, -1, -1, -1);
			shown = next;
			showing = true;
		}
		down = trackMouseStep(&where);
	}
	if (showing)
		_HIClassicScreenGrayOutline(&shown, -1, -1, -1);
	if (boundsRect && !PtInRect(where, boundsRect))
		return;
	if (where.h != start.h || where.v != start.v)
		MoveWindow(window, (short) (window->content.left + where.h - start.h), (short) (window->content.top + where.v - start.v), false);
	if (select)
		SelectWindow(window);
}

extern CGError _CGSWindowBeginMove(CGSConnectionID connection, CGSWindowID window);

void DragWindow(WindowRef window, Point startPt, const Rect* boundsRect)
{
	if (!IsValidWindowPtr(window))
		return;
	if (window->screen)
	{
		dragOnScreen(window, startPt, boundsRect);
		return;
	}

	// A click with Command held moves the window without making it the active one
	if (!(GetCurrentKeyModifiers() & cmdKey))
		SelectWindow(window);

	// A window whose frame is its own definition's has no title bar of the window system's to be dragged by: the window
	// system is asked to move it (where it cannot, as for a window attached to another one, the program's loop below does)
	Rect origin = window->content;
	Point end = startPt;

	if (usesDefinition(window))
	{
		if (_CGSWindowBeginMove(connection(), window->cgsWindow) == kCGErrorSuccess)
			return;
		// As the Window Manager does, the window moves when the button is let go: a window system may report the pointer
		// relative to where the window was when the button went down, which a window that moves under it would follow twice
		end = trackUntilMouseUp(startPt);
		if (!boundsRect || PtInRect(end, boundsRect))
			MoveWindow(window, origin.left + (end.h - startPt.h), origin.top + (end.v - startPt.v), false);
		return;
	}

	while (trackMouseStep(&end))
		MoveWindow(window, origin.left + (end.h - startPt.h), origin.top + (end.v - startPt.v), false);

	// Let go outside the limits: the window stays where it was
	if (boundsRect && !PtInRect(end, boundsRect))
		MoveWindow(window, origin.left, origin.top, false);
}

// CloseWindow (Macintosh Toolbox Essentials, Window Manager): the window goes away without its record being released, for a program that
// gave its own storage; the records of the windows here are Darling's, so it is DisposeWindow (the program's storage is left alone)
void CloseWindow(WindowRef window)
{
	DisposeWindow(window);
}

DragGrayRgnUPP NewDragGrayRgnUPP(DragGrayRgnProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeDragGrayRgnUPP(DragGrayRgnUPP userUPP)
{
}

void InvokeDragGrayRgnUPP(DragGrayRgnUPP userUPP)
{
	if (userUPP)
		(*_MixedModeCallableProc(userUPP))();
}

// DragGrayRgn (Macintosh Toolbox Essentials, Window Manager): a gray outline of the region follows the mouse while the button is down.
// The region's offset point (the one that starts at startPt) is kept inside limitRect, and the outline is shown only while the mouse is
// inside slopRect (both optional here: no rectangle limits nothing). An axis constraint ignores the motion along the other axis. The
// action procedure is called as long as the button is down. The result has the vertical distance the offset point moved in the high
// word and the horizontal distance in the low word; 0x80008000 when the button goes up outside slopRect. The outline is drawn on the
// classic screen only (the window system draws the outline of a window it moves itself).
// The offset point of DragGrayRgn for the mouse at where: pinned inside limitRect, and kept on its axis
static Point dragGrayOffset(Point where, Point startPt, const Rect* limitRect, DragConstraint axis)
{
	Point target = where;

	if (limitRect)
	{
		long pinned = PinRect(limitRect, where);

		target.v = (short) (pinned >> 16);
		target.h = (short) (pinned & 0xFFFF);
	}
	if (axis == hAxisOnly)
		target.v = startPt.v;
	else if (axis == vAxisOnly)
		target.h = startPt.h;
	return target;
}

long DragGrayRgn(RgnHandle theRgn, Point startPt, const Rect* limitRect, const Rect* slopRect, DragConstraint axis, DragGrayRgnUPP actionProc)
{
	Rect box = { 0, 0, 0, 0 }, shown = { 0, 0, 0, 0 };
	Point where = startPt;
	bool showing = false;

	if (theRgn)
		GetRegionBounds(theRgn, &box);
	if (actionProc)
		actionProc = _MixedModeCallableProc(actionProc);  // once, not per mouse step
	for (bool down = true; down;)
	{
		bool inSlop = !slopRect || PtInRect(where, slopRect);
		Point offset = dragGrayOffset(where, startPt, limitRect, axis);
		Rect next = box;

		OffsetRect(&next, (short) (offset.h - startPt.h), (short) (offset.v - startPt.v));
		if (showing && (!inSlop || !EqualRect(&next, &shown)))
		{
			_HIClassicScreenGrayOutline(&shown, -1, -1, -1);
			showing = false;
		}
		if (inSlop && !showing && theRgn)
		{
			_HIClassicScreenGrayOutline(&next, -1, -1, -1);
			shown = next;
			showing = true;
		}
		if (actionProc)
			actionProc();
		down = trackMouseStep(&where);
	}
	if (showing)
		_HIClassicScreenGrayOutline(&shown, -1, -1, -1);
	if (slopRect && !PtInRect(where, slopRect))
		return (long) 0x80008000;

	Point offset = dragGrayOffset(where, startPt, limitRect, axis);

	return (long) (((unsigned long) (unsigned short) (offset.v - startPt.v) << 16) | (unsigned short) (offset.h - startPt.h));
}

// A box of the title bar on the classic screen (Inside Macintosh volume I, TrackGoAway; volume IV, TrackBox): highlighted (here
// inverted inside its outline) while the mouse is in it with the button down; true when the button goes up in it
static Boolean trackBoxOnScreen(WindowRef window, Point start, WindowPartCode part)
{
	struct HIClassicFrame frame = classicFrameOf(window);
	Rect box = _HIClassicFramePart(&frame, &window->content, part), inside = box;
	Point where = start;
	bool lit = false;

	if (EmptyRect(&box))
		return false;
	InsetRect(&inside, 1, 1);
	for (bool down = true; down;)
	{
		bool in = PtInRect(where, &box);

		if (in != lit)
		{
			_HIClassicScreenInvert(&inside);
			lit = in;
		}
		down = trackMouseStep(&where);
	}
	if (lit)
		_HIClassicScreenInvert(&inside);
	return PtInRect(where, &box);
}

// The close box of a window of the window system is the window system's: its close request reaches the program as
// kEventWindowClose. A program of the classic Window Manager that took no Carbon handler for it learns of a click in
// the go-away box from a mouse-down, FindWindow() and TrackGoAway(), so that is what it is given. False for a window
// without a close box and for one that is no classic window of the window system.
Boolean _HIWindowClickGoAway(WindowRef window, Point* where)
{
	if (!IsValidWindowPtr(window) || !window->classic || window->screen || !hasTitleBar(window) ||
		!(window->attributes & kWindowCloseBoxAttribute))
		return false;

	Rect box = boxOf(window, kCloseBoxLeft);

	where->v = (short) ((box.top + box.bottom) / 2);
	where->h = (short) ((box.left + box.right) / 2);
	window->goAwayClicked = true;
	// only the front window shows its go-away box; FindWindow() at the point has to name this window
	SelectWindow(window);
	return true;
}

static Boolean trackBox(WindowRef window, Point start, int left)
{
	if (!IsValidWindowPtr(window))
		return false;
	if (left == kCloseBoxLeft && window->goAwayClicked)
	{
		Rect box = boxOf(window, left);

		window->goAwayClicked = false;
		// the button was clicked and released on the window system's box already
		if (inRect(&box, start))
			return true;
	}
#ifndef __LP64__
	if (usesDefinition(window))
		return left == kCollapseBoxLeft ? false : trackBoxWithDefinition(window, start, left == kCloseBoxLeft ? inGoAway : inZoomOut);
#endif
	if (!hasTitleBar(window))
		return false;
	if (window->screen)
		return left == kCollapseBoxLeft ? false : trackBoxOnScreen(window, start, left == kCloseBoxLeft ? inGoAway : inZoomOut);

	Rect box = boxOf(window, left);

	// The window system draws the frame, so the box is not highlighted while the button is down
	Point end = trackUntilMouseUp(start);

	return inRect(&box, end);
}

static Boolean trackWindowWidget(WindowRef window, Point point, WindowPartCode part, SInt16 left)
{
	if (!IsValidWindowPtr(window))
		return false;
#if !__LP64__
	RetainWindow(window);
	window->widgetHilite = part + (part == inCollapseBox ? wInCollapseBox - inCollapseBox : wInGoAway - inGoAway);
#endif
	Boolean hit = trackBox(window, point, left);
#if !__LP64__
	window->widgetHilite = wNoHit;
	ReleaseWindow(window);
#endif
	return hit;
}

Boolean TrackGoAway(WindowRef window, Point thePt)
{
	return trackWindowWidget(window, thePt, inGoAway, kCloseBoxLeft);
}

Boolean TrackBox(WindowRef window, Point thePt, WindowPartCode partCode)
{
	if (partCode == inCollapseBox)
		return trackWindowWidget(window, thePt, partCode, kCollapseBoxLeft);
	if (partCode == inZoomIn || partCode == inZoomOut)
		return trackWindowWidget(window, thePt, partCode, kZoomBoxLeft);
	return false;
}

// The window goes to its user state (inZoomIn) or its standard state (any other part code). The user state is
// that of SetWindowUserState(), the place the window was made at (see CreateNewWindow), or the place the user put
// the window at in the window system.
// QUIRK: a move or resize by the program is not a new user state. Evidence: black-box observation on Mojave 10.14.4
// i386 (tier 2, probe-wm.c: MoveWindow() and SizeWindow() before a zoom out, the window comes back to the state
// it was made with).
// QUIRK: front is not honored: the window does not come to the front when it is true (documented as making it the
// frontmost and active window), and a window without a zoom attribute is not zoomed. Evidence: black-box
// observation on Mojave 10.14.4 i386 (tier 2, probe-wm.c: a window behind another zoomed out with front true; a
// document window made without zoom box).
// Test: test_classic_zoom_window in tests/src/classic_window_manager.c
// The standard state is the content bounds of the window zoomed out as far as it goes; the program may give it, otherwise it is
// what the Window Manager works out for the screen
Rect* GetWindowStandardState(WindowRef window, Rect* rect)
{
	if (!IsValidWindowPtr(window) || !rect)
		return rect;
	*rect = standardContentOf(window);
	return rect;
}

void SetWindowStandardState(WindowRef window, const Rect* rect)
{
	if (!IsValidWindowPtr(window) || !rect)
		return;
	window->standardState = *rect;
	window->hasStandardState = true;
}

Rect* GetWindowUserState(WindowRef window, Rect* rect)
{
	if (!IsValidWindowPtr(window) || !rect)
		return rect;
	*rect = window->userContent;
	return rect;
}

void SetWindowUserState(WindowRef window, const Rect* rect)
{
	if (!IsValidWindowPtr(window) || !rect)
		return;
	window->userContent = *rect;
}

// Floating windows (the windows of the class kFloatingWindowClass) go off the screen and come back as a group. A suspend or a
// Hide of the application does it too; HideFloatingWindows() and ShowFloatingWindows() do it on the program's call.
static bool g_floatingWindowsHidden;

OSStatus HideFloatingWindows(void)
{
	WindowRef* list;
	ItemCount count = 0;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
		count++;
	list = malloc((count + 1) * sizeof(WindowRef));
	count = 0;
	for (struct OpaqueWindowPtr* w = g_windows; list && w; w = w->next)
		list[count++] = w;
	g_floatingWindowsHidden = true;
	pthread_mutex_unlock(&g_lock);
	if (!list)
		return memFullErr;
	for (ItemCount i = count; i > 0; i--)
	{
		WindowRef w = list[i - 1];

		if (w->windowClass == kFloatingWindowClass && w->visible && !w->appHidden)
		{
			w->appHidden = true;
			w->floatingHidden = true;
			orderWindowSystem(w, kCGSOrderOut);
		}
	}
	free(list);
	return noErr;
}

OSStatus ShowFloatingWindows(void)
{
	WindowRef* list;
	ItemCount count = 0;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
		count++;
	list = malloc((count + 1) * sizeof(WindowRef));
	count = 0;
	for (struct OpaqueWindowPtr* w = g_windows; list && w; w = w->next)
		list[count++] = w;
	g_floatingWindowsHidden = false;
	pthread_mutex_unlock(&g_lock);
	if (!list)
		return memFullErr;
	for (ItemCount i = count; i > 0; i--)
	{
		WindowRef w = list[i - 1];

		if (w->floatingHidden)
		{
			w->floatingHidden = false;
			w->appHidden = false;
			if (w->visible && !w->collapsed)
				orderWindowSystem(w, kCGSOrderAbove);
		}
	}
	free(list);
	return noErr;
}

Boolean AreFloatingWindowsVisible(void)
{
	return !g_floatingWindowsHidden;
}

void ZoomWindow(WindowRef window, WindowPartCode partCode, Boolean front)
{
	if (!IsValidWindowPtr(window) || !canZoom(window))
		return;
	zoomWindowTo(window, partCode != inZoomIn);
}

// The size the window has for the point the mouse is at, in the limits of bBox (GrowWindow)
static void grownSize(WindowRef window, Point start, Point where, const Rect* bBox, long* width, long* height)
{
	*width = window->content.right - window->content.left + (where.h - start.h);
	*height = window->content.bottom - window->content.top + (where.v - start.v);
	if (bBox)
	{
		*width = MAX(MIN(*width, (long) bBox->right), (long) bBox->left);
		*height = MAX(MIN(*height, (long) bBox->bottom), (long) bBox->top);
	}
	*width = MAX(*width, 1);
	*height = MAX(*height, 1);
}

// GrowWindow on the classic screen (Inside Macintosh volume I, GrowWindow): while the button is down a dotted gray outline of the
// window in the size it would have follows the mouse, its top left corner where it is, with the lines that mark off the title bar
// and the scroll bars (15 pixels in from the right and the bottom of the content). The point the button went up at is the result.
static Point growOnScreen(WindowRef window, Point start, const Rect* bBox)
{
	Rect structure = structureOf(window), shown = { 0, 0, 0, 0 };
	Point where = start;
	bool showing = false;
	short titleRow = window->content.top > structure.top ? (short) (window->content.top - 1) : -1;
	short shadowRight = (short) (structure.right - window->content.right), shadowBottom = (short) (structure.bottom - window->content.bottom);

	for (bool down = true; down;)
	{
		long width, height;

		grownSize(window, start, where, bBox, &width, &height);

		Rect next = { structure.top, structure.left, (short) (window->content.top + height + shadowBottom),
			(short) (window->content.left + width + shadowRight) };

		if (!showing || !EqualRect(&next, &shown))
		{
			short column = (short) (window->content.left + width - 16), row = (short) (window->content.top + height - 16);

			if (showing)
				_HIClassicScreenGrayOutline(&shown, titleRow, (short) (shown.right - shadowRight - 16), (short) (shown.bottom - shadowBottom - 16));
			_HIClassicScreenGrayOutline(&next, titleRow, column, row);
			shown = next;
			showing = true;
		}
		down = trackMouseStep(&where);
	}
	if (showing)
		_HIClassicScreenGrayOutline(&shown, titleRow, (short) (shown.right - shadowRight - 16), (short) (shown.bottom - shadowBottom - 16));
	return where;
}

// The size that the user makes the window, as a long: the height in the high word and the width in the low
// one, kept in the limits of bBox (the smallest height and width in top and left, the largest in bottom and
// right); 0 when it is the size the window has. The window system draws no outline of the new size while
// the mouse button is down: the window is resized by the program (SizeWindow) when the call returns.
long GrowWindow(WindowRef window, Point startPt, const Rect* bBox)
{
	if (!IsValidWindowPtr(window))
		return 0;

	long width = window->content.right - window->content.left, height = window->content.bottom - window->content.top;
	Point end = window->screen ? growOnScreen(window, startPt, bBox) : trackUntilMouseUp(startPt);
	long newWidth = width + (end.h - startPt.h), newHeight = height + (end.v - startPt.v);

	if (bBox)
	{
		if (newWidth > bBox->right)
			newWidth = bBox->right;
		if (newWidth < bBox->left)
			newWidth = bBox->left;
		if (newHeight > bBox->bottom)
			newHeight = bBox->bottom;
		if (newHeight < bBox->top)
			newHeight = bBox->top;
	}
	if (newWidth < 1)
		newWidth = 1;
	if (newHeight < 1)
		newHeight = 1;
	if (newWidth > 0xFFFF)
		newWidth = 0xFFFF;
	if (newHeight > 0xFFFF)
		newHeight = 0xFFFF;
	if (newWidth == width && newHeight == height)
		return 0;
	return (newHeight << 16) | newWidth;
}

// The grow icon: the 15 by 15 pixels in the bottom right corner of the port, gray, with a line along the top and
// the left side and four diagonal strokes. Observed on Mojave 10.14.4 i386 (tier 2, probe-wm.c: the pixels of the
// corner of a document window with the grow box after DrawGrowIcon()): the same whether the window is active or
// highlighted or not, opaque (the white inside replaces what was there), not cut by the clip region of the port, and
// nothing for a window without the grow box.
// Test: test_classic_draw_grow_icon in tests/src/classic_window_manager.c
// DrawGrowIcon on the classic screen (Inside Macintosh volume I, DrawGrowIcon; Macintosh Toolbox Essentials, DrawGrowIcon): the
// lines that mark off the scroll bars, 15 pixels in from the right and the bottom of the port rectangle, where a scroll bar has its
// border (its rectangle is that of the area and the window frame, right - 15 to right + 1), and in the corner they are the border of
// the size box, which an inactive window has empty. It is drawn with QuickDraw in the window's port. The size box's picture
// (two overlapping squares) is our own. It is drawn inside the port's clip region, which a program sets to the 15 by 15 corner to have
// the size box without the lines.
// Test: tests/m68k-classic/growclip1, tests/src/classic_screen_grow_icon_lines.c
static void drawGrowIconOnScreen(WindowRef window)
{
	GrafPtr saved;
	Rect r;

	GetPort(&saved);
	SetPortWindowPort(window);
	GetPortBounds(window->port, &r);
	PenNormal();

	// (on a screen with narrow pixels the room at the right and the picture have more of them)
	const short across = _HIClassicScreenPixelsAcross(), width = _HIClassicScreenSizeBoxWidth();
	Rect box = { (short) (r.bottom - 15), (short) (r.right - width), r.bottom, r.right };

	EraseRect(&box);
	PenSize(across, 1);
	MoveTo((short) (r.right - width), r.top);
	LineTo((short) (r.right - width), (short) (r.bottom - 1));
	PenNormal();
	MoveTo(r.left, (short) (r.bottom - 15));
	LineTo((short) (r.right - 1), (short) (r.bottom - 15));
	if (window->hilited)
	{
		const short left = (short) (box.left + (across > 1 ? 4 : 3));
		Rect large = { (short) (box.top + 5), (short) (left + 2 * across), (short) (box.top + 13), (short) (left + 10 * across - (across > 1 ? 2 : 0)) };
		Rect small = { (short) (box.top + 3), left, (short) (box.top + 9), (short) (left + 6 * across) };

		PenSize(across, 1);

		FrameRect(&large);
		EraseRect(&small);
		FrameRect(&small);
		PenNormal();
	}
	SetPort(saved);
}

void DrawGrowIcon(WindowRef window)
{
	if (IsValidWindowPtr(window) && window->screen && window->port)
	{
#ifndef __LP64__
		if (window->defProc && window->defReady)
			drawGrowIconWithDefinition(window);
		else
#endif
		if (window->attributes & kWindowResizableAttribute)
			drawGrowIconOnScreen(window);
		return;
	}
	static const unsigned char kIcon[kGrowSize][kGrowSize] = {
		{ 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0 },
		{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF },
		{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF },
		{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xE3, 0xFF },
		{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xE3, 0x99, 0xFF },
		{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xE2, 0x99, 0xED, 0xFF },
		{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xE2, 0x99, 0xED, 0xFF, 0xFF },
		{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xE0, 0x99, 0xED, 0xFF, 0xE3, 0xFF },
		{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xDF, 0x99, 0xED, 0xFF, 0xE3, 0x99, 0xFF },
		{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xDF, 0x99, 0xED, 0xFF, 0xE1, 0x99, 0xED, 0xFF },
		{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xDF, 0x99, 0xED, 0xFF, 0xE1, 0x99, 0xED, 0xFF, 0xFF },
		{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xDD, 0x99, 0xED, 0xFF, 0xE1, 0x99, 0xED, 0xFF, 0xE1, 0xFF },
		{ 0xE0, 0xFF, 0xFF, 0xFF, 0xE1, 0x99, 0xED, 0xFF, 0xE1, 0x99, 0xED, 0xFF, 0xE1, 0x99, 0xFF },
		{ 0xE0, 0xFF, 0xFF, 0xE1, 0x99, 0xED, 0xFF, 0xE1, 0x99, 0xED, 0xFF, 0xE1, 0x99, 0xED, 0xFF },
		{ 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF },
	};

	if (!IsValidWindowPtr(window) || !window->port || !(window->attributes & kWindowResizableAttribute) ||
		window->windowClass == kSheetWindowClass || !hasTitleBar(window))
		return;

	// The pixels of the port are written directly, which is what leaves out its clip region. A pixel is gray, opaque,
	// so the order of the channels does not matter.
	PixMapHandle pixMap = _QDPortPixMap(window->port);
	int width = window->content.right - window->content.left, height = window->content.bottom - window->content.top;

	if (!pixMap || width < kGrowSize || height < kGrowSize)
		return;

	unsigned char* base = (unsigned char*) _QDPortOriginPixels(window->port);
	long rowBytes = GetPixRowBytes(pixMap);
	short depth = GetPixDepth(pixMap);
	int bytes = depth / 8;

	// A window that reaches past the display has pixels only for the part of it on the display (its pixel map is the display's
	// rectangle in the port's coordinates), and the pixels of the icon that are not on it are left out
	Rect portBounds, pixelBounds = (*pixMap)->bounds;

	GetPortBounds(window->port, &portBounds);
	for (int y = 0; y < kGrowSize; y++)
	{
		int localY = portBounds.top + height - kGrowSize + y;

		if (localY < pixelBounds.top || localY >= pixelBounds.bottom)
			continue;

		unsigned char* row = base + (long) (height - kGrowSize + y) * rowBytes + (width - kGrowSize) * bytes;

		for (int x = 0; x < kGrowSize; x++)
		{
			int localX = portBounds.left + width - kGrowSize + x;
			unsigned char gray = kIcon[y][x];

			if (localX < pixelBounds.left || localX >= pixelBounds.right)
				continue;

			if (depth == 32)
			{
				row[x * 4] = row[x * 4 + 1] = row[x * 4 + 2] = gray;
				row[x * 4 + 3] = 0xFF;
			}
			else if (depth == 16)
			{
				// 1-5-5-5 with the three channels the same, in the byte order of the port
				unsigned short v = (unsigned short) ((gray >> 3) * 0x421);

				if ((*pixMap)->pixelFormat == 0x4C353535)
				{
					row[x * 2] = v & 0xFF;
					row[x * 2 + 1] = v >> 8;
				}
				else
				{
					row[x * 2] = v >> 8;
					row[x * 2 + 1] = v & 0xFF;
				}
			}
			else if (depth == 8)
			{
				// the entry of the port's table that is nearest to this gray
				RGBColor color = { (UInt16) (gray << 8 | gray), (UInt16) (gray << 8 | gray), (UInt16) (gray << 8 | gray) };
				CTabHandle table = (*pixMap)->pmTable;
				long best = 0;
				long long bestDistance = -1;

				for (long i = 0; table && *table && i <= (*table)->ctSize; i++)
				{
					long long dr = (long long) (*table)->ctTable[i].rgb.red - color.red;
					long long dg = (long long) (*table)->ctTable[i].rgb.green - color.green;
					long long db = (long long) (*table)->ctTable[i].rgb.blue - color.blue;
					long long distance = dr * dr + dg * dg + db * db;

					if (bestDistance < 0 || distance < bestDistance)
					{
						bestDistance = distance;
						best = i;
					}
				}
				row[x] = (unsigned char) best;
			}
		}
	}

}

#pragma mark Other

WindowRef GetFrontWindowOfClass(WindowClass windowClass, Boolean mustBeVisible)
{
	WindowRef found = NULL;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
	{
		if ((windowClass == kAllWindowClasses || w->windowClass == windowClass) && (w->visible || !mustBeVisible))
		{
			found = w;
			break;
		}
	}
	pthread_mutex_unlock(&g_lock);
	return found;
}

Boolean IsWindowUpdatePending(WindowRef window)
{
	return IsValidWindowPtr(window) && !EmptyRgn(window->updateRegion);
}

OSStatus HIWindowFlush(WindowRef window)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (window->port)
		QDFlushPortBuffer(window->port, NULL);
	return noErr;
}

Boolean IsWindowHilited(WindowRef window)
{
	return IsValidWindowPtr(window) && window->hilited;
}

// Sets the highlighting of the window on its own: no activate event, and the window system draws the frame
// by the state of the window system's window, which this does not change. The highlighting of a window that is
// activated or deactivated follows the activation (see setActive).
// QUIRK: highlighting the frontmost window also makes it the active one (IsWindowActive()), without an event,
// where it was not active; a window behind the frontmost one is only highlighted. Not documented. Evidence:
// black-box observation on Mojave 10.14.4 i386 (tier 2, probe-wm.c: a deactivated frontmost window, then a window
// behind it, a hidden one and the frontmost one highlighted).
// Test: test_classic_hilite_window in tests/src/classic_window_manager.c
void HiliteWindow(WindowRef window, Boolean fHilite)
{
	if (!IsValidWindowPtr(window))
		return;

	bool changed = window->hilited != (fHilite != 0);

	window->hilited = fHilite != 0;
	syncRecord(window);
	if (changed)
		repaintFrameOnScreen(window);
	if (fHilite && !window->active && window == FrontWindow() && canActivate(window))
	{
		window->active = true;
		if (!isFloating(window) && !g_activeWindow)
		{
			g_activeWindow = window;
			mainWindowChosen(window);
		}
		_HIControlsWindowActivationChanged(window);
	}
}

// The part of the desktop that is not the menu bar: the union of the screens, less the menu bar of the main one
RgnHandle GetGrayRgn(void)
{
	static RgnHandle gray;
	CGDirectDisplayID displays[16];
	uint32_t count = 0;

	if (!gray)
		gray = NewRgn();
	if (!gray)
		return NULL;
	SetEmptyRgn(gray);
	if (CGGetActiveDisplayList(16, displays, &count) != kCGErrorSuccess)
		return gray;

	RgnHandle one = NewRgn();

	for (uint32_t i = 0; i < count; i++)
	{
		CGRect bounds = CGDisplayBounds(displays[i]);
		Rect r = { (short) bounds.origin.y, (short) bounds.origin.x, (short) (bounds.origin.y + bounds.size.height), (short) (bounds.origin.x + bounds.size.width) };

		if (CGDisplayIsMain(displays[i]))
			r.top += GetMBarHeight();
		RectRgn(one, &r);
		UnionRgn(gray, one, gray);
	}
	DisposeRgn(one);
	return gray;
}

// The GrayRgn low-memory global (Carbon's LowMem.h spelling): the region of the desktop, which GetGrayRgn() answers
static RgnHandle g_grayRgnOverride;

RgnHandle LMGetGrayRgn(void)
{
	return g_grayRgnOverride ? g_grayRgnOverride : GetGrayRgn();
}

// A program may store its own desktop region in the global; the Window Manager does not read it back, so the region is only given back to the
// program by LMGetGrayRgn until it stores NULL
void LMSetGrayRgn(RgnHandle value)
{
	g_grayRgnOverride = value;
}

// The GhostWindow low-memory global: the window that the Window Manager hides and brings back as the front window, with no effect of its own
// here (a window is hidden by HideWindow); a program that stores one reads it back
static WindowRef g_ghostWindow;

WindowRef LMGetGhostWindow(void)
{
	return g_ghostWindow;
}

void LMSetGhostWindow(WindowRef value)
{
	g_ghostWindow = value;
}

long PinRect(const Rect* theRect, Point thePt)
{
	if (!theRect)
		return 0;

	short h = thePt.h, v = thePt.v;

	if (h < theRect->left)
		h = theRect->left;
	if (h > theRect->right - 1)
		h = theRect->right - 1;
	if (v < theRect->top)
		v = theRect->top;
	if (v > theRect->bottom - 1)
		v = theRect->bottom - 1;
	return ((long) v << 16) | (unsigned short) h;
}

#endif

#ifndef __LP64__

#pragma mark The low-level routines of the classic Window Manager

// The routines that the higher-level Window Manager calls of the classic Mac OS are built on, which a program may call itself
// (Inside Macintosh volume I and Macintosh Toolbox Essentials, Window Manager, "Low-Level Routines"). They are served for the
// classic applications (the traps of the classic layer); Carbon does not have them. A window of the window system is composited
// by it, and the Window Manager has no desktop to paint. A window of the classic screen shares the screen with the others, which
// this file keeps in order, and so does a window of the window system whose port has the screen memory as its portBits
// (sharesScreen).

// CalcVis: the visible region of the window's port is its content less the structure of every window in front of it (and only
// where the desktop is, on the classic screen); empty for a window that is not shown
void _HIWindowCalcVis(WindowRef window)
{
	if (!IsValidWindowPtr(window) || !window->port)
		return;
	if (sharesScreen(window))
	{
		struct ScreenVisibility* v = screenVisibility();

		setScreenVisRgns(v);
		freeScreenVisibility(v);
		return;
	}

	RgnHandle vis = NewRgn();

	if (!vis)
		return;
	if (window->visible && !window->collapsed && !window->appHidden)
	{
		Rect portRect;

		GetPortBounds(window->port, &portRect);
		RectRgn(vis, &portRect);
	}
	SetPortVisibleRegion(window->port, vis);
	DisposeRgn(vis);
}

// What of a window of the window system is shown: its content less the structure of every window in front of it (windows of the window
// system are stacked by it in the order of this list). QuickDraw asks for it to decide which window a pixel that the program wrote into
// the screen's memory belongs to (_QDSetPortShownRegionProc). In the port's coordinates, the top left of the content at (0, 0); a new
// region, which the caller disposes of; empty for a window that is not shown, NULL for a port that is not a window's.
#ifndef __LP64__
extern void _QDSetPortShownRegionProc(RgnHandle (*proc)(CGrafPtr port));

static RgnHandle windowShownRegion(CGrafPtr port)
{
	RgnHandle shown = NewRgn(), one = NewRgn();

	if (!shown || !one)
	{
		if (shown)
			DisposeRgn(shown);
		if (one)
			DisposeRgn(one);
		return NULL;
	}
	Boolean found = false;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
	{
		if (w->port != port)
			continue;
		found = true;
		if (w->visible && !w->collapsed && !w->appHidden)
		{
			RectRgn(shown, &w->content);
			if (w->screen)
			{
				struct HIClassicFrame frame = classicFrameOf(w);

				_HIClassicFrameClipContent(&frame, &w->content, shown);
			}
			// from the front, down to the window
			for (struct OpaqueWindowPtr* in_front = g_windows; in_front && in_front != w; in_front = in_front->next)
			{
				// the windows of the classic screen cover each other in its memory, those of the window system among themselves
				if (in_front->screen != w->screen || !in_front->visible || in_front->collapsed || in_front->appHidden)
					continue;

				Rect structure = hostStructureOf(in_front);

				RectRgn(one, &structure);
				DiffRgn(shown, one, shown);
			}
			OffsetRgn(shown, (short) -w->content.left, (short) -w->content.top);
		}
		break;
	}
	pthread_mutex_unlock(&g_lock);
	DisposeRgn(one);
	if (!found)
	{
		DisposeRgn(shown);
		return NULL;
	}
	return shown;
}

__attribute__((constructor)) static void registerShownRegion(void)
{
	_QDSetPortShownRegionProc(windowShownRegion);
}

extern void _QDSetPaletteUpdateProc(void (*proc)(void));
extern Boolean _QDPaletteWantsUpdate(WindowRef window, Boolean frontmost);

// ActivatePalette changed the screen's colors: update events for the windows whose palettes ask for them
static void paletteUpdates(void)
{
	WindowRef front = FrontWindow();
	ItemCount count = 0, used = 0;

	pthread_mutex_lock(&g_lock);
	for (struct OpaqueWindowPtr* w = g_windows; w; w = w->next)
		count++;
	WindowRef* windows = calloc(count + 1, sizeof(*windows));
	for (struct OpaqueWindowPtr* w = g_windows; windows && w; w = w->next)
	{
		if (w->port && w->visible && !w->collapsed && !w->appHidden)
			windows[used++] = w;
	}
	pthread_mutex_unlock(&g_lock);

	for (ItemCount i = 0; i < used; i++)
	{
		Rect bounds;

		if (!_QDPaletteWantsUpdate(windows[i], windows[i] == front))
			continue;
		GetPortBounds(windows[i]->port, &bounds);
		InvalWindowRect(windows[i], &bounds);
	}
	free(windows);
}

__attribute__((constructor)) static void registerPaletteUpdates(void)
{
	_QDSetPaletteUpdateProc(paletteUpdates);
}
#endif

// CalcVisBehind: CalcVis for the window and every window behind it (clobbered, the part of the desktop that changed, in global
// coordinates, only says which of them can have changed)
void _HIWindowCalcVisBehind(WindowRef start, RgnHandle clobbered)
{
	(void) clobbered;
	if (!IsValidWindowPtr(start))
		return;
	for (WindowRef w = start; w; w = GetNextWindow(w))
		_HIWindowCalcVis(w);
}

// The part of clobbered (global, NULL for the whole window) that is in the window's content and visible, in the port's
// coordinates
static RgnHandle exposedContent(WindowRef window, RgnHandle clobbered)
{
	RgnHandle exposed = NewRgn(), vis = NewRgn();
	Rect portRect;

	if (!exposed || !vis)
	{
		if (exposed)
			DisposeRgn(exposed);
		if (vis)
			DisposeRgn(vis);
		return NULL;
	}
	GetPortBounds(window->port, &portRect);
	if (clobbered)
	{
		CopyRgn(clobbered, exposed);
		OffsetRgn(exposed, (short) (portRect.left - window->content.left), (short) (portRect.top - window->content.top));
	}
	else
		RectRgn(exposed, &portRect);
	GetPortVisibleRegion(window->port, vis);
	SectRgn(exposed, vis, exposed);
	DisposeRgn(vis);
	return exposed;
}

// PaintOne: the window's frame is drawn again where clobbered (global) covers it, and the part of its content that clobbered
// exposes goes into its update region, for an update event. A NIL window is the desktop, painted again in its pattern where
// clobbered covers it. Without a clobbered region, all of the window (or of the desktop).
void _HIWindowPaintOne(WindowRef window, RgnHandle clobbered)
{
	Rect area;

	if (!window)
	{
		if (!_HIClassicScreenOn())
			return;
		if (clobbered)
			GetRegionBounds(clobbered, &area);
		else
			GetRegionBounds(GetGrayRgn(), &area);
		_HIClassicScreenInvalidate(&area);
		return;
	}
	if (!IsValidWindowPtr(window) || !window->port || !window->visible || window->collapsed || window->appHidden)
		return;

	RgnHandle exposed = exposedContent(window, clobbered);

	if (exposed)
	{
		if (!EmptyRgn(exposed))
			InvalWindowRgn(window, exposed);
		DisposeRgn(exposed);
	}
	if (window->screen)
	{
		Rect structure = structureOf(window);

		if (clobbered)
		{
			GetRegionBounds(clobbered, &area);
			if (!SectRect(&area, &structure, &area))
				return;
		}
		else
			area = structure;
		_HIClassicScreenInvalidate(&area);
	}
}

// PaintBehind: PaintOne for the window and every window behind it, and for the desktop
void _HIWindowPaintBehind(WindowRef start, RgnHandle clobbered)
{
	if (start && !IsValidWindowPtr(start))
		return;
	for (WindowRef w = start; w; w = GetNextWindow(w))
		_HIWindowPaintOne(w, clobbered);
	_HIWindowPaintOne(NULL, clobbered);
}

// The Window Manager port (GetWMgrPort): a port that occupies all of the main screen (Macintosh Toolbox Essentials, Window
// Manager, "GetWMgrPort"), in which the classic Window Manager draws what is outside the windows: the bounds of the main device,
// made when it is first asked for; its visible region is the desktop (GrayRgn: the screen less the menu bar) and its clipping region is wide open
// until ClipAbove sets it. Outside the classic screen its pixels are its own: the screen is composited by the window system
// from the windows' ports, so what a program draws there is not seen. On the classic screen they are the screen's.
static CGrafPtr g_wmgrPort;
// The screen's pixels that the port draws into (the classic screen), as it last took them
static struct { Ptr base; short rowBytes; short depth; } g_wmgrPixels;

// On the classic screen the port's pixels are the screen's (the main device's pixel map): what a program draws there, and what a
// window definition function draws, is on the screen. The screen's pixels change when a program sets another depth, so the
// port takes them again then.
static void bindWMgrPortToScreen(void)
{
#ifndef __LP64__
	GDHandle device;
	PixMapHandle pixels;

	if (!g_wmgrPort || !_HIClassicScreenOn() || !(device = GetMainDevice()) || !(pixels = (*device)->gdPMap) || !*pixels ||
		!(*pixels)->baseAddr)
		return;
	// The scratch world starts as 1 by 1 so that it does not allocate a screen-sized block from the classic heap. Once it borrows
	// the screen's pixels, its public port rectangle is the screen rectangle all the same.
	SetPortBounds(g_wmgrPort, &(*device)->gdRect);
	if (g_wmgrPixels.base == (*pixels)->baseAddr && g_wmgrPixels.rowBytes == (*pixels)->rowBytes &&
		g_wmgrPixels.depth == (*pixels)->pixelSize)
		return;
	_QDPortUsePixels(g_wmgrPort, pixels);
	g_wmgrPixels.base = (*pixels)->baseAddr;
	g_wmgrPixels.rowBytes = (*pixels)->rowBytes;
	g_wmgrPixels.depth = (*pixels)->pixelSize;
#endif
}

void _HIWindowGetWMgrPort(GrafPtr* wPort)
{
	if (!wPort)
		return;
	if (!g_wmgrPort)
	{
		GDHandle device = GetMainDevice();
		PixMapHandle pixels = device ? (*device)->gdPMap : NULL;
		GWorldPtr world = NULL;

		if (pixels && *pixels)
		{
			Rect bounds = (*device)->gdRect;

			// On the classic screen the port is given the screen's pixels below, so the world needs none of its own: a block of
			// the size of the screen would take that much from the program's heap, which a program of the time has little of.
			if (_HIClassicScreenOn())
				SetRect(&bounds, 0, 0, 1, 1);
			// one bit a pixel, a world of the system's (the Window Manager port of a Mac draws into the screen and has no pixel image
			// in the program's heap): the pixels of a port outside the classic screen are its own and nothing shows them (on the
			// classic screen the port is given the screen's, below)
			if (_QDNewSystemGWorld(&world, 1, &bounds) != noErr)
				world = NULL;
		}
		if (world)
		{
			RgnHandle wide = NewRgn();

			SetPortVisibleRegion(world, GetGrayRgn());
			if (wide)
			{
				SetRectRgn(wide, -32767, -32767, 32767, 32767);
				SetPortClipRegion(world, wide);
				DisposeRgn(wide);
			}
			g_wmgrPort = world;
		}
	}
	bindWMgrPortToScreen();
	*wPort = (GrafPtr) g_wmgrPort;
}

// ClipAbove: the clipping region of the Window Manager port becomes the part of the desktop that is in its clipping region, less the
// structure of every shown window in front of the window (Macintosh Toolbox Essentials, Window Manager, "ClipAbove"). The port's
// coordinates are global ones.
void _HIWindowClipAbove(WindowRef window)
{
	GrafPtr port = NULL;
	RgnHandle clip, one;

	if (!IsValidWindowPtr(window))
		return;
	_HIWindowGetWMgrPort(&port);
	if (!port || !(clip = NewRgn()))
		return;
	if (!(one = NewRgn()))
	{
		DisposeRgn(clip);
		return;
	}
	GetPortClipRegion((CGrafPtr) port, clip);
	SectRgn(clip, GetGrayRgn(), clip);
	for (WindowRef w = GetWindowList(); w && w != window; w = GetNextWindow(w))
	{
		if (!w->visible || w->collapsed || w->appHidden)
			continue;
		Rect structure = hostStructureOf(w);

		RectRgn(one, &structure);
		DiffRgn(clip, one, clip);
	}
	SetPortClipRegion((CGrafPtr) port, clip);
	DisposeRgn(one);
	DisposeRgn(clip);
}

// SaveOld and DrawNew (Macintosh Toolbox Essentials, Window Manager): SaveOld keeps the window's structure and content regions (the
// global variables OldStructure and OldContent of the classic Window Manager); DrawNew erases what is in the old or the new state but
// not both, (OldStructure XOR NewStructure) UNION (OldContent XOR NewContent), that is, paints the windows behind and the desktop
// there again, the window's own frame included, and, with update, also updates it: the part of the window's content in it goes into
// the window's update region. A DrawNew without a SaveOld does nothing.
static RgnHandle g_oldStructure, g_oldContent;
static WindowRef g_oldWindow;

static void windowRegions(WindowRef window, RgnHandle structure, RgnHandle content)
{
	Rect r = structureOf(window);

	if (window->visible && !window->collapsed && !window->appHidden)
	{
		RectRgn(structure, &r);
		RectRgn(content, &window->content);
	}
	else
	{
		SetEmptyRgn(structure);
		SetEmptyRgn(content);
	}
}

void _HIWindowSaveOld(WindowRef window)
{
	if (!IsValidWindowPtr(window))
		return;
	if (!g_oldStructure)
		g_oldStructure = NewRgn();
	if (!g_oldContent)
		g_oldContent = NewRgn();
	if (!g_oldStructure || !g_oldContent)
		return;
	windowRegions(window, g_oldStructure, g_oldContent);
	g_oldWindow = window;
}

void _HIWindowDrawNew(WindowRef window, Boolean update)
{
	RgnHandle structure, content, erased;

	if (!IsValidWindowPtr(window) || window != g_oldWindow)
		return;
	g_oldWindow = NULL;
	structure = NewRgn();
	content = NewRgn();
	erased = NewRgn();
	if (structure && content && erased)
	{
		windowRegions(window, structure, content);
		XorRgn(g_oldStructure, structure, structure);
		XorRgn(g_oldContent, content, content);
		UnionRgn(structure, content, erased);
		if (!EmptyRgn(erased))
		{
			// the windows behind and the desktop; then the window itself, whose content is only updated when asked
			_HIWindowPaintBehind(GetNextWindow(window), erased);
			_HIWindowCalcVisBehind(window, erased);
			if (update)
				_HIWindowPaintOne(window, erased);
			else if (window->screen)
			{
				Rect area, frame = structureOf(window);

				GetRegionBounds(erased, &area);
				if (SectRect(&area, &frame, &area))
					_HIClassicScreenInvalidate(&area);
			}
		}
	}
	if (structure)
		DisposeRgn(structure);
	if (content)
		DisposeRgn(content);
	if (erased)
		DisposeRgn(erased);
}

#endif

#if !__LP64__
WindowDefUPP NewWindowDefUPP(WindowDefProcPtr userRoutine)
{
	return userRoutine;
}

WindowPaintUPP NewWindowPaintUPP(WindowPaintProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeWindowDefUPP(WindowDefUPP userUPP)
{
}

void DisposeWindowPaintUPP(WindowPaintUPP userUPP)
{
}

long InvokeWindowDefUPP(short varCode, WindowRef window, short message, long param, WindowDefUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(varCode, window, message, param) : 0;
}

OSStatus InvokeWindowPaintUPP(GDHandle device, GrafPtr qdContext, WindowRef window, RgnHandle inClientPaintRgn,
	RgnHandle outSystemPaintRgn, void* refCon, WindowPaintUPP userUPP)
{
	if (!userUPP)
		return paramErr;
	return _MixedModeCallableProc(userUPP)(device, qdContext, window, inClientPaintRgn, outSystemPaintRgn, refCon);
}

ItemCount GetWindowRetainCount(WindowRef inWindow)
{
	return IsValidWindowPtr(inWindow) ? atomic_load(&inWindow->retainCount) : 0;
}

OSStatus GetWindowOwnerCount(WindowRef window, UInt32* outCount)
{
	if (!outCount)
		return paramErr;
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	*outCount = GetWindowRetainCount(window);
	return noErr;
}

OSStatus RetainWindow(WindowRef inWindow)
{
	if (!IsValidWindowPtr(inWindow) || inWindow->foreign)
		return errInvalidWindowPtr;
	int count = atomic_load(&inWindow->retainCount);

	while (count > 0 && count < INT_MAX)
	{
		if (atomic_compare_exchange_weak(&inWindow->retainCount, &count, count + 1))
			return noErr;
	}
	return count == 0 ? errInvalidWindowPtr : memFullErr;
}

OSStatus CloneWindow(WindowRef window)
{
	return RetainWindow(window);
}

ItemCount GetWindowGroupRetainCount(WindowGroupRef inGroup)
{
	return inGroup ? atomic_load(&inGroup->retainCount) : 0;
}

OSStatus SetWindowGroupName(WindowGroupRef inGroup, CFStringRef inName)
{
	if (!inGroup)
		return windowGroupInvalidErr;
	if (inName && CFGetTypeID(inName) != CFStringGetTypeID())
		return paramErr;
	CFStringRef name = inName ? CFStringCreateCopy(NULL, inName) : NULL;

	if (inName && !name)
		return memFullErr;
	if (inGroup->name)
		CFRelease(inGroup->name);
	inGroup->name = name;
	return noErr;
}

OSStatus CopyWindowGroupName(WindowGroupRef inGroup, CFStringRef* outName)
{
	if (!inGroup)
		return windowGroupInvalidErr;
	if (!outName)
		return paramErr;
	*outName = inGroup->name ? CFRetain(inGroup->name) : NULL;
	return noErr;
}

OSStatus GetWindowGroupAttributes(WindowGroupRef inGroup, WindowGroupAttributes* outAttributes)
{
	if (!inGroup)
		return windowGroupInvalidErr;
	if (!outAttributes)
		return paramErr;
	*outAttributes = inGroup->attributes;
	return noErr;
}

static bool groupContainsGroup(WindowGroupRef container, WindowGroupRef group)
{
	// Existing group parent links can contain a cycle.
	WindowGroupRef fast = group;
	while (group)
	{
		if (group == container)
			return true;
		group = GetWindowGroupParent(group);
		fast = fast ? GetWindowGroupParent(fast) : NULL;
		fast = fast ? GetWindowGroupParent(fast) : NULL;
		if (group && group == fast)
		{
			WindowGroupRef cycle = group;
			do
			{
				if (cycle == container)
					return true;
				cycle = GetWindowGroupParent(cycle);
			} while (cycle != group);
			return false;
		}
	}
	return false;
}

Boolean IsWindowContainedInGroup(WindowRef inWindow, WindowGroupRef inGroup)
{
	return inGroup && groupContainsGroup(inGroup, GetWindowGroup(inWindow));
}

WindowRef GetWindowGroupOwner(WindowGroupRef inGroup)
{
	pthread_mutex_lock(&g_groupLock);
	WindowRef owner = inGroup && inGroup != &g_rootGroup ? inGroup->owner : NULL;
	pthread_mutex_unlock(&g_groupLock);
	return owner;
}

OSStatus SetWindowGroupOwner(WindowGroupRef inGroup, WindowRef inWindow)
{
	if (!inGroup || inGroup == &g_rootGroup)
		return windowGroupInvalidErr;
	if (inWindow && !IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	pthread_mutex_lock(&g_groupLock);
	inGroup->owner = inWindow;
	pthread_mutex_unlock(&g_groupLock);
	updateGroupVisibility(&g_rootGroup);
	return noErr;
}

WindowGroupRef GetWindowGroupSibling(WindowGroupRef inGroup, Boolean inNextGroup)
{
	if (!inGroup || inGroup == &g_rootGroup)
		return NULL;
	WindowGroupRef sibling = NULL;

	pthread_mutex_lock(&g_groupLock);
	// GUESS: sibling groups with no explicit order are visited in creation order, newest first.
	if (inNextGroup)
	{
		for (WindowGroupRef group = inGroup->nextGroup; group; group = group->nextGroup)
		{
			if (group->parent == inGroup->parent)
			{
				sibling = group;
				break;
			}
		}
	}
	else
	{
		for (WindowGroupRef group = g_groups; group && group != inGroup; group = group->nextGroup)
		{
			if (group->parent == inGroup->parent)
				sibling = group;
		}
	}
	pthread_mutex_unlock(&g_groupLock);
	return sibling;
}

static bool groupWindowMatches(WindowRef window, WindowGroupRef group, WindowGroupContentOptions options)
{
	if ((options & kWindowGroupContentsVisible) && (!window->visible || window->collapsed || window->appHidden))
		return false;
	WindowGroupRef parent = window->group;
	if (!parent && window->windowClass < kClassGroupCount)
		parent = g_classGroups[window->windowClass];
	if (parent == group)
		return true;
	if (!(options & kWindowGroupContentsRecurse))
		return false;
	return parent ? groupContainsGroup(group, parent) : group == &g_rootGroup;
}

OSStatus GetWindowGroupContents(WindowGroupRef inGroup, WindowGroupContentOptions inOptions, ItemCount inAllowedItems,
	ItemCount* outNumItems, void** outItems)
{
	if (!inGroup)
		return windowGroupInvalidErr;
	if (!outNumItems || (inAllowedItems && !outItems))
		return paramErr;
	ItemCount count = 0;
	if (inOptions & kWindowGroupContentsReturnWindows)
	{
		pthread_mutex_lock(&g_lock);
		for (WindowRef window = g_windows; window; window = window->next)
		{
			if (groupWindowMatches(window, inGroup, inOptions))
			{
				if (count < inAllowedItems)
					outItems[count] = window;
				count++;
			}
		}
		pthread_mutex_unlock(&g_lock);
	}
	else
	{
		pthread_mutex_lock(&g_groupLock);
		for (WindowGroupRef group = g_groups; group; group = group->nextGroup)
		{
			WindowGroupRef parent = GetWindowGroupParent(group);
			bool contained = parent == inGroup ||
				((inOptions & kWindowGroupContentsRecurse) && groupContainsGroup(inGroup, parent));
			if (group != inGroup && contained)
			{
				if (count < inAllowedItems)
					outItems[count] = group;
				count++;
			}
		}
		pthread_mutex_unlock(&g_groupLock);
	}
	// GUESS: report the number of matches even when the caller can hold fewer.
	*outNumItems = count;
	return noErr;
}

ItemCount CountWindowGroupContents(WindowGroupRef inGroup, WindowGroupContentOptions inOptions)
{
	ItemCount count = 0;
	GetWindowGroupContents(inGroup, inOptions, 0, &count, NULL);
	return count;
}

OSStatus GetIndexedWindow(WindowGroupRef inGroup, UInt32 inIndex, WindowGroupContentOptions inOptions, WindowRef* outWindow)
{
	if (!inGroup)
		return windowGroupInvalidErr;
	if (!outWindow || !inIndex)
		return paramErr;

	*outWindow = NULL;
	pthread_mutex_lock(&g_lock);
	for (WindowRef window = g_windows; window; window = window->next)
	{
		if (groupWindowMatches(window, inGroup, inOptions) && --inIndex == 0)
		{
			*outWindow = window;
			break;
		}
	}
	pthread_mutex_unlock(&g_lock);
	return *outWindow ? noErr : errWindowNotFound;
}

OSStatus GetWindowIndex(WindowRef inWindow, WindowGroupRef inStartGroup, WindowGroupContentOptions inOptions, UInt32* outIndex)
{
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	if (!inStartGroup)
		return windowGroupInvalidErr;
	if (!outIndex)
		return paramErr;
	UInt32 index = 0;
	bool found = false;
	pthread_mutex_lock(&g_lock);
	for (WindowRef window = g_windows; window; window = window->next)
	{
		if (groupWindowMatches(window, inStartGroup, inOptions))
		{
			index++;
			if (window == inWindow)
			{
				found = true;
				break;
			}
		}
	}
	pthread_mutex_unlock(&g_lock);
	*outIndex = found ? index : 0;
	return found ? noErr : errWindowNotFound;
}

WindowPartCode MacFindWindow(Point thePoint, WindowRef* window)
{
	return FindWindow(thePoint, window);
}

OSStatus SetWindowAlternateTitle(WindowRef inWindow, CFStringRef inTitle)
{
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	if (inTitle && CFGetTypeID(inTitle) != CFStringGetTypeID())
		return paramErr;
	CFStringRef title = inTitle ? CFStringCreateCopy(NULL, inTitle) : NULL;

	if (inTitle && !title)
		return memFullErr;
	if (inWindow->alternateTitle)
		CFRelease(inWindow->alternateTitle);
	inWindow->alternateTitle = title;
	return noErr;
}

OSStatus CopyWindowAlternateTitle(WindowRef inWindow, CFStringRef* outTitle)
{
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	if (!outTitle)
		return paramErr;
	*outTitle = inWindow->alternateTitle ? CFRetain(inWindow->alternateTitle) : NULL;
	return noErr;
}

OSStatus StoreWindowIntoCollection(WindowRef window, Collection collection)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!collection)
		return paramErr;
	for (const struct WindowProperty* property = window->properties; property; property = property->next)
	{
		if (property->attributes & kWindowPropertyPersistent)
			return unimpErr; // The stored form of persistent properties is unavailable.
	}
	if (usesDefinition(window))
		return unimpErr;

	Str255 title = { 0 };
	if (window->title && !CFStringGetPascalString(window->title, title, sizeof(title), kCFStringEncodingMacRoman))
		return unimpErr; // Only the Pascal title item format is supported.
	BasicWindowDescription description = {
		.descriptionSize = sizeof(description),
		.windowContentRect = window->content,
		.windowZoomRect = standardContentOf(window),
		.windowRefCon = window->refCon,
		.windowStateFlags = window->collapsed ? kWindowIsCollapsedState : 0,
		.windowDefinitionVersion = kWindowDefinitionVersionTwo,
		.windowDefinition.versionTwo = { window->windowClass, window->attributes },
	};
	OSStatus status = AddCollectionItem(collection, kStoredWindowSystemTag, kStoredBasicWindowDescriptionID,
		sizeof(description), &description);
	if (status == noErr)
		status = AddCollectionItem(collection, kStoredWindowSystemTag, kStoredWindowPascalTitleID, title[0] + 1, title);
	return status;
}

OSStatus CreateWindowFromCollection(Collection collection, WindowRef* outWindow)
{
	if (!outWindow)
		return paramErr;
	*outWindow = NULL;
	if (!collection)
		return paramErr;

	SInt32 size = 0;
	OSStatus status = GetCollectionItemInfo(collection, kStoredWindowSystemTag, kStoredBasicWindowDescriptionID,
		NULL, &size, NULL);
	if (status != noErr)
		return status;
	BasicWindowDescription description = { 0 };
	const size_t headerSize = offsetof(BasicWindowDescription, windowDefinition);
	if (size < headerSize || size > sizeof(description))
		return errCorruptWindowDescription;
	status = GetCollectionItem(collection, kStoredWindowSystemTag, kStoredBasicWindowDescriptionID, &size, &description);
	if (status != noErr)
		return status;
	if (description.descriptionSize > (UInt32) size || description.descriptionSize < headerSize)
		return errCorruptWindowDescription;

	WindowClass cls;
	WindowAttributes attrs;
	if (description.windowDefinitionVersion == kWindowDefinitionVersionTwo &&
		description.descriptionSize >= headerSize + sizeof(description.windowDefinition.versionTwo))
	{
		cls = description.windowDefinition.versionTwo.windowClass;
		attrs = description.windowDefinition.versionTwo.windowAttributes;
	}
	else if (description.windowDefinitionVersion == kWindowDefinitionVersionOne &&
		description.descriptionSize >= headerSize + sizeof(description.windowDefinition.versionOne))
	{
		if (!classicWindowOfProc(description.windowDefinition.versionOne.windowDefProc, &cls, &attrs))
			return unimpErr;
		if (description.windowDefinition.versionOne.windowHasCloseBox)
			attrs |= kWindowCloseBoxAttribute;
	}
	else
		return errCorruptWindowDescription;

	Str255 title = { 0 };
	SInt32 titleSize = 0;
	status = GetCollectionItemInfo(collection, kStoredWindowSystemTag, kStoredWindowPascalTitleID, NULL, &titleSize, NULL);
	if (status == noErr)
	{
		if (titleSize < 1 || titleSize > sizeof(title))
			return errCorruptWindowDescription;
		status = GetCollectionItem(collection, kStoredWindowSystemTag, kStoredWindowPascalTitleID, &titleSize, title);
		if (status != noErr || title[0] + 1 > titleSize)
			return errCorruptWindowDescription;
	}
	else if (GetCollectionItemInfo(collection, kStoredWindowSystemTag, kStoredWindowTitleCFStringID, NULL, NULL, NULL) == noErr)
		return unimpErr;

	WindowRef window;
	status = CreateNewWindow(cls, attrs, &description.windowContentRect, &window);
	if (status != noErr)
		return status;
	SetWTitle(window, title);
	SetWRefCon(window, (SInt32) description.windowRefCon);
	if (!EmptyRect(&description.windowZoomRect))
		SetWindowStandardState(window, &description.windowZoomRect);
	if (description.windowPositionMethod)
		status = RepositionWindow(window, NULL, description.windowPositionMethod);
	if (status == noErr && (description.windowStateFlags & kWindowIsCollapsedState))
		status = CollapseWindow(window, true);
	if (status == noErr)
		*outWindow = window;
	else
		DisposeWindow(window);
	return status;
}

OSStatus ScrollWindowRegion(WindowRef inWindow, RgnHandle inScrollRgn, SInt16 inHPixels, SInt16 inVPixels,
	ScrollWindowOptions inOptions, RgnHandle outExposedRgn)
{
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	if (!inScrollRgn || (inOptions & ~(kScrollWindowInvalidate | kScrollWindowEraseToPortBackground)))
		return paramErr;
	CGrafPtr port = GetWindowPort(inWindow);
	if (!port)
		return unimpErr;

	RgnHandle area = NewRgn(), moved = NewRgn(), uncovered = outExposedRgn ? outExposedRgn : NewRgn();
	if (!area || !moved || !uncovered)
	{
		if (area)
			DisposeRgn(area);
		if (moved)
			DisposeRgn(moved);
		if (uncovered && !outExposedRgn)
			DisposeRgn(uncovered);
		return memFullErr;
	}

	Rect bounds;
	GetPortBounds(port, &bounds);
	RectRgn(area, &bounds);
	SectRgn(inScrollRgn, area, area);

	CopyRgn(area, moved);
	OffsetRgn(moved, inHPixels, inVPixels);
	SectRgn(area, moved, moved);
	DiffRgn(area, moved, uncovered);

	CGrafPtr oldPort;
	GDHandle oldDevice;
	GetGWorld(&oldPort, &oldDevice);
	SetPortWindowPort(inWindow);
	if (!EmptyRgn(moved) && (inHPixels || inVPixels))
	{
		Rect destination;
		GetRegionBounds(moved, &destination);
		Rect source = destination;
		OffsetRect(&source, -inHPixels, -inVPixels);
		const BitMap* pixels = GetPortBitMapForCopyBits(port);
		CopyBits(pixels, pixels, &source, &destination, srcCopy, moved);
	}
	if (inOptions & kScrollWindowEraseToPortBackground)
		EraseRgn(uncovered);
	_HIRestorePortAndDevice(oldPort, oldDevice);

	OSStatus status = noErr;
	if ((inOptions & kScrollWindowInvalidate) && !EmptyRgn(uncovered))
		status = InvalWindowRgn(inWindow, uncovered);
	if (!outExposedRgn)
		DisposeRgn(uncovered);
	DisposeRgn(moved);
	DisposeRgn(area);
	return status;
}

OSStatus ScrollWindowRect(WindowRef inWindow, const Rect* inScrollRect, SInt16 inHPixels, SInt16 inVPixels,
	ScrollWindowOptions inOptions, RgnHandle outExposedRgn)
{
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	Rect bounds;
	if (!inScrollRect)
	{
		GetWindowPortBounds(inWindow, &bounds);
		inScrollRect = &bounds;
	}
	RgnHandle region = NewRgn();
	if (!region)
		return memFullErr;
	RectRgn(region, inScrollRect);
	OSStatus status = ScrollWindowRegion(inWindow, region, inHPixels, inVPixels, inOptions, outExposedRgn);
	DisposeRgn(region);
	return status;
}

OSStatus ReshapeCustomWindow(WindowRef window)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!usesDefinition(window))
		return paramErr;
	calcDefinitionRegions(window);
	OSStatus status = applyBounds(window, &window->content, 0);
	if (status == noErr)
	{
		if (window->screen)
		{
			Rect rect = structureOf(window);
			_HIClassicScreenInvalidate(&rect);
		}
		else
			paintDefinitionFrame(window);
	}
	return status;
}

OSStatus HIWindowChangeClass(HIWindowRef inWindow, WindowClass inWindowClass)
{
	return SetWindowClass(inWindow, inWindowClass);
}

OSStatus SetWindowModality(WindowRef inWindow, WindowModality inModalKind, WindowRef inUnavailableWindow)
{
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	switch (inModalKind)
	{
		case kWindowModalityNone:
			if (inWindow->sheetParent)
				return DetachSheetWindow(inWindow);
			return EndAppModalStateForWindow(inWindow);
		case kWindowModalityAppModal:
			return inWindow->appModal ? noErr : BeginAppModalStateForWindow(inWindow);
		case kWindowModalityWindowModal:
			if (!IsValidWindowPtr(inUnavailableWindow) || inUnavailableWindow == inWindow)
				return paramErr;
			// Window-modal input routing is implemented for sheets.
			if (inWindow->windowClass != kSheetWindowClass && inWindow->windowClass != kSheetAlertWindowClass)
				return unimpErr;
			return ShowSheetWindow(inWindow, inUnavailableWindow);
		case kWindowModalitySystemModal:
			// Windows cannot block input to other processes.
			return unimpErr;
		default:
			return paramErr;
	}
}

OSStatus GetWindowModality(WindowRef inWindow, WindowModality* outModalKind, WindowRef* outUnavailableWindow)
{
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	if (outModalKind)
		*outModalKind = inWindow->appModal ? kWindowModalityAppModal :
			inWindow->sheetParent ? kWindowModalityWindowModal : kWindowModalityNone;
	if (outUnavailableWindow)
		*outUnavailableWindow = inWindow->sheetParent;
	return noErr;
}

Boolean HIWindowIsDocumentModalTarget(HIWindowRef inWindow, HIWindowRef* outOwner)
{
	WindowRef owner = IsValidWindowPtr(inWindow) ? inWindow->sheetParent : NULL;
	if (outOwner)
		*outOwner = owner;
	return owner != NULL;
}

Boolean IsValidWindowClass(WindowClass inClass)
{
	uint32_t style;
	return styleOfWindow(inClass, 0, &style) == noErr;
}

WindowAttributes GetAvailableWindowAttributes(WindowClass inClass)
{
	if (!IsValidWindowClass(inClass))
		return 0;
	const WindowAttributes supported = kFrameAttributes | kWindowSideTitlebarAttribute | kWindowToolbarAttribute |
		kWindowTexturedSquareCornersAttribute | kWindowMetalNoContentSeparatorAttribute | kWindowDoesNotCycleAttribute |
		kWindowNoUpdatesAttribute | kWindowNoActivatesAttribute | kWindowOpaqueForEventsAttribute | kWindowCompositingAttribute |
		kWindowNoShadowAttribute | kWindowHideOnSuspendAttribute | kWindowStandardHandlerAttribute |
		kWindowHideOnFullScreenAttribute | kWindowLiveResizeAttribute | kWindowIgnoreClicksAttribute | kWindowNoConstrainAttribute;
	WindowAttributes attrs = 0;
	for (unsigned bit = 0; bit < 32; bit++)
	{
		WindowAttributes attribute = (WindowAttributes) 1 << bit;
		if ((supported & attribute) && checkAttributesOfClass(inClass, attribute) == noErr)
			attrs |= attribute;
	}
	return attrs;
}

OSStatus GetDrawerOffsets(WindowRef inDrawerWindow, float* outLeadingOffset, float* outTrailingOffset)
{
	if (!isDrawer(inDrawerWindow))
		return paramErr;
	if (outLeadingOffset)
		*outLeadingOffset = inDrawerWindow->drawerLeading;
	if (outTrailingOffset)
		*outTrailingOffset = inDrawerWindow->drawerTrailing;
	return noErr;
}

OSStatus HIWindowGetScaleMode(HIWindowRef inWindow, HIWindowScaleMode* outMode, float* outScaleFactor)
{
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	// The Window Manager's port is in device pixels.
	if (outMode)
		*outMode = kHIWindowScaleModeUnscaled;
	if (outScaleFactor)
		*outScaleFactor = 1;
	return noErr;
}

OSStatus GetWindowStructureWidths(WindowRef inWindow, Rect* outRect)
{
	if (!outRect)
		return paramErr;
	Rect structure, content;
	OSStatus status = GetWindowBounds(inWindow, kWindowStructureRgn, &structure);

	if (status != noErr)
		return status;
	status = GetWindowBounds(inWindow, kWindowContentRgn, &content);
	if (status == noErr)
		*outRect = (Rect) { content.top - structure.top, content.left - structure.left,
			structure.bottom - content.bottom, structure.right - content.right };
	return status;
}

void MacMoveWindow(WindowRef window, short hGlobal, short vGlobal, Boolean front)
{
	MoveWindow(window, hGlobal, vGlobal, front);
}

Boolean IsWindowCollapsable(WindowRef window)
{
	return IsValidWindowPtr(window) && (window->attributes & kWindowCollapseBoxAttribute) != 0;
}

OSStatus GetWindowIdealUserState(WindowRef inWindow, Rect* outUserState)
{
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	if (!outUserState)
		return paramErr;
	GetWindowUserState(inWindow, outUserState);
	return noErr;
}

OSStatus SetWindowIdealUserState(WindowRef inWindow, const Rect* inUserState)
{
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	if (!inUserState || inUserState->left >= inUserState->right || inUserState->top >= inUserState->bottom)
		return paramErr;
	SetWindowUserState(inWindow, inUserState);
	return noErr;
}

OSStatus GetAvailableWindowPositioningRegion(GDHandle inDevice, RgnHandle ioRgn)
{
	if (!ioRgn)
		return paramErr;
	Rect bounds;
	OSStatus status = GetAvailableWindowPositioningBounds(inDevice, &bounds);

	if (status == noErr)
		RectRgn(ioRgn, &bounds);
	return status;
}

void MacShowWindow(WindowRef window)
{
	ShowWindow(window);
}

Boolean MacIsWindowVisible(WindowRef window)
{
	return IsWindowVisible(window);
}

Boolean IsWindowLatentVisible(WindowRef inWindow, WindowLatentVisibility* outLatentVisible)
{
	// GUESS: report latent visibility only for a shown window hidden by another state.
	WindowLatentVisibility reasons = 0;
	if (IsValidWindowPtr(inWindow) && inWindow->visible && !inWindow->collapsed)
	{
		if (inWindow->floatingHidden)
			reasons |= kWindowLatentVisibleFloater;
		if (inWindow->appHidden && !inWindow->floatingHidden)
			reasons |= kWindowLatentVisibleAppHidden;
		if (inWindow->covered)
			reasons |= kWindowLatentVisibleFullScreen;
		if (inWindow->ownerWindow && inWindow->ownerWindow->collapsed)
			reasons |= kWindowLatentVisibleCollapsedOwner;
#if !__LP64__
		if (inWindow->groupHidden)
			reasons |= kWindowLatentVisibleCollapsedGroup;
#endif
	}
	if (outLatentVisible)
		*outLatentVisible = reasons;
	return reasons != 0;
}

OSStatus GetWindowPropertyAttributes(WindowRef window, OSType propertyCreator, OSType propertyTag, UInt32* attributes)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (!attributes)
		return paramErr;
	struct WindowProperty* property = findProperty(window, propertyCreator, propertyTag);

	if (!property)
		return errWindowPropertyNotFound;
	*attributes = property->attributes;
	return noErr;
}

OSStatus ChangeWindowPropertyAttributes(WindowRef window, OSType propertyCreator, OSType propertyTag,
	UInt32 attributesToSet, UInt32 attributesToClear)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	struct WindowProperty* property = findProperty(window, propertyCreator, propertyTag);

	if (!property)
		return errWindowPropertyNotFound;
	if ((attributesToSet | attributesToClear) & ~kWindowPropertyPersistent)
		return paramErr;
	property->attributes = (property->attributes & ~attributesToClear) | attributesToSet;
	return noErr;
}

long DragTheRgn(RgnHandle theRgn, Point startPt, const Rect* limitRect, const Rect* slopRect, short axis,
	DragGrayRgnUPP actionProc)
{
	return DragGrayRgn(theRgn, startPt, limitRect, slopRect, axis, actionProc);
}

WindowRef MacGetNextWindow(WindowRef window)
{
	return GetNextWindow(window);
}

WindowRef GetPreviousWindow(WindowRef inWindow)
{
	WindowRef previous = NULL;
	pthread_mutex_lock(&g_lock);
	if (isLive(inWindow))
	{
		for (WindowRef window = g_windows; window && window != inWindow; window = window->next)
		{
			if (window->visible)
				previous = window;
		}
	}
	pthread_mutex_unlock(&g_lock);
	return previous;
}
#endif

#if !__LP64__
#include "MacWindowExtras.inc"
#endif
