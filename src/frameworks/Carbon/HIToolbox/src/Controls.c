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

// The Control Manager and HIView. The controls of a window are views in a hierarchy below the window's
// root view; a view has a frame in its superview's coordinates (the y axis points down), keeps a value,
// range, title and command ID, and has an event target of its own: the events of the Carbon Event Manager
// (kEventControlDraw, kEventControlClick, kEventControlHit, ...) go to the handlers an application installed on it
// and then to the standard handler of the control's class, installed first.
//
// The drawing of a window's views is done into the pixels of the window's content that the Window Manager keeps
// (MacWindows.c), with HITheme for the standard appearance. Invalidating a view asks the Window Manager for an
// update. The classic controls of a window that is not a compositing window (CreateRootControl()) are drawn when the
// application or the standard window handler asks (DrawControls()) and when their state changes.

#include <HIToolbox/HIView.h>
#include <HIToolbox/ControlDefinitions.h>
#include <HIToolbox/CarbonEvents.h>
#include <HIToolbox/HITheme.h>
#include <HIToolbox/Appearance.h>
#include <HIToolbox/Menus.h>
#include <CoreText/CoreText.h>
#include <HIServices/Icons.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/Resources.h>
#include <CarbonCore/MacRecordHeap.h>
#include <CarbonCore/MixedModeCallable.h>
#include <CarbonCore/DateTimeUtils.h>
#include <HIToolbox/Lists.h>
#include "ControlsInternal.h"
#include "HIThemeMonochrome.h"
#include "HIToolboxInternal.h"
#include "HIObjectInternal.h"
#include "HIToolboxPrivate.h"
#include "MenusInternal.h"
#include <math.h>
#include <float.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define kControlMagic 0x4354524c // 'CTRL'

enum {
	kClassRoot,
	kClassUserPane,
	kClassPushButton,
	kClassCheckBox,
	kClassRadioButton,
	kClassBevelButton,
	kClassSlider,
	kClassScrollBar,
	kClassStaticText,
	kClassGroupBox,
	kClassSeparator,
	kClassPopupButton,
	kClassProgressBar,
	kClassDisclosureTriangle,
	kClassEditText,
	kClassPicture,
	kClassIcon,
	kClassDataBrowser,  // DataBrowser.c keeps its state and handles its events
	kClassCustom,      // a control of a definition function of the classic environment ('CDEF', _HISetClassicControlDefinitions)
	kClassTabs,
	kClassLittleArrows,
	kClassChasingArrows,
	kClassPlacard,
	kClassWindowHeader,
	kClassClock,
	kClassImageWell,
	kClassRoundButton,
	kClassListBox,
	kClassRelevanceBar,
	kClassPopupArrow,
	kClassScrollingText,
	kClassRadioGroup,
};

struct ControlProperty
{
	struct ControlProperty* next;
	OSType creator;
	OSType tag;
	ByteCount size;
	UInt32 attributes;
	char data[];
};

struct TabEntry
{
	CFStringRef name;
	SInt16 iconSuiteID;
	bool enabled;
};

struct OpaqueControlRef
{
	// A ControlHandle is a pointer to a pointer to the ControlRecord (Macintosh Toolbox Essentials, Control Manager, "Control
	// Records"): this field makes a control a handle. Every control of a program of the classic environment
	// has a record, which the program and a definition function read and write; it is NULL in other programs.
	union {
		void* master;
#if !__LP64__
		CFRuntimeBase cfBase;
#endif
	};
	// What Darling last wrote into that record: a field that differs from it was written by the program
	struct ControlRecordClassic* masterShadow;
	UInt32 magic;
	int cls;
	struct OpaqueControlRef* nextLive;
	bool hiObject;          // an HIObject whose first field is a CF runtime base
#if !__LP64__
	HIViewFeatures viewFeaturesSet, viewFeaturesCleared;
	OptionBits viewAttributes;
	struct HIObjectAttributes objectAttributes;
	OSType viewKind;
	HILayoutInfo* layout;
	unsigned layoutSuspended;
	HIMutableShapeRef displayDamage;
	ControlRef nextFocus, firstSubviewFocus;
#endif
	WindowRef window;
	struct OpaqueControlRef* parent;
	struct OpaqueControlRef* firstChild;   // the back of the children
	struct OpaqueControlRef* lastChild;    // the front
	struct OpaqueControlRef* prev;         // the sibling behind
	struct OpaqueControlRef* next;         // the sibling in front

	CGRect frame;          // in the bounds of the superview
	CGPoint boundsOrigin;
	CGFloat structureTop;   // root views: the height of what the window's frame has above the content (compositing windows)
	bool visible;
	bool enabled;
	bool activated;
	bool drawingEnabled;

	SInt32 value, min, max, viewSize;
	CFStringRef title;
	ControlID id;
	long refCon;
#ifndef __LP64__
	AuxCtlHandle auxRecord;  // made by GetAuxiliaryControlRecord, the first time a program asks
#endif
	UInt32 command;
	ControlPartCode hilite;
	ControlActionUPP action;
	ControlSize size;
	EventTargetRef target;
	struct ControlProperty* properties;

	// The data of the classes
	bool live;              // scroll bars and sliders track live
	UInt16 ticks;           // slider
	bool horizontal;        // slider
	bool autoToggle;        // check boxes, radio buttons and disclosure triangles
	bool leftFacing;        // disclosure triangle: closed it points to the left
	bool drawTitle;         // disclosure triangle: draws its title beside the triangle
	bool showsArrows;       // scroll bars
	bool primary;           // group box
#ifndef __LP64__
	OSType kindOverride;
	ControlRef groupTitle;
	EventHandlerRef groupTitleHandler;
	UInt16 arrowOrientation, iconAlignment;
	UInt32 scrollDelay, scrollInterval;
	UInt16 scrollAmount;
	SInt16 textResource;
	EventLoopTimerRef scrollTimer;
	CGFloat textOffset;
	CGFloat textHeight;
	ControlRef scrollBar;   // of a scrolling text box
#endif
	bool indeterminate;     // progress bar
	// bevel buttons
	UInt16 bevelThickness, behavior, menuBehavior, menuPlacement;
	SInt16 menuID;
	MenuRef menu;
	bool menuOwned;
	SInt16 menuValue;
	ControlButtonContentInfo content;
	IconTransformType bevelTransform;
	ControlButtonGraphicAlignment bevelGraphicAlign;
	Point bevelGraphicOffset;
	ControlButtonTextAlignment bevelTextAlign;
	SInt16 bevelTextOffset;
	ControlButtonTextPlacement bevelTextPlace;
	SInt16 disclosureLastValue;
	bool rounded;
	UInt32 features;        // user panes
	ControlFontStyleRec fontStyle;
	bool hasFontStyle;
	// edit text: the selection (the owner of the text keeps it when there is one) and whether the text is a password
	SInt16 selStart, selEnd;
	bool password;
	// static and edit text: who keeps the text (HIControlTextOwner in ControlsInternal.h), or NULL for the control itself
	const HIControlTextOwner* textOwner;
	void* textOwnerRef;
	SInt16 popupTitleWidth;
	SInt16 popupTitleJust;  // 0 or -2 left, 1 centered, -1 right
	// root views: the control that has the keyboard focus and the part of it that has it
	struct OpaqueControlRef* focusControl;
	ControlPartCode focusPart;
	// root views: the window's default button (Return and Enter click it) and cancel button (Escape and Command-period)
	struct OpaqueControlRef* defaultButton;
	struct OpaqueControlRef* cancelButton;
	// controls of a definition function of the classic environment
	ControlDefProcPtr defProc;
#ifndef __LP64__
	Handle dataHandle;
	ControlColorUPP colorProc;
	bool tracksDrag;
	bool automaticDrag;
	ControlRef dragHit, dragReceiver;
	DragRef trackedDrag;
#endif
	bool objectClass;       // a user pane made as an object of a toolbox object class (CreateCustomControl)
	SInt16 varCode;
	// tabs: max is the number of tabs, value the selected one (from 1)
	struct TabEntry* tabs;
	SInt32 tabCount;
	UInt16 tabDirection;
	SInt32 increment;       // little arrows
	// chasing arrows
	bool animating;
	UInt32 animationIndex, animationTick;
	// clock
	SInt64 clockTime;       // seconds since 1904, local time
	UInt16 clockType;
	UInt32 clockFlags;
	bool listHeader;        // window header
	SInt16 wellTransform;
	bool wellDragDestination;
	struct OpaqueControlRef* supervisor;  // SetControlSupervisor: the control that is to have the clicks of this one, or NULL
#ifndef __LP64__
	// a user pane's functions (SetControlData with the kControlUserPane...ProcTag tags), NULL for those the application did not set
	ControlUserPaneDrawUPP paneDraw;
	ControlUserPaneHitTestUPP paneHitTest;
	ControlUserPaneTrackingUPP paneTracking;
	ControlUserPaneIdleUPP paneIdle;
	ControlUserPaneKeyDownUPP paneKeyDown;
	ControlUserPaneActivateUPP paneActivate;
	ControlUserPaneFocusUPP paneFocus;
	ControlUserPaneBackgroundUPP paneBackground;
#endif
	bool unicodeText;       // edit text made as an edit unicode text control
#ifndef __LP64__
	ListHandle list;
	bool listDoubleClick, listTracking;
	UInt32 clickModifiers;
#endif
};

// ------------------------------------------------------------------------------------------------
// Basics
// ------------------------------------------------------------------------------------------------

#ifndef __LP64__
// Set in a classic 68k program (_HISetClassicControlDefinitions)
static HIClassicControlDefLoader g_classicControlLoader;

static bool keepsRecords(void)
{
	return g_classicControlLoader || _HIDialogsClassicProgram();
}

static void syncRecord(ControlRef c);
static void controlFromRecord(ControlRef c);
static bool attachRecord(ControlRef c);
#else
static void syncRecord(ControlRef c) {}
static void controlFromRecord(ControlRef c) {}
static void syncList(WindowRef window) {}
static void syncWithin(ControlRef c) {}
#endif

// Each routine that is given a control asks this first: what the program wrote into the control's record counts from here on
static bool isControl(ControlRef c)
{
	if (!c || c->magic != kControlMagic)
		return false;
	controlFromRecord(c);
	return true;
}

// The same for the controls that a routine finds in the window
static void takeRecords(ControlRef c)
{
	controlFromRecord(c);
	for (ControlRef child = c->firstChild; child; child = child->next)
		takeRecords(child);
}

bool _HIIsControl(ControlRef control)
{
	return isControl(control);
}

static ControlRef liveControls;

static bool isLiveView(ControlRef c)
{
	for (ControlRef view = liveControls; view; view = view->nextLive)
	{
		if (view == c)
			return true;
	}
	return false;
}

static bool isView(ControlRef c)
{
	return isControl(c);
}

static OSStatus controlHandler(EventHandlerCallRef call, EventRef event, void* userData);
#ifndef __LP64__
static void disposeExtraData(ControlRef c);
static void resizeTabs(ControlRef c, SInt32 count);
static void drawExtra(ControlRef c, CGContextRef ctx);
static ControlPartCode hitTestExtra(ControlRef c, CGPoint local);
static ControlPartCode trackExtra(ControlRef c, CGPoint start, ControlPartCode part, ControlActionUPP action);
static OSStatus setExtraData(ControlRef c, ControlPartCode part, ResType tag, Size size, const void* data);
static OSStatus getExtraData(ControlRef c, ControlPartCode part, ResType tag, Size bufferSize, void* buffer, Size* actualSize);
#endif

static const EventTypeSpec kControlHandlerTypes[] = {
	{ kEventClassControl, kEventControlDraw },
	{ kEventClassControl, kEventControlHitTest },
	{ kEventClassControl, kEventControlClick },
	{ kEventClassControl, kEventControlTrack },
	{ kEventClassControl, kEventControlSimulateHit },
	{ kEventClassControl, kEventControlHit },
};

static CGFloat sizeFont(ControlSize size)
{
	switch (size)
	{
		case kControlSizeSmall: return 11;
		case kControlSizeMini: return 9;
		case kControlSizeLarge: return 15;
		default: return 13;
	}
}

static bool initControl(ControlRef c, int cls, CGRect frame)
{
	c->magic = kControlMagic;
#ifndef __LP64__
	// A classic program (of 68k code or of InterfaceLib) reads its controls through their ControlHandles (Macintosh Toolbox
	// Essentials, Control Manager, "Control Records")
	if (!c->hiObject && keepsRecords() && !attachRecord(c))
		return false;
#endif
	c->cls = cls;
	c->frame = frame;
	c->visible = true;
	c->enabled = true;
	c->activated = true;
	c->drawingEnabled = true;
	// QUIRK: the size of a control that was not given one is kControlSizeAuto. Not documented. Evidence: black-box
	// observation on macOS 10.14.4 i386 (tier 2). Test: test_quirk_control_data_exact_size (the size tag)
	c->size = kControlSizeAuto;
	c->target = _HICreateEventTarget(NULL);
	if (!c->target)
		return false;
	if (InstallEventHandler(c->target, controlHandler, GetEventTypeCount(kControlHandlerTypes),
		kControlHandlerTypes, c, NULL) != noErr)
		return false;
#if !__LP64__
	c->bevelTextAlign = kControlBevelButtonAlignTextCenter;
#endif
	c->nextLive = liveControls;
	liveControls = c;
	return true;
}

static ControlRef newControl(int cls, CGRect frame)
{
	// A classic program may need its records allocated in low memory.
	ControlRef c = _RecordNewPtr(sizeof(*c));

	if (!c)
		return NULL;
	if (initControl(c, cls, frame))
		return c;
	_HIDestroyEventTarget(c->target);
	if (c->master)
		_RecordDisposePtr(c->master);
	free(c->masterShadow);
	_RecordDisposePtr(c);
	return NULL;
}

#if !__LP64__
ControlRef _HICreateObjectView(void)
{
	ControlRef c = (ControlRef) _CFRuntimeCreateInstance(NULL, _HIObjectTypeID(),
		sizeof(*c) - sizeof(CFRuntimeBase), NULL);

	if (!c)
		return NULL;
	c->hiObject = true;
	if (initControl(c, kClassUserPane, CGRectZero))
	{
		// as on 10.14: a view made through HIObject starts hidden, without features, and is not archived
		c->visible = false;
		c->objectAttributes.archivingIgnored = true;
		return c;
	}
	_HIDestroyEventTarget(c->target);
	CFRelease(c);
	return NULL;
}
#endif

static CGRect rectFromQD(const Rect* r)
{
	return CGRectMake(r->left, r->top, r->right - r->left, r->bottom - r->top);
}

static void rectToQD(CGRect r, Rect* out)
{
	out->left = (short) floor(r.origin.x + 0.5);
	out->top = (short) floor(r.origin.y + 0.5);
	out->right = (short) floor(r.origin.x + r.size.width + 0.5);
	out->bottom = (short) floor(r.origin.y + r.size.height + 0.5);
}

// The frame of the control in the coordinates of its window's content
static CGRect windowFrame(ControlRef c)
{
	CGRect r = c->frame;

	for (ControlRef p = c->parent; p; p = p->parent)
	{
		r.origin.x += p->frame.origin.x - p->boundsOrigin.x;
		r.origin.y += p->frame.origin.y - p->boundsOrigin.y;
	}
	// The root view of a compositing window covers the frame of the window too (its title bar); the coordinates of the
	// window's content start below it
	ControlRef top = c;

	while (top->parent)
		top = top->parent;
	r.origin.y -= top->structureTop;
	return r;
}

#if !__LP64__
static OSStatus updateViewDamage(ControlRef view, HIShapeRef shape, bool add)
{
	if (!view->displayDamage)
	{
		if (!add)
			return noErr;
		view->displayDamage = HIShapeCreateMutable();
		if (!view->displayDamage)
			return memFullErr;
	}
	return add ? HIShapeUnion(view->displayDamage, shape, view->displayDamage) :
		HIShapeDifference(view->displayDamage, shape, view->displayDamage);
}

static OSStatus updateViewDamageRect(ControlRef view, CGRect rect, bool add)
{
	if (!add && !view->displayDamage)
		return noErr;
	HIShapeRef shape = HIShapeCreateWithRect(&rect);
	if (!shape)
		return memFullErr;
	OSStatus status = updateViewDamage(view, shape, add);
	CFRelease(shape);
	return status;
}
#endif

#ifndef __LP64__
// The look of the controls that the classic launcher asked for (_HIClassicSetControlLook)
static SInt32 g_classicControlLook = kHIClassicControlLookAutomatic;

void _HIClassicSetControlLook(SInt32 look)
{
	g_classicControlLook = look;
}
#endif

// How far outside its bounds a control draws: the default push button of the classic look has a bold outline around it, which in a
// classic program the Dialog Manager (or the program) draws itself
static const CGFloat kDefaultOutlineOutset = 4;

static CGFloat outlineOutset(ControlRef c)
{
#ifndef __LP64__
	if (g_classicControlLook == kHIClassicControlLookClassic && c->cls == kClassPushButton && c->window && !_HIDialogsClassicProgram())
	{
		ControlRef root = _HIWindowGetRootControl(c->window);

		if (root && root->defaultButton == c)
			return kDefaultOutlineOutset;
	}
#endif
	return 0;
}

// The pop-up button of the theme is 22 points high whatever the control's height: the frame's top and bottom edges are outside a lower
// control (a pop-up of 20 points is the usual one), which the view's clip must not cut off
static const CGFloat kThemePopupHeight = 22;

static CGRect drawnFrame(ControlRef c)
{
	CGRect frame = windowFrame(c);
	CGFloat outset = outlineOutset(c);

	if (c->cls == kClassPopupButton && frame.size.height < kThemePopupHeight)
		return CGRectInset(frame, 0, -ceil((kThemePopupHeight - frame.size.height) / 2));
	return CGRectInset(frame, -outset, -outset);
}

static void invalidateControl(ControlRef c)
{
	syncRecord(c);
	// A view that draws nothing (HIViewSetDrawingEnabled: the Dialog Manager draws the items of a dialog that are not controls) has
	// nothing to erase and draw again: the area is its owner's, who draws it
	if (c->window && c->visible && c->drawingEnabled)
	{
#if !__LP64__
		CGRect bounds = { c->boundsOrigin, c->frame.size };
		updateViewDamageRect(c, bounds, true);
#endif
		_HIWindowInvalidateRect(c->window, drawnFrame(c));
	}
}

// Draws what is invalid now. A window that is not a compositing window shows the control as it changes.
static void drawCustom(ControlRef c);
// QD (QDPortPrivate.h): an application draws with QuickDraw while the controls' context is open
void QDSynchronizeCGContexts(CGrafPtr port);
static void drawButtonLike(ControlRef c, CGContextRef ctx);
#ifndef __LP64__
static void drawUserPane(ControlRef c);

// A control that its application draws with QuickDraw: one of a definition function, or a user pane with a draw function
static bool drawnByApplication(ControlRef c)
{
	return c->cls == kClassCustom || (c->cls == kClassUserPane && c->paneDraw);
}
#endif

static void changed(ControlRef c)
{
	if (!c->window)
		return;
#ifndef __LP64__
	// a control of a definition function, or a user pane's draw function, draws over what the application drew, with no background
	// under it
	if (drawnByApplication(c))
	{
		drawCustom(c);
		drawUserPane(c);
		return;
	}
#endif
	invalidateControl(c);
	_HIWindowRenderNow(c->window);
}

#ifndef __LP64__
// ------------------------------------------------------------------------------------------------
// Control definition functions of the classic environment
// ------------------------------------------------------------------------------------------------

// The control record of Macintosh Toolbox Essentials, Control Manager, "Control Records"
struct ControlRecordClassic
{
	ControlRef nextControl;
	WindowRef contrlOwner;
	Rect contrlRect;
	UInt8 contrlVis;
	UInt8 contrlHilite;
	SInt16 contrlValue;
	SInt16 contrlMin;
	SInt16 contrlMax;
	Handle contrlDefProc;
	Handle contrlData;
	ControlActionUPP contrlAction;
	SInt32 contrlRfCon;
	Str255 contrlTitle;
};
_Static_assert(offsetof(struct ControlRecordClassic, contrlRect) == 8 && offsetof(struct ControlRecordClassic, contrlVis) == 16 &&
	offsetof(struct ControlRecordClassic, contrlValue) == 18 && offsetof(struct ControlRecordClassic, contrlData) == 28 &&
	offsetof(struct ControlRecordClassic, contrlRfCon) == 36 && offsetof(struct ControlRecordClassic, contrlTitle) == 40 &&
	sizeof(struct ControlRecordClassic) == 296, "the layout of the control record");


void _HISetClassicControlDefinitions(HIClassicControlDefLoader loader)
{
	g_classicControlLoader = loader;
}

static HIClassicResourceLoader g_classicResourceLoader;

void _HISetClassicResourceLoader(HIClassicResourceLoader loader)
{
	g_classicResourceLoader = loader;
}

unsigned char* _HICopyClassicResource(ResType type, SInt16 resourceID, Size* size)
{
	*size = 0;
	return g_classicResourceLoader ? g_classicResourceLoader(type, resourceID, size) : NULL;
}

Handle _HINewClassicResourceHandle(ResType type, SInt16 resourceID)
{
	Size size;
	unsigned char* bytes = _HICopyClassicResource(type, resourceID, &size);
	Handle h = NULL;

	if (bytes && (h = NewHandle(size)) != NULL)
		memcpy(*h, bytes, size);
	free(bytes);
	return h;
}

// The registered control definition functions (RegisterControlDefinition), by the resource ID of the definition
static struct { SInt16 id; ControlDefProcPtr proc; } *g_definitions;
static size_t g_definitionCount;

OSStatus RegisterControlDefinition(SInt16 inCDEFResID, const ControlDefSpec* inControlDef, ControlCNTLToCollectionUPP inConversionProc)
{
	if (!inControlDef || inControlDef->defType != kControlDefProcPtr || !inControlDef->u.defProc)
		return paramErr;
	for (size_t i = 0; i < g_definitionCount; i++)
	{
		if (g_definitions[i].id == inCDEFResID)
		{
			g_definitions[i].proc = inControlDef->u.defProc;
			return noErr;
		}
	}
	void* grown = realloc(g_definitions, (g_definitionCount + 1) * sizeof(g_definitions[0]));

	if (!grown)
		return memFullErr;
	g_definitions = grown;
	g_definitions[g_definitionCount].id = inCDEFResID;
	g_definitions[g_definitionCount].proc = inControlDef->u.defProc;
	g_definitionCount++;
	return noErr;
}

static ControlDefProcPtr findDefinition(SInt16 id)
{
	for (size_t i = 0; i < g_definitionCount; i++)
	{
		if (g_definitions[i].id == id)
			return g_definitions[i].proc;
	}
	return NULL;
}

static void rectToQD(CGRect r, Rect* out);
static CGRect windowFrame(ControlRef c);
static bool latentVisible(ControlRef c);
void GetPort(GrafPtr* port);
void SetPort(GrafPtr port);
RgnHandle NewRgn(void);
void DisposeRgn(RgnHandle region);
void RectRgn(RgnHandle region, const Rect* rect);
void SectRgn(RgnHandle a, RgnHandle b, RgnHandle dest);
void GetClip(RgnHandle region);
void SetClip(RgnHandle region);
RgnHandle GetPortClipRegion(CGrafPtr port, RgnHandle region);
OSStatus ClipCGContextToRegion(CGContextRef context, const Rect* portRect, RgnHandle region);

// The controls of a window that is not a compositing one are drawn in its port, so that the port's clip region limits them (Inside
// Macintosh volume I, QuickDraw, "GrafPorts": no drawing in the port is outside clipRgn). The context is that of
// _HIWindowBeginDrawing(), whose y axis points down.
// Test: tests/src/hitoolbox_control_port_clip.c
void _HIControlsClipToPort(CGContextRef context, WindowRef window)
{
	const Rect origin = { 0, 0, 0, 0 };
	RgnHandle clip;

	if (_HIWindowIsCompositing(window))
		return;
	clip = NewRgn();
	GetPortClipRegion(GetWindowPort(window), clip);
	CGContextScaleCTM(context, 1, -1);
	ClipCGContextToRegion(context, &origin, clip);
	CGContextScaleCTM(context, 1, -1);
	DisposeRgn(clip);
}

// The list of the window's controls starts with the newest, and nextControl is the one made before (Macintosh Toolbox Essentials, Control
// Manager, "The Control Record"). A control that is embedded in another one is in the list as any other is: the list is the
// tree of the views from the front to the back, each view after what is in it, without the root that the window has for all of them
// and without the controls that only hold the text of a dialog's item (they do not draw). GUESS: CR1
static ControlRef lastWithin(ControlRef c)
{
	while (c->lastChild)
		c = c->lastChild;
	return c;
}

static ControlRef nextInList(ControlRef c)
{
	do
		c = c->prev ? lastWithin(c->prev) : c->parent && c->parent->parent ? c->parent : NULL;
	while (c && !c->drawingEnabled);
	return c;
}

static ControlRef firstInList(ControlRef root)
{
	ControlRef c = root->lastChild ? lastWithin(root) : NULL;

	return c && !c->drawingEnabled ? nextInList(c) : c;
}

// Brings the list of the window's controls in their records up to date, after a control came or went
static void syncListWithin(ControlRef c)
{
	struct ControlRecordClassic* r = c->master;

	if (r && c->masterShadow)
		r->nextControl = c->masterShadow->nextControl = nextInList(c);
	for (ControlRef child = c->firstChild; child; child = child->next)
		syncListWithin(child);
}

static void syncList(WindowRef window)
{
	if (!keepsRecords())
		return;

	ControlRef root = IsValidWindowPtr(window) ? _HIWindowGetRootControl(window) : NULL;

	if (!root)
		return;
	syncListWithin(root);
	_HIWindowSetControlList(window, firstInList(root));
}

// The window got the address that the program knows it by after it was made with controls in it (a dialog's)
static void syncWithin(ControlRef c)
{
	syncRecord(c);
	for (ControlRef child = c->firstChild; child; child = child->next)
		syncWithin(child);
}

void _HIControlsProgramAddressChanged(WindowRef window)
{
	ControlRef root = _HIWindowGetRootControl(window);

	if (root)
		syncWithin(root);
}

// What the definition function reads: the record as the Control Manager keeps it
static void recordFromControl(ControlRef c)
{
	struct ControlRecordClassic* r = c->master;

	if (!r)
		return;
	r->nextControl = nextInList(c);
	r->contrlOwner = _HIAddressForProgram(c->window);
	rectToQD(windowFrame(c), &r->contrlRect);
	r->contrlVis = c->visible ? 255 : 0;
	r->contrlHilite = (UInt8) c->hilite;
	r->contrlValue = (SInt16) c->value;
	r->contrlMin = (SInt16) c->min;
	r->contrlMax = (SInt16) c->max;
	r->contrlData = c->dataHandle;
	r->contrlAction = c->action;
	r->contrlRfCon = (SInt32) c->refCon;
	r->contrlTitle[0] = 0;
	if (c->title)
	{
		CFIndex used = 0;
		CFRange all = CFRangeMake(0, CFStringGetLength(c->title));

		if (CFStringGetBytes(c->title, all, kCFStringEncodingMacRoman, '?', false, r->contrlTitle + 1, 255, &used) > 0)
			r->contrlTitle[0] = (UInt8) used;
	}
}

// What the program or a definition function wrote into the record since Darling last filled it: the fields that they may change. They are
// the state of the control, and nothing is drawn for them: a program that writes contrlVis or contrlRect does it to change the control
// without the drawing of ShowControl, HideControl, MoveControl and SizeControl. GUESS: CR2
static void controlFromRecord(ControlRef c)
{
	const struct ControlRecordClassic* r = c->master;
	struct ControlRecordClassic* was = c->masterShadow;

	if (!r || !was || memcmp(&r->contrlRect, &was->contrlRect, offsetof(struct ControlRecordClassic, contrlTitle) - offsetof(struct ControlRecordClassic, contrlRect)) == 0)
		return;
	if (memcmp(&r->contrlRect, &was->contrlRect, sizeof(Rect)) != 0)
	{
		CGRect now = windowFrame(c);

		c->frame.origin.x += r->contrlRect.left - now.origin.x;
		c->frame.origin.y += r->contrlRect.top - now.origin.y;
		c->frame.size = CGSizeMake(r->contrlRect.right - r->contrlRect.left, r->contrlRect.bottom - r->contrlRect.top);
	}
	if (r->contrlVis != was->contrlVis)
		c->visible = r->contrlVis != 0;
	if (r->contrlHilite != was->contrlHilite)
		c->hilite = r->contrlHilite;
	if (r->contrlValue != was->contrlValue)
		c->value = r->contrlValue;
	if (r->contrlMin != was->contrlMin)
		c->min = r->contrlMin;
	if (r->contrlMax != was->contrlMax)
		c->max = r->contrlMax;
	if (r->contrlData != was->contrlData)
		c->dataHandle = r->contrlData;
	if (r->contrlRfCon != was->contrlRfCon)
		c->refCon = r->contrlRfCon;
	*was = *r;  // taken: what the Control Manager changes after this is not undone by it
}

// Takes in what was written into the record, then makes the record say what the control is
static void syncRecord(ControlRef c)
{
	if (c->hiObject || !c->master)
		return;
	controlFromRecord(c);
	recordFromControl(c);
	*c->masterShadow = *(struct ControlRecordClassic*) c->master;
}

static bool attachRecord(ControlRef c)
{
	if (c->master)
		return true;
	c->masterShadow = calloc(1, sizeof(struct ControlRecordClassic));
	c->master = c->masterShadow ? _RecordNewPtr(sizeof(struct ControlRecordClassic)) : NULL;
	if (!c->master)
		return false;
	memset(c->master, 0, sizeof(struct ControlRecordClassic));
	return true;
}

static SInt32 callDefinition(ControlRef c, SInt16 message, SInt32 param)
{
	SInt32 result;

	if (!c->defProc)
		return 0;
	syncRecord(c);
	result = InvokeControlDefUPP(c->varCode, c, message, param, c->defProc);
	if (isControl(c))
		controlFromRecord(c);
	return result;
}

// The control draws itself (the definition function's drawCntl) into the window's port, clipped to the control's rectangle
static void drawCustom(ControlRef c)
{
	GrafPtr saved = NULL, port;
	RgnHandle clip, box;
	Rect r;

	if (c->cls != kClassCustom || !c->defProc || !c->window || !latentVisible(c) || !_HIWindowIsShown(c->window))
		return;
	port = (GrafPtr) GetWindowPort(c->window);
	if (!port)
		return;
	GetPort(&saved);
	SetPort(port);
	clip = NewRgn();
	box = NewRgn();
	GetClip(clip);
	rectToQD(windowFrame(c), &r);
	RectRgn(box, &r);
	SectRgn(clip, box, box);
	SetClip(box);
	QDSynchronizeCGContexts((CGrafPtr) port);
	callDefinition(c, drawCntl, kControlEntireControl);
	QDSynchronizeCGContexts((CGrafPtr) port);
	SetClip(clip);
	DisposeRgn(clip);
	DisposeRgn(box);
	SetPort(saved);
}

// The System's standard definition of buttons, checkboxes and radio buttons (the 'CDEF' resource 0), which a program's own definition
// calls for the messages it passes on: the variation code says which of the three (pushButProc 0, checkBoxProc 1, radioButProc 2;
// Macintosh Toolbox Essentials, Control Manager, "Control Definition IDs"), and the messages are those of "Defining Your Own Controls"
SInt32 _HIStandardControlDefinition(SInt16 varCode, ControlRef c, SInt16 message, void* param)
{
	static const int classes[] = { kClassPushButton, kClassCheckBox, kClassRadioButton };
	unsigned variant = varCode & 7;
	Rect r;

	if (!isControl(c) || !c->window || variant >= sizeof(classes) / sizeof(classes[0]))
		return 0;
	controlFromRecord(c);
	rectToQD(windowFrame(c), &r);

	switch (message)
	{
		case drawCntl:
		{
			if (!latentVisible(c) || !_HIWindowIsShown(c->window))
				return 0;

			CGContextRef ctx = _HIWindowBeginDrawing(c->window);

			if (!ctx)
				return 0;

			CGRect frame = windowFrame(c);
			int own = c->cls;

			CGContextSaveGState(ctx);
			_HIControlsClipToPort(ctx, c->window);
			CGContextClipToRect(ctx, frame);
			CGContextTranslateCTM(ctx, frame.origin.x, frame.origin.y);
			c->cls = classes[variant];
			drawButtonLike(c, ctx);
			c->cls = own;
			CGContextRestoreGState(ctx);
			_HIWindowEndDrawing(c->window, ctx, frame);
			return 0;
		}

		case testCntl:
		{
			UInt32 packed = (UInt32) (uintptr_t) param;
			Point where = { (short) (packed >> 16), (short) packed };

			if (c->hilite >= kControlDisabledPart || !PtInRect(where, &r))
				return kControlNoPart;
			return variant == 0 ? kControlButtonPart : kControlCheckBoxPart;
		}

		case calcCRgns:
		case calcCntlRgn:
			if (param)
				RectRgn((RgnHandle) param, &r);
			return 0;

		default:
			// initCntl, dispCntl and the rest: a button keeps nothing of its own
			return 0;
	}
}

// A user pane's draw function draws it into the window's port, clipped to the pane's rectangle (Control Manager Reference,
// ControlUserPaneDrawProcPtr: the whole pane is asked for, kControlEntireControl)
static void drawUserPane(ControlRef c)
{
	GrafPtr saved = NULL, port;
	RgnHandle clip, box;
	Rect r;

	if (c->cls != kClassUserPane || !c->paneDraw || !c->drawingEnabled || !c->window || !latentVisible(c) || !_HIWindowIsShown(c->window))
		return;
	port = (GrafPtr) GetWindowPort(c->window);
	if (!port)
		return;
	GetPort(&saved);
	SetPort(port);
	clip = NewRgn();
	box = NewRgn();
	GetClip(clip);
	rectToQD(windowFrame(c), &r);
	RectRgn(box, &r);
	SectRgn(clip, box, box);
	SetClip(box);
	QDSynchronizeCGContexts((CGrafPtr) port);
	c->paneDraw(c, kControlEntireControl);
	QDSynchronizeCGContexts((CGrafPtr) port);
	SetClip(clip);
	DisposeRgn(clip);
	DisposeRgn(box);
	SetPort(saved);
}

// The part of a user pane that a point of the window (local coordinates) is in: its hit test function's answer
static ControlPartCode testUserPane(ControlRef c, CGPoint windowPoint)
{
	Point where = { (short) floor(windowPoint.y), (short) floor(windowPoint.x) };

	return c->paneHitTest ? c->paneHitTest(c, where) : kControlNoPart;
}

// The part of the control that a point of the window (local coordinates) is in: the definition function's testCntl
static ControlPartCode testCustom(ControlRef c, CGPoint windowPoint)
{
	Point where = { (short) floor(windowPoint.y), (short) floor(windowPoint.x) };
	SInt32 packed = (SInt32) (((UInt32) (UInt16) where.v << 16) | (UInt16) where.h);

	return (ControlPartCode) (SInt16) callDefinition(c, testCntl, packed);
}
#endif

// The control and its superviews are visible
static bool latentVisible(ControlRef c)
{
	for (; c; c = c->parent)
	{
		if (!c->visible)
			return false;
	}
	return true;
}

static void setWindowOf(ControlRef c, WindowRef window)
{
	if (c->window && c->window != window)
	{
		ControlRef root = _HIWindowGetRootControl(c->window);
		if (root && root->focusControl == c)
		{
			root->focusControl = NULL;
			root->focusPart = kControlFocusNoPart;
		}
	}
	c->window = window;
	_HISetEventTargetNext(c->target, window ? GetWindowEventTarget(window) : NULL);
	for (ControlRef child = c->firstChild; child; child = child->next)
		setWindowOf(child, window);
}

// A notification of the control (with the control as its direct object) for the caller's parameters, or NULL
static EventRef createNotification(ControlRef c, UInt32 kind)
{
	EventRef event;

	if (CreateEvent(NULL, kEventClassControl, kind, _HICurrentTime(), kEventAttributeNone, &event) != noErr)
		return NULL;
	SetEventParameter(event, kEventParamDirectObject, typeControlRef, sizeof(c), &c);
	return event;
}

// Sends a notification of createNotification() to the control, and releases it
static void sendNotificationEvent(ControlRef c, EventRef event)
{
	if (!event)
		return;
	SendEventToEventTarget(event, c->target);
	ReleaseEvent(event);
}

static void sendNotification(ControlRef c, UInt32 kind)
{
	sendNotificationEvent(c, createNotification(c, kind));
}

static void windowChangedFor(ControlRef c)
{
	if (c->window)
		sendNotification(c, kEventControlOwningWindowChanged);
}

// ------------------------------------------------------------------------------------------------
// The hierarchy
// ------------------------------------------------------------------------------------------------

static void unlinkControl(ControlRef c)
{
	ControlRef parent = c->parent;

	if (!parent)
		return;
	if (c->prev)
		c->prev->next = c->next;
	else
		parent->firstChild = c->next;
	if (c->next)
		c->next->prev = c->prev;
	else
		parent->lastChild = c->prev;
	c->parent = c->prev = c->next = NULL;
	syncList(c->window);
}

static void linkControl(ControlRef parent, ControlRef c, ControlRef before /* NULL: in front */)
{
	c->parent = parent;
	c->prev = before ? before->prev : parent->lastChild;
	c->next = before;
	if (c->prev)
		c->prev->next = c;
	else
		parent->firstChild = c;
	if (before)
		before->prev = c;
	else
		parent->lastChild = c;
	syncList(parent->window);
}

static bool isAncestor(ControlRef ancestor, ControlRef c)
{
	for (; c; c = c->parent)
	{
		if (c == ancestor)
			return true;
	}
	return false;
}

static bool canEmbed(ControlRef c)
{
	return c->cls == kClassRoot || c->cls == kClassGroupBox || c->cls == kClassRadioGroup || c->cls == kClassUserPane || c->cls == kClassTabs ||
		c->cls == kClassPlacard || c->cls == kClassWindowHeader;
}

OSStatus HIViewAddSubview(HIViewRef inParent, HIViewRef inNewChild)
{
	if (!isView(inParent) || !isView(inNewChild))
		return paramErr;
	if (inParent == inNewChild || isAncestor(inNewChild, inParent) || inNewChild->cls == kClassRoot)
		return paramErr;

	if (inNewChild->parent)
	{
		invalidateControl(inNewChild);
		unlinkControl(inNewChild);
	}
	// the container takes over the reference of its new child; disposing the container releases it
	linkControl(inParent, inNewChild, NULL);
	setWindowOf(inNewChild, inParent->window);
	EventRef added = createNotification(inParent, kEventControlAddedSubControl);
	if (added)
	{
		ControlRef sub = inNewChild;
		SetEventParameter(added, kEventParamControlSubControl, typeControlRef, sizeof(sub), &sub);
	}
	sendNotificationEvent(inParent, added);
	windowChangedFor(inNewChild);
	invalidateControl(inNewChild);
#if !__LP64__
	if (isLiveView(inNewChild) && inNewChild->layout)
		HIViewApplyLayout(inNewChild);
#endif
	return noErr;
}

OSStatus HIViewRemoveFromSuperview(HIViewRef inView)
{
	if (!isView(inView))
		return paramErr;
	if (!inView->parent)
		return noErr;

	ControlRef parent = inView->parent;

	EventRef removing = createNotification(parent, kEventControlRemovingSubControl);
	if (removing)
	{
		ControlRef sub = inView;
		SetEventParameter(removing, kEventParamControlSubControl, typeControlRef, sizeof(sub), &sub);
	}
	sendNotificationEvent(parent, removing);
	invalidateControl(inView);
	unlinkControl(inView);
	setWindowOf(inView, NULL);
	return noErr;
}

bool _HIViewIsObject(ControlRef view)
{
	return isControl(view) && view->hiObject;
}

HIViewRef HIViewGetSuperview(HIViewRef inView)
{
	return isView(inView) ? inView->parent : NULL;
}

HIViewRef HIViewGetFirstSubview(HIViewRef inView)
{
	return isView(inView) ? inView->lastChild : NULL;
}

#ifndef __LP64__
HIViewRef HIViewGetLastSubview(HIViewRef inView)
{
	return isView(inView) ? inView->firstChild : NULL;
}
#endif

HIViewRef HIViewGetNextView(HIViewRef inView)
{
	return isView(inView) ? inView->prev : NULL;
}

#ifndef __LP64__
HIViewRef HIViewGetPreviousView(HIViewRef inView)
{
	return isView(inView) ? inView->next : NULL;
}
#endif

OSStatus HIViewSetZOrder(HIViewRef inView, HIViewZOrderOp inOp, HIViewRef inOther)
{
	if (!isView(inView) || !inView->parent)
		return paramErr;
	if (inOther && (!isView(inOther) || inOther->parent != inView->parent || inOther == inView))
		return paramErr;

	ControlRef parent = inView->parent;

	unlinkControl(inView);
	if (inOp == kHIViewZOrderAbove)
		linkControl(parent, inView, inOther ? inOther->next : NULL);
	else if (inOp == kHIViewZOrderBelow)
		linkControl(parent, inView, inOther ? inOther : parent->firstChild);
	else
	{
		linkControl(parent, inView, NULL);
		return paramErr;
	}
	invalidateControl(inView);
	return noErr;
}

WindowRef HIViewGetWindow(HIViewRef inView)
{
	return isView(inView) ? inView->window : NULL;
}

WindowRef GetControlOwner(ControlRef control)
{
	return isControl(control) ? control->window : NULL;
}

HIViewRef HIViewGetRoot(WindowRef inWindow)
{
	return IsValidWindowPtr(inWindow) ? _HIWindowGetRootControl(inWindow) : NULL;
}

OSStatus GetRootControl(WindowRef inWindow, ControlRef* outControl)
{
	if (!outControl)
		return paramErr;
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	*outControl = _HIWindowGetRootControl(inWindow);
	return *outControl ? noErr : errNoRootControl;
}

OSStatus CreateRootControl(WindowRef inWindow, ControlRef* outControl)
{
	if (!outControl)
		return paramErr;
	*outControl = NULL;
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	if (_HIWindowGetRootControl(inWindow))
		return errRootAlreadyExists;

	CGRect content = _HIWindowGetContentRect(inWindow);
	CGFloat structureTop = _HIWindowIsCompositing(inWindow) ? _HIWindowStructureTop(inWindow) : 0;
	ControlRef root = newControl(kClassRoot, CGRectMake(0, 0, content.size.width, content.size.height + structureTop));

	if (root)
		root->structureTop = structureTop;

	if (!root)
		return memFullErr;
	root->window = inWindow;
	_HISetEventTargetNext(root->target, GetWindowEventTarget(inWindow));
	root->id = (ControlID) { 0, 0 };
	root->features = kControlSupportsEmbedding;
	_HIWindowSetRootControl(inWindow, root);
	*outControl = root;
	return noErr;
}

const HIViewID kHIViewWindowContentID = { 'wind', 1 };

void _HIControlsWindowCreated(WindowRef window)
{
	// A compositing window has its root view, with a content view that fills it
	if (!_HIWindowIsCompositing(window))
		return;

	ControlRef root;

	if (CreateRootControl(window, &root) != noErr)
		return;

	ControlRef content = newControl(kClassUserPane, CGRectMake(0, root->structureTop, root->frame.size.width, root->frame.size.height - root->structureTop));

	if (!content)
		return;
	content->id = kHIViewWindowContentID;
	content->features = kControlSupportsEmbedding;
	linkControl(root, content, NULL);
	setWindowOf(content, window);
}

static void disposeTree(ControlRef c);

static void clearControl(ControlRef c)
{
#ifndef __LP64__
	// kEventHIObjectDestruct frees the data of the class handlers: they get the dispose notification first
	if (c->hiObject)
	{
		sendNotification(c, kEventControlDispose);
		_HIObjectSendDestruct((HIObjectRef) c);
	}
	if (c->groupTitle)
	{
		RemoveEventHandler(c->groupTitleHandler);
		c->groupTitle = NULL;
	}
	if (c->automaticDrag && c->window)
		SetAutomaticControlDragTrackingEnabledForWindow(c->window, false);
	_HIForgetViewTrackingAreas(c);
	disposeExtraData(c);
	if (c->scrollTimer)
		RemoveEventLoopTimer(c->scrollTimer);
	for (ControlRef view = liveControls; view; view = view->nextLive)
	{
		if (view->nextFocus == c)
			view->nextFocus = NULL;
		if (view->firstSubviewFocus == c)
			view->firstSubviewFocus = NULL;
	}
#endif
	while (c->lastChild)
		disposeTree(c->lastChild);
	if (c->window)
	{
		ControlRef root = _HIWindowGetRootControl(c->window);

		if (root && root->focusControl == c)
			root->focusControl = NULL;
		if (root && root->defaultButton == c)
			root->defaultButton = NULL;
		if (root && root->cancelButton == c)
			root->cancelButton = NULL;
	}
	if (!c->hiObject)
		sendNotification(c, kEventControlDispose);
#ifndef __LP64__
	free(c->layout);
	c->layout = NULL;
	if (c->displayDamage)
		CFRelease(c->displayDamage);
	c->displayDamage = NULL;
	if (c->objectAttributes.customData)
		CFRelease(c->objectAttributes.customData);
	_HIHelpForget(c);
	if (c->cls == kClassCustom)
	{
		callDefinition(c, dispCntl, 0);
		c->defProc = NULL;
	}
#endif
	unlinkControl(c);
	while (c->properties)
	{
		struct ControlProperty* p = c->properties;

		c->properties = p->next;
		free(p);
	}
#ifndef __LP64__
	if (c->auxRecord)
		DisposeHandle((Handle) c->auxRecord);
#endif
	if (c->title)
		CFRelease(c->title);
	if (c->menu && c->menuOwned)
		CFRelease((CFTypeRef) c->menu);
	_HIDestroyEventTarget(c->target);
	ControlRef* live = &liveControls;
	while (*live && *live != c)
		live = &(*live)->nextLive;
	if (*live)
		*live = c->nextLive;
	c->magic = 0;
	if (!c->hiObject && c->master)
		_RecordDisposePtr(c->master);
	free(c->masterShadow);
}

static void disposeTree(ControlRef c)
{
#if !__LP64__
	if (c->hiObject)
	{
		// clearControl() runs later and no longer knows the window
		if (c->automaticDrag && c->window)
		{
			SetAutomaticControlDragTrackingEnabledForWindow(c->window, false);
			c->automaticDrag = false;
		}
		unlinkControl(c);
		setWindowOf(c, NULL);
		CFRelease(c);
		return;
	}
#endif
	clearControl(c);
	_RecordDisposePtr(c);
}

#if !__LP64__
void _HIFinalizeObjectView(ControlRef view)
{
	clearControl(view);
}

struct HIObjectAttributes* _HIControlObjectAttributes(HIObjectRef object)
{
	ControlRef view = (ControlRef) object;
	return isLiveView(view) ? &view->objectAttributes : NULL;
}

EventTargetRef _HIExistingObjectTarget(HIObjectRef object)
{
	ControlRef view = (ControlRef) object;
	return isLiveView(view) ? view->target : NULL;
}
#endif

void _HIControlsWindowDisposing(WindowRef window)
{
	ControlRef root = _HIWindowGetRootControl(window);

	if (root)
	{
#ifndef __LP64__
		SetAutomaticControlDragTrackingEnabledForWindow(window, false);
#endif
		_HIWindowSetRootControl(window, NULL);
		disposeTree(root);
	}
}

static void disposeOne(ControlRef c)
{
	WindowRef window = c->window;
	CGRect where = windowFrame(c);

	if (window && c->cls == kClassRoot)
	{
#ifndef __LP64__
		SetAutomaticControlDragTrackingEnabledForWindow(window, false);
#endif
		_HIWindowSetRootControl(window, NULL);
	}
	disposeTree(c);
	if (window && IsValidWindowPtr(window))
		_HIWindowInvalidateRect(window, where);
}

#ifndef __LP64__
void DisposeControl(ControlRef theControl)
{
	if (isControl(theControl))
		disposeOne(theControl);
}
#endif

void _HIControlsWindowResized(WindowRef window, int width, int height)
{
	ControlRef root = _HIWindowGetRootControl(window);

	if (!root)
		return;
	root->frame.size = CGSizeMake(width, height + root->structureTop);
	ControlRef content = NULL;

	// The content view of a compositing window follows
	for (ControlRef c = root->firstChild; c; c = c->next)
	{
		if (c->id.signature == kHIViewWindowContentID.signature && c->id.id == kHIViewWindowContentID.id)
		{
			c->frame = CGRectMake(0, root->structureTop, width, height);
			content = c;
		}
	}
#if !__LP64__
	if (content && isLiveView(content))
		_HIViewLayoutSubviews(content);
	// the application's handlers may have disposed of the window
	if (IsValidWindowPtr(window) && (root = _HIWindowGetRootControl(window)))
		_HIViewLayoutSubviews(root);
#endif
}

// The views below c that draw something: each is drawn again by itself
static void invalidateTree(ControlRef c)
{
	for (ControlRef child = c->firstChild; child; child = child->next)
	{
		invalidateControl(child);
		invalidateTree(child);
	}
}

#ifndef __LP64__
// Erases the area of a control in a window that does not composite, with what it drew outset points around its bounds
static void eraseControl(WindowRef window, ControlRef control, CGFloat outset)
{
	GrafPtr saved = NULL;
	Rect bounds;

	GetPort(&saved);
	SetPortWindowPort(window);
	GetControlBounds(control, &bounds);
	InsetRect(&bounds, -(short) outset, -(short) outset);
	EraseRect(&bounds);
	SetPort(saved);
}
#endif

void _HIControlsWindowActivationChanged(WindowRef window)
{
	ControlRef root = _HIWindowGetRootControl(window);

	if (!root)
		return;
	if (_HIWindowIsCompositing(window))
		_HIWindowInvalidateRect(window, windowFrame(root));
	else
	{
		// The controls are drawn again to show whether the window is active. What the application drew between them (the items of
		// a dialog that are not controls) is not drawn over: only the application knows how to draw it
		invalidateTree(root);
#ifndef __LP64__
		// The default button's look and title colour change with the activation, also in a window whose program draws nothing again
		if (root->defaultButton && !_HIDialogsClassicProgram() && IsWindowVisible(window) && isControl(root->defaultButton))
		{
			// erased first, or the antialiased edge of the other look stays around it
			eraseControl(window, root->defaultButton, outlineOutset(root->defaultButton));
			Draw1Control(root->defaultButton);
		}
#endif
	}
}

// ------------------------------------------------------------------------------------------------
// IDs and finding
// ------------------------------------------------------------------------------------------------

static ControlRef findByID(ControlRef c, const ControlID* id)
{
	if (c->id.signature == id->signature && c->id.id == id->id && !(c->cls == kClassRoot))
		return c;
	for (ControlRef child = c->lastChild; child; child = child->prev)
	{
		ControlRef found = findByID(child, id);

		if (found)
			return found;
	}
	return NULL;
}

OSStatus HIViewFindByID(HIViewRef inStartView, HIViewID inID, HIViewRef* outControl)
{
	if (!outControl)
		return paramErr;
	*outControl = NULL;
	if (!isView(inStartView))
		return paramErr;

	// The content view of a window that has only the classic root is the root itself
	if (inID.signature == kHIViewWindowContentID.signature && inID.id == kHIViewWindowContentID.id)
	{
		ControlRef found = findByID(inStartView, &inID);

		*outControl = found ? found : (inStartView->cls == kClassRoot ? inStartView : NULL);
		return *outControl ? noErr : errUnknownControl;
	}
	*outControl = findByID(inStartView, &inID);
	return *outControl ? noErr : errUnknownControl;
}

OSStatus GetControlByID(WindowRef inWindow, const ControlID* inID, ControlRef* outControl)
{
	if (!inID || !outControl)
		return paramErr;
	*outControl = NULL;
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;

	ControlRef root = _HIWindowGetRootControl(inWindow);

	if (!root)
		return errNoRootControl;
	return HIViewFindByID(root, *inID, outControl);
}

#ifndef __LP64__
OSStatus GetControlID(ControlRef inControl, ControlID* outID)
{
	if (!isControl(inControl) || !outID)
		return paramErr;
	*outID = inControl->id;
	return noErr;
}

OSStatus SetControlID(ControlRef inControl, const ControlID* inID)
{
	if (!isControl(inControl) || !inID)
		return paramErr;
	inControl->id = *inID;
	return noErr;
}
#endif

// ------------------------------------------------------------------------------------------------
// Geometry
// ------------------------------------------------------------------------------------------------

OSStatus HIViewGetBounds(HIViewRef inView, HIRect* outRect)
{
	if (!isView(inView) || !outRect)
		return paramErr;
	*outRect = CGRectMake(inView->boundsOrigin.x, inView->boundsOrigin.y, inView->frame.size.width, inView->frame.size.height);
	return noErr;
}

OSStatus HIViewGetFrame(HIViewRef inView, HIRect* outRect)
{
	if (!isView(inView) || !outRect)
		return paramErr;
	*outRect = inView->frame;
	return noErr;
}

#ifndef __LP64__
static void layoutScrollingText(ControlRef c);
#endif

OSStatus HIViewSetFrame(HIViewRef inView, const HIRect* inRect)
{
	if (!isView(inView) || !inRect)
		return paramErr;
	if (CGRectEqualToRect(inView->frame, *inRect))
		return noErr;

	CGRect previous = inView->frame;

	invalidateControl(inView);
	inView->frame = *inRect;
	invalidateControl(inView);
#ifndef __LP64__
	layoutScrollingText(inView);
#endif
	syncWithin(inView);
	EventRef event = createNotification(inView, kEventControlBoundsChanged);
	if (event)
	{
		HIRect original = CGRectMake(inView->boundsOrigin.x, inView->boundsOrigin.y, previous.size.width, previous.size.height);
		HIRect current = CGRectMake(inView->boundsOrigin.x, inView->boundsOrigin.y, inRect->size.width, inRect->size.height);
		UInt32 attributes = 0;

		if (previous.origin.x != inRect->origin.x || previous.origin.y != inRect->origin.y)
			attributes |= 1 << 1; // kControlBoundsChangePositionChanged
		if (previous.size.width != inRect->size.width || previous.size.height != inRect->size.height)
			attributes |= 1 << 2; // kControlBoundsChangeSizeChanged
		SetEventParameter(event, kEventParamAttributes, typeUInt32, sizeof(attributes), &attributes);
		SetEventParameter(event, kEventParamOriginalBounds, typeHIRect, sizeof(original), &original);
		SetEventParameter(event, kEventParamPreviousBounds, typeHIRect, sizeof(original), &original);
		SetEventParameter(event, kEventParamCurrentBounds, typeHIRect, sizeof(current), &current);
	}
	sendNotificationEvent(inView, event);
#if !__LP64__
	if (isLiveView(inView) && !CGSizeEqualToSize(previous.size, inView->frame.size))
		_HIViewLayoutSubviews(inView);
#endif
	if (isLiveView(inView) && inView->window)
		_HIWindowRenderNow(inView->window);
	return noErr;
}

OSStatus HIViewMoveBy(HIViewRef inView, CGFloat inDX, CGFloat inDY)
{
	if (!isView(inView))
		return paramErr;

	CGRect frame = inView->frame;

	frame.origin.x += inDX;
	frame.origin.y += inDY;
	return HIViewSetFrame(inView, &frame);
}

OSStatus HIViewSetBoundsOrigin(HIViewRef inView, CGFloat inX, CGFloat inY)
{
	if (!isView(inView))
		return paramErr;
	inView->boundsOrigin = CGPointMake(inX, inY);
	changed(inView);
	return noErr;
}

OSStatus HIViewConvertPoint(HIPoint* ioPoint, HIViewRef inSourceView, HIViewRef inDestView)
{
	if (!ioPoint)
		return paramErr;
	if ((inSourceView && !isView(inSourceView)) || (inDestView && !isView(inDestView)))
		return paramErr;

	// A NULL view is the root view of the window (the coordinates start at the top of the window's frame)
	CGPoint p = *ioPoint;
	WindowRef window = inSourceView ? inSourceView->window : (inDestView ? inDestView->window : NULL);
	ControlRef root = window ? _HIWindowGetRootControl(window) : NULL;
	CGFloat rootTop = root ? root->structureTop : 0;

	if (!inSourceView)
		p.y -= rootTop;

	if (inSourceView)
	{
		CGRect f = windowFrame(inSourceView);

		p.x += f.origin.x - inSourceView->boundsOrigin.x;
		p.y += f.origin.y - inSourceView->boundsOrigin.y;
	}
	if (inDestView)
	{
		CGRect f = windowFrame(inDestView);

		p.x -= f.origin.x - inDestView->boundsOrigin.x;
		p.y -= f.origin.y - inDestView->boundsOrigin.y;
	}
	if (!inDestView)
		p.y += rootTop;
	*ioPoint = p;
	return noErr;
}

OSStatus HIViewConvertRect(HIRect* ioRect, HIViewRef inSourceView, HIViewRef inDestView)
{
	if (!ioRect)
		return paramErr;

	HIPoint origin = ioRect->origin;
	OSStatus status = HIViewConvertPoint(&origin, inSourceView, inDestView);

	if (status == noErr)
		ioRect->origin = origin;
	return status;
}

Rect* GetControlBounds(ControlRef control, Rect* bounds)
{
	if (!bounds)
		return NULL;
	if (!isControl(control))
	{
		*bounds = (Rect) { 0, 0, 0, 0 };
		return bounds;
	}
	rectToQD(windowFrame(control), bounds);
	return bounds;
}

#ifndef __LP64__
void SetControlBounds(ControlRef control, const Rect* bounds)
{
	if (!isControl(control) || !bounds)
		return;

	CGRect r = rectFromQD(bounds);

	// The rectangle is in the window's coordinates: the frame is in the superview's
	if (control->parent)
	{
		CGRect parent = windowFrame(control->parent);

		r.origin.x -= parent.origin.x - control->parent->boundsOrigin.x;
		r.origin.y -= parent.origin.y - control->parent->boundsOrigin.y;
	}
	HIViewSetFrame(control, &r);
}

void MoveControl(ControlRef theControl, SInt16 h, SInt16 v)
{
	if (!isControl(theControl))
		return;

	Rect bounds;

	GetControlBounds(theControl, &bounds);
	OffsetRect(&bounds, h - bounds.left, v - bounds.top);
	SetControlBounds(theControl, &bounds);
}

void SizeControl(ControlRef theControl, SInt16 w, SInt16 h)
{
	if (!isControl(theControl))
		return;

	Rect bounds;

	GetControlBounds(theControl, &bounds);
	bounds.right = bounds.left + w;
	bounds.bottom = bounds.top + h;
	SetControlBounds(theControl, &bounds);
}
#endif

// ------------------------------------------------------------------------------------------------
// Visibility, state
// ------------------------------------------------------------------------------------------------

OSStatus HIViewSetVisible(HIViewRef inView, Boolean inVisible)
{
	if (!isView(inView))
		return paramErr;
	if (inView->visible == (inVisible != 0))
		return noErr;
	if (!inVisible)
		invalidateControl(inView);
	inView->visible = inVisible != 0;
	syncRecord(inView);
#ifndef __LP64__
	if (inVisible && !drawnByApplication(inView))
#else
	if (inVisible && inView->cls != kClassCustom)
#endif
		invalidateControl(inView);
	sendNotification(inView, kEventControlVisibilityChanged);
	if (inView->window)
		_HIWindowRenderNow(inView->window);
#ifndef __LP64__
	if (inVisible && drawnByApplication(inView))
	{
		drawCustom(inView);
		drawUserPane(inView);
	}
#endif
	return noErr;
}

Boolean HIViewIsVisible(HIViewRef inView)
{
	// A view is visible when it and its superviews are and the window is shown
	return isView(inView) && latentVisible(inView) && (!inView->window || _HIWindowIsShown(inView->window));
}

Boolean IsControlVisible(ControlRef inControl)
{
	return isControl(inControl) && inControl->visible;
}

#ifndef __LP64__
void ShowControl(ControlRef theControl)
{
	HIViewSetVisible(theControl, true);
}

void HideControl(ControlRef theControl)
{
	HIViewSetVisible(theControl, false);
}
#endif

OSStatus HIViewSetEnabled(HIViewRef inView, Boolean inEnabled)
{
	if (!isView(inView))
		return paramErr;
	if (inView->enabled == (inEnabled != 0))
		return noErr;
	inView->enabled = inEnabled != 0;
	// the check box or pop-up button that titles a group box goes with its box
#ifndef __LP64__
	if (inView->groupTitle)
		HIViewSetEnabled(inView->groupTitle, inEnabled);
	if (inView->scrollBar)
		HIViewSetEnabled(inView->scrollBar, inEnabled);
#endif
	sendNotification(inView, kEventControlEnabledStateChanged);
	changed(inView);
	return noErr;
}

Boolean HIViewIsEnabled(HIViewRef inView)
{
	return isView(inView) && inView->enabled;
}

OSStatus EnableControl(ControlRef inControl)
{
	return HIViewSetEnabled(inControl, true);
}

OSStatus DisableControl(ControlRef inControl)
{
	return HIViewSetEnabled(inControl, false);
}

#ifndef __LP64__
Boolean IsControlEnabled(ControlRef inControl)
{
	return HIViewIsEnabled(inControl);
}
#endif

OSStatus HIViewSetActivated(HIViewRef inView, Boolean inSetActivated)
{
	if (!isView(inView))
		return paramErr;
	if (inView->activated != (inSetActivated != 0))
	{
		inView->activated = inSetActivated != 0;
		sendNotification(inView, inSetActivated ? kEventControlActivate : kEventControlDeactivate);
#ifndef __LP64__
		if (inView->cls == kClassUserPane && inView->paneActivate)
			inView->paneActivate(inView, inSetActivated != 0);
#endif
		changed(inView);
	}
	return noErr;
}

Boolean HIViewIsActive(HIViewRef inView, Boolean* outIsLatentActive)
{
	if (!isView(inView))
		return false;

	bool latent = inView->activated;

	if (outIsLatentActive)
		*outIsLatentActive = latent;
	return latent && (!inView->window || _HIWindowControlsActive(inView->window));
}

OSStatus ActivateControl(ControlRef inControl)
{
	return HIViewSetActivated(inControl, true);
}

OSStatus DeactivateControl(ControlRef inControl)
{
	return HIViewSetActivated(inControl, false);
}

Boolean IsControlActive(ControlRef inControl)
{
	return HIViewIsActive(inControl, NULL);
}

OSStatus HIViewSetDrawingEnabled(HIViewRef inView, Boolean inEnabled)
{
	if (!isView(inView))
		return paramErr;
	inView->drawingEnabled = inEnabled != 0;
	syncList(inView->window);
	return noErr;
}

Boolean HIViewIsDrawingEnabled(HIViewRef inView)
{
	return isView(inView) && inView->drawingEnabled;
}

OSStatus HIViewSetHilite(HIViewRef inView, HIViewPartCode inHilitePart)
{
	if (!isView(inView))
		return paramErr;
	if (inView->hilite != inHilitePart)
	{
		inView->hilite = inHilitePart;
		sendNotification(inView, kEventControlHiliteChanged);
		changed(inView);
	}
	return noErr;
}

#ifndef __LP64__
void HiliteControl(ControlRef theControl, ControlPartCode hiliteState)
{
	HIViewSetHilite(theControl, hiliteState);
}
#endif

// The highlight that HiliteControl() or the tracking of a click set: kControlNoPart, a part, kControlInactivePart (255)
// or kControlDisabledPart (254)
ControlPartCode GetControlHilite(ControlRef inControl)
{
	return isControl(inControl) ? inControl->hilite : kControlNoPart;
}

OSStatus HIViewSetNeedsDisplay(HIViewRef inView, Boolean inNeedsDisplay)
{
	if (!isView(inView))
		return paramErr;
	if (inNeedsDisplay)
		invalidateControl(inView);
#if !__LP64__
	else if (inView->displayDamage)
	{
		CFRelease(inView->displayDamage);
		inView->displayDamage = NULL;
	}
#endif
	return noErr;
}

OSStatus HIViewSetNeedsDisplayInRect(HIViewRef inView, const HIRect* inRect, Boolean inNeedsDisplay)
{
	if (!isView(inView) || !inRect)
		return paramErr;
#if !__LP64__
	HIRect bounds = { inView->boundsOrigin, inView->frame.size };
	CGRect dirty = CGRectIntersection(bounds, *inRect);
	if (!CGRectIsNull(dirty) && !CGRectIsEmpty(dirty))
	{
		OSStatus status = updateViewDamageRect(inView, dirty, inNeedsDisplay);
		if (status != noErr)
			return status;
	}
#endif
	if (inNeedsDisplay && inView->window && inView->visible)
	{
		CGRect r = *inRect;
		CGRect f = windowFrame(inView);

		r.origin.x += f.origin.x - inView->boundsOrigin.x;
		r.origin.y += f.origin.y - inView->boundsOrigin.y;
		r = CGRectIntersection(r, f);
		if (!CGRectIsNull(r))
			_HIWindowInvalidateRect(inView->window, r);
	}
	return noErr;
}

OSStatus HIViewRender(HIViewRef inView)
{
	if (!isView(inView))
		return paramErr;
	if (inView->window)
		_HIWindowRenderNow(inView->window);
	return noErr;
}

// ------------------------------------------------------------------------------------------------
// Values
// ------------------------------------------------------------------------------------------------

#ifndef __LP64__
// Makes the radio button at position (from 1) the only selected one of a radio group; 0 selects none. The handlers of
// the program run for every change and may add or dispose of controls, so the buttons are collected first.
static void selectRadioButton(ControlRef group, SInt32 position)
{
	UInt32 count = 0, i = 0;

	for (ControlRef child = group->firstChild; child; child = child->next)
		count += child->cls == kClassRadioButton;
	if (!count)
		return;

	ControlRef* buttons = malloc(count * sizeof(*buttons));

	if (!buttons)
		return;
	for (ControlRef child = group->firstChild; child; child = child->next)
	{
		if (child->cls == kClassRadioButton)
			buttons[i++] = child;
	}
	for (i = 0; i < count; i++)
	{
		if (IsValidControlHandle(buttons[i]))
			HIViewSetValue(buttons[i], (SInt32) (i + 1) == position);
	}
	free(buttons);
}
#endif

static void valueChanged(ControlRef c)
{
#ifndef __LP64__
	if (c->groupTitle && c->groupTitle->value != c->value)
	{
		HIViewSetValue(c->groupTitle, c->value);
		if (!IsValidControlHandle(c))
			return;
	}
	if (c->cls == kClassRadioButton && c->value && c->parent && c->parent->cls == kClassRadioGroup)
	{
		ControlRef group = c->parent;
		SInt32 position = 0, count = 0;

		for (ControlRef child = group->firstChild; child; child = child->next)
		{
			if (child->cls != kClassRadioButton)
				continue;
			count++;
			if (child == c)
				position = count;
		}
		group->max = count;
		if (group->value != position)
		{
			group->value = position;
			selectRadioButton(group, position);
			if (!IsValidControlHandle(group) || !IsValidControlHandle(c))
				return;
			sendNotification(group, kEventControlValueFieldChanged);
			if (!IsValidControlHandle(c))
				return;
		}
	}
#endif
	sendNotification(c, kEventControlValueFieldChanged);
	changed(c);
}

SInt32 HIViewGetValue(HIViewRef inView)
{
	if (isControl(inView))
		syncRecord(inView);
	return isControl(inView) ? inView->value : 0;
}

#ifndef __LP64__
SInt32 GetControl32BitValue(ControlRef theControl)
{
	return HIViewGetValue(theControl);
}
#endif

static SInt32 clampValue(ControlRef c, SInt32 v)
{
	if (c->max >= c->min)
		return v < c->min ? c->min : (v > c->max ? c->max : v);
	return v;
}

OSStatus HIViewSetValue(HIViewRef inView, SInt32 inValue)
{
	if (!isView(inView))
		return paramErr;
	syncRecord(inView);
#ifndef __LP64__
	if (inView->groupTitle)
	{
		// the limits are those of the check box or pop-up button that is the title
		inView->min = inView->groupTitle->min;
		inView->max = inView->groupTitle->max;
	}
	if (inView->cls == kClassRadioGroup)
	{
		SInt32 count = 0;

		for (ControlRef child = inView->firstChild; child; child = child->next)
			count += child->cls == kClassRadioButton;
		inView->max = count;
		selectRadioButton(inView, clampValue(inView, inValue));
		if (!IsValidControlHandle(inView))
			return noErr;
	}
#endif
	inValue = clampValue(inView, inValue);
	if (inView->value != inValue)
	{
		inView->value = inValue;
		valueChanged(inView);
	}
	return noErr;
}

SInt32 HIViewGetMinimum(HIViewRef inView)
{
	if (isView(inView))
		syncRecord(inView);
	return isView(inView) ? inView->min : 0;
}

SInt32 HIViewGetMaximum(HIViewRef inView)
{
	if (isView(inView))
		syncRecord(inView);
	return isView(inView) ? inView->max : 0;
}

OSStatus HIViewSetMinimum(HIViewRef inView, SInt32 inValue)
{
	if (!isView(inView))
		return paramErr;
	if (inView->min == inValue)
		return noErr;
	inView->min = inValue;
	if (inView->value < inValue)
		inView->value = inValue;
	valueChanged(inView);
	return noErr;
}

OSStatus HIViewSetMaximum(HIViewRef inView, SInt32 inValue)
{
	if (!isView(inView))
		return paramErr;
	if (inView->max == inValue)
		return noErr;
	inView->max = inValue;
#ifndef __LP64__
	if (inView->cls == kClassTabs)
		resizeTabs(inView, inValue);
#endif
	if (inView->value > inValue && inValue >= inView->min)
		inView->value = inValue;
	valueChanged(inView);
	return noErr;
}

SInt16 GetControlValue(ControlRef theControl)
{
	return (SInt16) HIViewGetValue(theControl);
}

void SetControlValue(ControlRef theControl, SInt16 newValue)
{
	HIViewSetValue(theControl, newValue);
}

#ifndef __LP64__
void SetControl32BitValue(ControlRef theControl, SInt32 newValue)
{
	HIViewSetValue(theControl, newValue);
}

SInt16 GetControlMinimum(ControlRef theControl)
{
	return (SInt16) HIViewGetMinimum(theControl);
}

void SetControlMinimum(ControlRef theControl, SInt16 newMinimum)
{
	HIViewSetMinimum(theControl, newMinimum);
}

SInt16 GetControlMaximum(ControlRef theControl)
{
	return (SInt16) HIViewGetMaximum(theControl);
}

void SetControlMaximum(ControlRef theControl, SInt16 newMaximum)
{
	HIViewSetMaximum(theControl, newMaximum);
}

SInt32 GetControlViewSize(ControlRef theControl)
{
	return isControl(theControl) ? theControl->viewSize : 0;
}

void SetControlViewSize(ControlRef theControl, SInt32 newViewSize)
{
	if (isControl(theControl) && theControl->viewSize != newViewSize)
	{
		theControl->viewSize = newViewSize;
		changed(theControl);
	}
}

// The variation code of the control's definition function (Control Manager Reference, GetControlVariant)
SInt16 GetControlVariant(ControlRef theControl)
{
	return isControl(theControl) ? theControl->varCode : 0;
}

SInt32 GetControlReference(ControlRef theControl)
{
	if (isControl(theControl))
		syncRecord(theControl);
	return isControl(theControl) ? (SInt32) theControl->refCon : 0;
}

void SetControlReference(ControlRef theControl, SInt32 data)
{
	if (isControl(theControl))
	{
		syncRecord(theControl);
		theControl->refCon = data;
		syncRecord(theControl);
	}
}

// The default control color table, which an auxiliary control record refers to while the control has none of its own (Inside
// Macintosh: Macintosh Toolbox Essentials, "The Auxiliary Control Record"): frame, body, text and scroll box, black text in a white
// body with a black frame. A definition function reads the colors of its parts from it. All records share the one table.
static Handle defaultControlColorTable(void)
{
	// the control color table record ("The Control Color Table Record"): four ColorSpec records, ctSize 3
	struct ControlColorTable
	{
		SInt32 ccSeed;
		SInt16 ccRider;
		SInt16 ctSize;
		ColorSpec ctTable[4];
	};
	static Handle table;

	if (table)
		return table;
	table = NewHandleClear(sizeof(struct ControlColorTable));
	if (table)
	{
		struct ControlColorTable *t = (struct ControlColorTable*) *table;

		t->ctSize = 3;
		for (int part = 0; part < 4; part++)
		{
			UInt16 level = part == 1 || part == 3 ? 0xFFFF : 0;

			t->ctTable[part].value = part;
			t->ctTable[part].rgb.red = t->ctTable[part].rgb.green = t->ctTable[part].rgb.blue = level;
		}
	}
	return table;
}

// Control Manager Reference, GetAuxiliaryControlRecord (also GetAuxCtl): the handle of the control's auxiliary control record, whose
// acRefCon is the program's. No control here has a color table of its own (a classic program's SetControlColor keeps none), so the
// answer is FALSE, which is the documented answer for a control whose color table was not changed. The record is made when
// first asked for (cleared, owned by the control) and stays the same handle until the control is disposed of.
Boolean GetAuxiliaryControlRecord(ControlRef theControl, AuxCtlHandle* acHndl)
{
	if (!acHndl)
		return false;
	*acHndl = NULL;
	if (!isControl(theControl))
		return false;
	if (!theControl->auxRecord)
	{
		AuxCtlHandle h = (AuxCtlHandle) NewHandleClear(sizeof(AuxCtlRec));

		if (!h)
			return false;
		(*h)->acOwner = theControl;
		(*h)->acCTable = defaultControlColorTable();
		theControl->auxRecord = h;
	}
	*acHndl = theControl->auxRecord;
	return false;
}
#endif

#ifndef __LP64__
SInt32 GetControl32BitMinimum(ControlRef theControl)
{
	return HIViewGetMinimum(theControl);
}

void SetControl32BitMinimum(ControlRef theControl, SInt32 newMinimum)
{
	HIViewSetMinimum(theControl, newMinimum);
}

SInt32 GetControl32BitMaximum(ControlRef theControl)
{
	return HIViewGetMaximum(theControl);
}

void SetControl32BitMaximum(ControlRef theControl, SInt32 newMaximum)
{
	HIViewSetMaximum(theControl, newMaximum);
}
#endif

// ------------------------------------------------------------------------------------------------
// Title, command, properties, kind
// ------------------------------------------------------------------------------------------------

void _HIControlSetTextOwner(ControlRef control, const HIControlTextOwner* owner, void* refCon)
{
	if (isControl(control))
	{
		control->textOwner = owner;
		control->textOwnerRef = refCon;
	}
}

// The text of the control (the caller releases it): the owner's text, or the control's title
static CFStringRef copyText(ControlRef c)
{
	CFStringRef text = c->textOwner && c->textOwner->copyText ? c->textOwner->copyText(c, c->textOwnerRef) : NULL;

	if (text)
		return text;
	return CFRetain(c->title ? c->title : CFSTR(""));
}

OSStatus SetControlTitleWithCFString(ControlRef inControl, CFStringRef inString)
{
	if (!isControl(inControl))
		return paramErr;
#ifndef __LP64__
	if (inControl->groupTitle)
		return SetControlTitleWithCFString(inControl->groupTitle, inString);
#endif
	if (inControl->textOwner && inControl->textOwner->setText)
	{
		OSStatus status = inControl->textOwner->setText(inControl, inString ? inString : CFSTR(""), inControl->textOwnerRef);

		if (status == noErr)
		{
			sendNotification(inControl, kEventControlTitleChanged);
			changed(inControl);
		}
		return status;
	}

	CFStringRef copy = inString ? CFStringCreateCopy(NULL, inString) : NULL;

	if (inControl->title)
		CFRelease(inControl->title);
	inControl->title = copy;
	syncRecord(inControl);
	sendNotification(inControl, kEventControlTitleChanged);
	changed(inControl);
	return noErr;
}

OSStatus CopyControlTitleAsCFString(ControlRef inControl, CFStringRef* outString)
{
	if (!isControl(inControl) || !outString)
		return paramErr;
#ifndef __LP64__
	if (inControl->groupTitle)
		return CopyControlTitleAsCFString(inControl->groupTitle, outString);
#endif
	*outString = copyText(inControl);
	return noErr;
}

#ifndef __LP64__
void SetControlTitle(ControlRef theControl, ConstStr255Param title)
{
	if (!isControl(theControl))
		return;

	CFStringRef string = title ? CFStringCreateWithPascalString(NULL, title, kCFStringEncodingMacRoman) : NULL;

	SetControlTitleWithCFString(theControl, string);
	if (string)
		CFRelease(string);
}

void GetControlTitle(ControlRef theControl, Str255 title)
{
	title[0] = 0;
	if (isControl(theControl))
	{
		CFStringRef text = copyText(theControl);

		CFStringGetPascalString(text, title, 256, kCFStringEncodingMacRoman);
		CFRelease(text);
	}
}
#endif

OSStatus SetControlCommandID(ControlRef inControl, UInt32 inCommandID)
{
	if (!isControl(inControl))
		return paramErr;
	inControl->command = inCommandID;
	return noErr;
}

#ifndef __LP64__
OSStatus GetControlCommandID(ControlRef inControl, UInt32* outCommandID)
{
	if (!isControl(inControl) || !outCommandID)
		return paramErr;
	*outCommandID = inControl->command;
	return noErr;
}
#endif

OSStatus HIViewSetCommandID(HIViewRef inView, UInt32 inCommandID)
{
	return SetControlCommandID(inView, inCommandID);
}

OSStatus HIViewGetCommandID(HIViewRef inView, UInt32* outCommandID)
{
	if (!isView(inView) || !outCommandID)
		return paramErr;
	*outCommandID = inView->command;
	return noErr;
}

static struct ControlProperty** controlPropertySlot(ControlRef control, OSType creator, OSType tag)
{
	struct ControlProperty** slot = &control->properties;

	while (*slot && ((*slot)->creator != creator || (*slot)->tag != tag))
		slot = &(*slot)->next;
	return slot;
}

OSStatus SetControlProperty(ControlRef control, OSType creator, OSType tag, ByteCount size, const void* data)
{
	if (!isControl(control) || (size && !data))
		return paramErr;

	struct ControlProperty** slot = controlPropertySlot(control, creator, tag);
	struct ControlProperty* old = *slot;
	struct ControlProperty* property = old;

	if (!old || old->size != size)
	{
		if (size > SIZE_MAX - sizeof(*property))
			return memFullErr;
		property = malloc(sizeof(*property) + size);
		if (!property)
			return memFullErr;
		property->creator = creator;
		property->tag = tag;
		property->size = size;
		property->attributes = old ? old->attributes : 0;
		property->next = old ? old->next : NULL;
		*slot = property;
		free(old);
	}
	if (size)
		memcpy(property->data, data, size);
	return noErr;
}

OSStatus GetControlProperty(ControlRef control, OSType creator, OSType tag, ByteCount bufferSize, ByteCount* actualSize, void* buffer)
{
	if (!isControl(control))
		return paramErr;
	for (struct ControlProperty* p = control->properties; p; p = p->next)
	{
		if (p->creator == creator && p->tag == tag)
		{
			if (actualSize)
				*actualSize = p->size;
			if (bufferSize < p->size)
				return errDataSizeMismatch;
			if (p->size)
			{
				if (!buffer)
					return paramErr;
				memcpy(buffer, p->data, p->size);
			}
			return noErr;
		}
	}
	// QUIRK: a property that is not there is errWindowPropertyNotFound, as for windows. Not documented. Evidence:
	// black-box observation on macOS 10.14.4 i386 (tier 2). Test: test_quirk_control_property_not_found
	return errWindowPropertyNotFound;
}

OSStatus GetControlPropertySize(ControlRef control, OSType propertyCreator, OSType propertyTag, UInt32* size)
{
	if (!isControl(control) || !size)
		return paramErr;

	struct ControlProperty* property = *controlPropertySlot(control, propertyCreator, propertyTag);

	if (!property)
		return errWindowPropertyNotFound;
	*size = property->size;
	return noErr;
}

OSStatus GetControlPropertyAttributes(ControlRef control, OSType propertyCreator, OSType propertyTag, UInt32* attributes)
{
	if (!isControl(control) || !attributes)
		return paramErr;

	struct ControlProperty* property = *controlPropertySlot(control, propertyCreator, propertyTag);

	if (!property)
		return errWindowPropertyNotFound;
	*attributes = property->attributes;
	return noErr;
}

OSStatus ChangeControlPropertyAttributes(ControlRef control, OSType propertyCreator, OSType propertyTag, UInt32 attributesToSet, UInt32 attributesToClear)
{
	if (!isControl(control))
		return paramErr;

	struct ControlProperty* property = *controlPropertySlot(control, propertyCreator, propertyTag);

	if (!property)
		return errWindowPropertyNotFound;
	property->attributes = (property->attributes | attributesToSet) & ~attributesToClear;
	return noErr;
}

OSStatus RemoveControlProperty(ControlRef control, OSType creator, OSType tag)
{
	if (!isControl(control))
		return paramErr;
	for (struct ControlProperty** p = &control->properties; *p; p = &(*p)->next)
	{
		if ((*p)->creator == creator && (*p)->tag == tag)
		{
			struct ControlProperty* old = *p;

			*p = old->next;
			free(old);
			return noErr;
		}
	}
	return errWindowPropertyNotFound;
}

static const struct { int cls; OSType kind; } kKinds[] = {
	{ kClassRoot, 'root' }, { kClassUserPane, 'upan' }, { kClassPushButton, 'push' }, { kClassCheckBox, 'cbox' },
	{ kClassRadioButton, 'rdio' }, { kClassBevelButton, 'bevl' }, { kClassSlider, 'sldr' }, { kClassScrollBar, 'sbar' },
	{ kClassStaticText, 'stxt' }, { kClassGroupBox, 'grpb' }, { kClassSeparator, 'sepa' }, { kClassPopupButton, 'popb' },
	{ kClassProgressBar, 'prgb' }, { kClassDisclosureTriangle, 'dist' }, { kClassEditText, 'etxt' }, { kClassPicture, 'pict' },
	{ kClassIcon, 'icon' }, { kClassDataBrowser, 'datb' }, { kClassTabs, 'tabs' }, { kClassLittleArrows, 'larr' }, { kClassChasingArrows, 'carr' },
	{ kClassPlacard, 'plac' }, { kClassWindowHeader, 'whed' }, { kClassClock, 'clck' }, { kClassImageWell, 'well' },
	{ kClassRoundButton, 'rndb' }, { kClassListBox, 'lbox' },
	{ kClassRelevanceBar, 'relb' }, { kClassPopupArrow, 'parr' },
	{ kClassScrollingText, 'stbx' }, { kClassRadioGroup, 'rgrp' },
};

#if !__LP64__
void _HIControlSetKind(ControlRef control, OSType kind)
{
	if (isView(control))
		control->viewKind = kind;
}

void _HIControlAddFeatures(ControlRef control, UInt32 features)
{
	if (isView(control) && control->cls == kClassUserPane)
		control->features |= features;
}
#endif

OSStatus GetControlKind(ControlRef inControl, ControlKind* outControlKind)
{
	if (!isControl(inControl) || !outControlKind)
		return paramErr;
	for (size_t i = 0; i < sizeof(kKinds) / sizeof(kKinds[0]); i++)
	{
		if (kKinds[i].cls == inControl->cls)
		{
			outControlKind->signature = 'appl';
			outControlKind->kind = inControl->unicodeText ? 'eutx' : kKinds[i].kind;
#ifndef __LP64__
			if (inControl->kindOverride)
				outControlKind->kind = inControl->kindOverride;
			// QUIRK: a control of a toolbox object class has the kind 'base'. Not documented. Evidence: black-box observation on
			// macOS 10.14.4 i386 (tier 2). Test: test_quirk_object_class_kind in tests/src/carbon_object_class.c
			if (inControl->objectClass)
				outControlKind->kind = 'base';
			if (inControl->viewKind)
				outControlKind->kind = inControl->viewKind;
#endif
			return noErr;
		}
	}
	return errUnknownControl;
}

// QUIRK: the feature bits GetControlFeatures() reports for the standard controls are the ones of the system's
// controls: push button 0x01020250, check box 0x01024240, radio button 0x01024a40, slider and scroll bar 0x00820641,
// static text 0x00020240, bevel button 0x01020240; a user pane has the features it was made with and data access.
// Not documented as a list. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2, the probe of the Control
// Manager, CHECK in test_quirk_control_features of tests/src/carbon_controls.c).
// Test: test_quirk_control_features
static UInt32 featuresOf(ControlRef c)
{
	switch (c->cls)
	{
		case kClassRoot: return kControlSupportsEmbedding;
		case kClassUserPane: return c->features | kControlSupportsDataAccess;
		case kClassGroupBox:
		case kClassTabs:
		case kClassPlacard:
		case kClassWindowHeader: return kControlSupportsEmbedding | kControlSupportsDataAccess;
		case kClassPushButton: return 0x01020250;
		case kClassBevelButton: return 0x01020240;
		case kClassPopupButton: return 0x01020240;
		case kClassCheckBox: return 0x01024240;
		case kClassRadioButton: return 0x01024a40;
		case kClassSlider:
		case kClassScrollBar: return 0x00820641;
		case kClassStaticText: return 0x00020240;
		case kClassDataBrowser: return kControlSupportsFocus | kControlSupportsDataAccess;
		default: return kControlSupportsDataAccess;
	}
}

OSStatus GetControlFeatures(ControlRef inControl, UInt32* outFeatures)
{
	if (!isControl(inControl) || !outFeatures)
		return paramErr;
	*outFeatures = featuresOf(inControl);
	return noErr;
}

// ------------------------------------------------------------------------------------------------
// Keyboard focus
// ------------------------------------------------------------------------------------------------

#ifndef __LP64__
// The control that the focus part is set for is asked in a kEventControlSetFocusPart event, which its handlers answer
// with the part that has the focus now (kControlFocusNoPart: none). A control that does not handle it and supports
// focus takes the whole control as the part, or the part that was asked for.
static OSStatus askFocusPart(ControlRef c, ControlPartCode* part)
{
	EventRef event;
	OSStatus status = CreateEvent(NULL, kEventClassControl, kEventControlSetFocusPart, 0, kEventAttributeNone, &event);

	if (status != noErr)
		return status;
	SetEventParameter(event, kEventParamDirectObject, typeControlRef, sizeof(c), &c);
	SetEventParameter(event, kEventParamControlPart, typeControlPartCode, sizeof(*part), part);
	status = SendEventToEventTargetWithOptions(event, c->target, kEventTargetDontPropagate);
	if (status == noErr)
		GetEventParameter(event, kEventParamControlPart, typeControlPartCode, NULL, sizeof(*part), NULL, part);
	ReleaseEvent(event);
#ifndef __LP64__
	// a user pane's focus function takes the request and says which part has the focus now
	if (status == eventNotHandledErr && c->cls == kClassUserPane && c->paneFocus)
	{
		*part = c->paneFocus(c, *part);
		return noErr;
	}
#endif
	if (status == eventNotHandledErr)
	{
		UInt32 features = featuresOf(c);

		if (!(features & kControlSupportsFocus))
			return errCouldntSetFocus;
		*part = *part == kControlFocusNoPart ? kControlFocusNoPart : (*part < 0 ? 1 : *part);
		status = noErr;
	}
	return status;
}

static ControlRef focusRootOf(WindowRef window)
{
	return IsValidWindowPtr(window) ? _HIWindowGetRootControl(window) : NULL;
}

// Takes the focus from the control that has it
static void dropFocus(ControlRef root)
{
	ControlRef old = root->focusControl;

	root->focusControl = NULL;
	root->focusPart = kControlFocusNoPart;
	if (isControl(old))
	{
		ControlPartCode none = kControlFocusNoPart;

		askFocusPart(old, &none);
		if (old->window && IsValidWindowPtr(old->window))
			_HIWindowInvalidateRect(old->window, windowFrame(old));
	}
}

OSErr SetKeyboardFocus(WindowRef inWindow, ControlRef inControl, ControlFocusPart inPart)
{
	ControlRef root = focusRootOf(inWindow);

	if (!isControl(inControl) || inControl->window != inWindow)
		return paramErr;
	if (!root)
		return errCouldntSetFocus;
	if (inPart == kControlFocusNoPart)
	{
		if (root->focusControl == inControl)
			dropFocus(root);
		return noErr;
	}

	// The control may be hidden or deactivated: the focus is kept by such a control
	ControlPartCode part = inPart;
	OSStatus status = askFocusPart(inControl, &part);

	if (status != noErr)
		return status;
	if (part == kControlFocusNoPart)
		return errCouldntSetFocus;
	if (root->focusControl && root->focusControl != inControl)
		dropFocus(root);
	root->focusControl = inControl;
	root->focusPart = part;
	_HIWindowInvalidateRect(inWindow, windowFrame(inControl));
	return noErr;
}

OSErr GetKeyboardFocus(WindowRef inWindow, ControlRef* outControl)
{
	ControlRef root = focusRootOf(inWindow);

	if (!outControl)
		return paramErr;
	*outControl = root && isControl(root->focusControl) ? root->focusControl : NULL;
	return noErr;
}

OSErr ClearKeyboardFocus(WindowRef inWindow)
{
	ControlRef root = focusRootOf(inWindow);

	if (root && root->focusControl)
		dropFocus(root);
	return noErr;
}

static bool canTakeFocus(ControlRef c)
{
	return c->visible && c->enabled && c->activated && (featuresOf(c) & kControlSupportsFocus);
}

// The controls of the window that can take the focus, in the order they were added (an embedder before what it holds)
static bool collectFocusable(ControlRef c, ControlRef** list, size_t* count, size_t* capacity)
{
	ControlRef first = c->firstSubviewFocus && c->firstSubviewFocus->parent == c ? c->firstSubviewFocus : c->firstChild;
	if (!first)
		return true;

	ControlRef child = first;
	do
	{
		if (canTakeFocus(child))
		{
			if (*count == *capacity)
			{
				size_t next = *capacity ? *capacity * 2 : 16;
				if (next > SIZE_MAX / sizeof(**list) || next < *capacity)
					return false;
				ControlRef* grown = realloc(*list, next * sizeof(**list));
				if (!grown)
					return false;
				*list = grown;
				*capacity = next;
			}
			(*list)[(*count)++] = child;
		}
		if (!collectFocusable(child, list, count, capacity))
			return false;
		child = child->next ? child->next : c->firstChild;
	} while (child != first);
	return true;
}

// The focus owner may advance its own part before focus moves to another control.
static OSErr moveFocusIn(ControlRef scope, WindowRef window, ControlPartCode direction)
{
	ControlRef root = focusRootOf(window);

	if (!root)
		return errCouldntSetFocus;

	ControlRef current = isControl(root->focusControl) ? root->focusControl : NULL;

	if (!scope)
		scope = root;
	if (current && isAncestor(scope, current))
	{
		ControlPartCode part = direction;

		if (askFocusPart(current, &part) == noErr && part != kControlFocusNoPart && part != direction)
		{
			root->focusPart = part;
			return noErr;
		}
	}

	ControlRef* list = NULL;
	size_t count = 0, capacity = 0;

	if (!collectFocusable(scope, &list, &count, &capacity))
	{
		free(list);
		return memFullErr;
	}

	long index = -1;
	long preferred = -1;

	for (size_t i = 0; i < count; i++)
	{
		if (list[i] == current)
			index = (long) i;
		if (current && (direction == kControlFocusNextPart ? list[i] == current->nextFocus : list[i]->nextFocus == current))
			preferred = (long) i;
	}
	dropFocus(root);

	OSErr result = noErr;

	for (size_t tried = 0; tried < count; tried++)
	{
		long step = direction == kControlFocusNextPart ? 1 : -1;
		long from = preferred >= 0 ? preferred - step : index < 0 ? (step > 0 ? -1 : (long) count) : index;
		long at = ((from + step * (long) (tried + 1)) % (long) count + (long) count) % (long) count;

		ControlPartCode part = direction;

		if (askFocusPart(list[at], &part) == noErr && part != kControlFocusNoPart)
		{
			root->focusControl = list[at];
			root->focusPart = part;
			_HIWindowInvalidateRect(window, windowFrame(list[at]));
			break;
		}
	}
	free(list);
	return result;
}

static OSErr moveFocus(WindowRef window, ControlPartCode direction)
{
	return moveFocusIn(NULL, window, direction);
}

OSErr AdvanceKeyboardFocus(WindowRef inWindow)
{
	return moveFocus(inWindow, kControlFocusNextPart);
}

OSErr ReverseKeyboardFocus(WindowRef inWindow)
{
	return moveFocus(inWindow, kControlFocusPrevPart);
}
#endif

// ------------------------------------------------------------------------------------------------
// The default and cancel buttons of a window
// ------------------------------------------------------------------------------------------------

#ifndef __LP64__
// QUIRK: any control can be the default or cancel button, also one of another window; the call does not check it and
// gives noErr. Evidence: black-box observation on Mac OS X 10.14.4 (i386) (tier 2).
// Test: tests/src/carbon_window_buttons.c
static OSStatus setWindowButton(WindowRef window, ControlRef control, bool cancel)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;

	ControlRef root = _HIWindowGetRootControl(window);

	if (!root)
	{
		if (!control)
			return noErr;
		if (CreateRootControl(window, &root) != noErr)
			return paramErr;
	}
	if (control && !isControl(control))
		return paramErr;
	if (cancel)
		root->cancelButton = control;
	else if (root->defaultButton != control)
	{
		ControlRef old = root->defaultButton;

		root->defaultButton = control;
		if (IsWindowVisible(window))
		{
#ifndef __LP64__
			// the outline of the classic look is outside the button, which draws only itself
			if (isControl(old) && g_classicControlLook == kHIClassicControlLookClassic && !_HIDialogsClassicProgram())
			{
				if (_HIWindowIsCompositing(window))
					_HIWindowInvalidateRect(window, CGRectInset(windowFrame(old), -kDefaultOutlineOutset, -kDefaultOutlineOutset));
				else
					eraseControl(window, old, kDefaultOutlineOutset);
			}
#endif
			if (isControl(old))
				Draw1Control(old);
			if (control)
				Draw1Control(control);
		}
	}
	return noErr;
}

static OSStatus getWindowButton(WindowRef window, ControlRef* outControl, bool cancel)
{
	if (!outControl)
		return paramErr;
	*outControl = NULL;
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;

	ControlRef root = _HIWindowGetRootControl(window);

	if (root)
		*outControl = cancel ? root->cancelButton : root->defaultButton;
	return noErr;
}

OSStatus SetWindowDefaultButton(WindowRef inWindow, ControlRef inControl)
{
	return setWindowButton(inWindow, inControl, false);
}

OSStatus GetWindowDefaultButton(WindowRef inWindow, ControlRef* outControl)
{
	return getWindowButton(inWindow, outControl, false);
}

OSStatus SetWindowCancelButton(WindowRef inWindow, ControlRef inControl)
{
	return setWindowButton(inWindow, inControl, true);
}

OSStatus GetWindowCancelButton(WindowRef inWindow, ControlRef* outControl)
{
	return getWindowButton(inWindow, outControl, true);
}

static void clickButton(ControlRef button);

// Return and Enter click the default button, Escape and Command-period the cancel button, when the window's handlers
// did not take the key (the standard window handler calls this). The click shows the button pressed for a moment.
bool _HIControlsHandleButtonKey(WindowRef window, UInt32 modifiers, char character)
{
	ControlRef root = IsValidWindowPtr(window) ? _HIWindowGetRootControl(window) : NULL;

	if (!root)
		return false;

	bool commandOnly = (modifiers & (cmdKey | optionKey | controlKey)) == cmdKey;
	ControlRef button = NULL;

	if ((character == '\r' || character == 3) && !(modifiers & (cmdKey | optionKey | controlKey)))
		button = root->defaultButton;
	else if ((character == 27 && !(modifiers & (cmdKey | optionKey | controlKey))) || (character == '.' && commandOnly))
		button = root->cancelButton;
	if (!isControl(button) || !button->visible || !button->enabled)
		return false;
	clickButton(button);
	return true;
}
#endif

// ------------------------------------------------------------------------------------------------
// Embedding
// ------------------------------------------------------------------------------------------------

#ifndef __LP64__
OSStatus EmbedControl(ControlRef inControl, ControlRef inContainer)
{
	if (!isControl(inControl) || !isControl(inContainer))
		return paramErr;
	if (!canEmbed(inContainer))
		return errControlIsNotEmbedder;

	// The control stays where it is in the window: its frame is made relative to the container
	CGRect window = windowFrame(inControl);
	CGRect container = windowFrame(inContainer);
	OSStatus status = HIViewAddSubview(inContainer, inControl);

	if (status == noErr)
	{
		inControl->frame.origin.x = window.origin.x - container.origin.x + inContainer->boundsOrigin.x;
		inControl->frame.origin.y = window.origin.y - container.origin.y + inContainer->boundsOrigin.y;
	}
	return status;
}
#endif

// The view that holds the controls made in a window: the content view of a compositing window, the root otherwise
static ControlRef embeddingRoot(WindowRef window)
{
	ControlRef root = _HIWindowGetRootControl(window);

	if (!root)
		return NULL;
	for (ControlRef c = root->firstChild; c; c = c->next)
	{
		if (c->id.signature == kHIViewWindowContentID.signature && c->id.id == kHIViewWindowContentID.id)
			return c;
	}
	return root;
}

#ifndef __LP64__
// KillControls: disposes of every control that belongs to the window (Inside Macintosh: Macintosh Toolbox Essentials, Control
// Manager, "KillControls"). The window's controls are the ones in its embedding view and their descendants.
void KillControls(WindowRef theWindow)
{
	ControlRef container = IsValidWindowPtr(theWindow) ? embeddingRoot(theWindow) : NULL;

	while (container && container->lastChild)
		disposeOne(container->lastChild);
}
#endif

#ifndef __LP64__
OSStatus AutoEmbedControl(ControlRef inControl, WindowRef inWindow)
{
	if (!isControl(inControl))
		return paramErr;
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;

	ControlRef container = embeddingRoot(inWindow);

	if (!container)
		return errNoRootControl;

	// The innermost embedder that holds the control's rectangle
	CGRect target = windowFrame(inControl);

	for (bool again = true; again;)
	{
		again = false;
		for (ControlRef c = container->lastChild; c; c = c->prev)
		{
			if (c != inControl && canEmbed(c) && c->visible && CGRectContainsRect(windowFrame(c), target))
			{
				container = c;
				again = true;
				break;
			}
		}
	}
	return EmbedControl(inControl, container);
}
#endif

#ifndef __LP64__
OSStatus CountSubControls(ControlRef inControl, UInt16* outNumChildren)
{
	if (!isControl(inControl) || !outNumChildren)
		return paramErr;
	if (!canEmbed(inControl))
		return errControlIsNotEmbedder;

	UInt16 n = 0;

	for (ControlRef c = inControl->firstChild; c; c = c->next)
		n++;
	*outNumChildren = n;
	return noErr;
}
#endif

OSStatus GetIndexedSubControl(ControlRef inControl, UInt16 inIndex, ControlRef* outSubControl)
{
	if (!isControl(inControl) || !outSubControl)
		return paramErr;
	if (!canEmbed(inControl))
		return errControlIsNotEmbedder;

	// Index 1 is the control in front, as the order of GetIndexedSubControl is of the controls' list
	UInt16 i = 1;

	for (ControlRef c = inControl->lastChild; c; c = c->prev, i++)
	{
		if (i == inIndex)
		{
			*outSubControl = c;
			return noErr;
		}
	}
	// QUIRK: an index with no control is paramErr. Not documented. Evidence: black-box observation on macOS 10.14.4
	// i386 (tier 2). Test: test_quirk_indexed_subcontrol_out_of_range
	return paramErr;
}

OSStatus GetSuperControl(ControlRef inControl, ControlRef* outParent)
{
	if (!isControl(inControl) || !outParent)
		return paramErr;
	*outParent = inControl->parent;
	return inControl->parent ? noErr : errControlIsNotEmbedder;
}

// ------------------------------------------------------------------------------------------------
// Event targets and events
// ------------------------------------------------------------------------------------------------

EventTargetRef GetControlEventTarget(ControlRef inControl)
{
	return isControl(inControl) ? inControl->target : NULL;
}

// ------------------------------------------------------------------------------------------------
// Drawing
// ------------------------------------------------------------------------------------------------

static bool windowIsActive(ControlRef c)
{
	return !c->window || _HIWindowControlsActive(c->window);
}

// HiliteControl() with kControlInactivePart (255) makes a control inactive, with kControlDisabledPart (254) disabled
static bool hiliteInactive(ControlRef c)
{
	return c->hilite == kControlInactivePart;
}

static bool hiliteDisabled(ControlRef c)
{
	return c->hilite == kControlDisabledPart;
}

// Whether the controls of the window are drawn in the theme's monochrome form, which is the classic look: the classic launcher asked
// for it, or the window's port has a depth at which the theme does not draw in color (IsThemeInColor), the port of one bit of a 68k
// program of the classic launcher. Modern is not different from Automatic there: the pale grays of the modern controls are white at 1 bit.
static bool monochromeOf(ControlRef c)
{
#ifndef __LP64__
	enum { kDeviceIsColorAttribute = 0 };   // gdDevType, the attribute bit of a color device
	SInt16 depth = c->window ? _HIWindowPortDepth(c->window) : 0;
	GDHandle device = GetMainDevice();

	if (g_classicControlLook == kHIClassicControlLookClassic)
		return true;
	return depth > 0 && !IsThemeInColor(depth, device != NULL && TestDeviceAttribute(device, kDeviceIsColorAttribute));
#else
	return false;
#endif
}

// Whether the pixels of the window's port are indexes into a colour table
static bool hasIndexedColors(ControlRef c)
{
	SInt16 depth = c->window ? _HIWindowPortDepth(c->window) : 0;

	return depth > 0 && depth <= 8;
}

static ThemeDrawState drawStateOf(ControlRef c, bool pressed)
{
	bool active = c->activated && windowIsActive(c) && !hiliteInactive(c);

	if (!c->enabled || hiliteDisabled(c))
		return active ? kThemeStateUnavailable : kThemeStateUnavailableInactive;
	if (!active)
		return kThemeStateInactive;
	return pressed ? kThemeStatePressed : kThemeStateActive;
}

static CTFontRef copyFont(ControlRef c, CGFloat* sizeOut)
{
	CGFloat size = sizeFont(c->size);

	if (c->hasFontStyle && (c->fontStyle.flags & (1 << 1)) && c->fontStyle.size > 0)
		size = c->fontStyle.size;
	if (sizeOut)
		*sizeOut = size;

	CTFontRef font = CTFontCreateUIFontForLanguage(c->size == kControlSizeNormal ? kCTFontUIFontSystem : kCTFontUIFontSmallSystem, size, NULL);

	if (!font)
		font = CTFontCreateWithName(CFSTR("Helvetica"), size, NULL);
	return font;
}

// Draws the string in the rectangle of the flipped context. just: -1 left, 0 center, 1 right.
// A title in a level of gray (0 black, 1 white); crisp: without antialiasing (the monochrome form)
// How far outside the label rectangle the title of a push button is still drawn
static const CGFloat kPushButtonTitleCutOutset = 3;

#ifndef __LP64__
// A title in the system font of the Font Manager (family 0), as the classic control definitions draw it: a program or its launcher can
// have a system font of its own in its resources. It is drawn into a world of its own and goes through the context as a mask. False
// when the title is not in the characters of that font, or when the font is an outline font, which comes with gray edges.
static bool drawTitleInSystemFont(CGContextRef ctx, CFStringRef string, CGRect rect, int just, CGFloat level, CGRect cut)
{
	Str255 text;
	GWorldPtr world = NULL;
	CGrafPtr old;
	GDHandle device;
	FontInfo info;
	Rect box = { 0, 0, 1, 1 };
	bool drawn = false;

	if (!CFStringGetPascalString(string, text, sizeof(text), kCFStringEncodingMacRoman))
		return false;
	GetGWorld(&old, &device);
	if (NewGWorld(&world, 32, &box, NULL, NULL, 0) != noErr)
		return false;
	SetGWorld(world, NULL);
	TextFont(0);
	TextSize(0);
	TextFace(normal);
	GetFontInfo(&info);

	short width = StringWidth(text), height = info.ascent + info.descent;

	SetGWorld(old, device);
	DisposeGWorld(world);
	world = NULL;
	SetRect(&box, 0, 0, width, height);
	if (width > 0 && height > 0 && NewGWorld(&world, 32, &box, NULL, NULL, 0) == noErr)
	{
		PixMapHandle pixels = GetGWorldPixMap(world);

		SetGWorld(world, NULL);
		TextFont(0);
		TextSize(0);
		TextFace(normal);
		EraseRect(&box);
		MoveTo(0, info.ascent);
		DrawString(text);
		if (LockPixels(pixels))
		{
			const uint8_t* from = (const uint8_t*) GetPixBaseAddr(pixels);
			size_t row = GetPixRowBytes(pixels);
			CFMutableDataRef mask = CFDataCreateMutable(NULL, (CFIndex) width * height);

			bool bitmap = true;

			CFDataSetLength(mask, (CFIndex) width * height);
			for (short y = 0; y < height; y++)
				for (short x = 0; x < width; x++)
				{
					uint8_t gray = from[y * row + x * 4 + 1];   // black letters on white

					CFDataGetMutableBytePtr(mask)[y * width + x] = gray;
					bitmap = bitmap && (gray == 0 || gray == 255);
				}
			UnlockPixels(pixels);
			if (!bitmap)
			{
				CFRelease(mask);
				SetGWorld(old, device);
				DisposeGWorld(world);
				return false;
			}

			CGDataProviderRef provider = CGDataProviderCreateWithCFData(mask);
			CGImageRef image = CGImageMaskCreate(width, height, 8, 8, width, provider, NULL, false);
			CGFloat x = rect.origin.x, y = floor(rect.origin.y + (rect.size.height - height) / 2);

			if (just == 0)
				x += floor((rect.size.width - width) / 2);
			else if (just > 0)
				x += rect.size.width - width;
			CGContextSaveGState(ctx);
			CGContextClipToRect(ctx, cut);
			CGContextSetGrayFillColor(ctx, level, 1);
			CGContextSetInterpolationQuality(ctx, kCGInterpolationNone);
			CGContextTranslateCTM(ctx, floor(x), y + height);
			CGContextScaleCTM(ctx, 1, -1);
			CGContextDrawImage(ctx, CGRectMake(0, 0, width, height), image);
			CGContextRestoreGState(ctx);
			CGImageRelease(image);
			CGDataProviderRelease(provider);
			CFRelease(mask);
			drawn = true;
		}
	}
	SetGWorld(old, device);
	if (world)
		DisposeGWorld(world);
	return drawn;
}
#endif

static void drawStringCut(CGContextRef ctx, CFStringRef string, CGRect rect, int just, ControlRef c, CGFloat level, bool crisp, CGRect cut)
{
	if (!string || CFStringGetLength(string) == 0)
		return;
#ifndef __LP64__
	if (crisp && g_classicControlLook == kHIClassicControlLookClassic && !(c->hasFontStyle && c->fontStyle.flags) &&
		drawTitleInSystemFont(ctx, string, rect, just, level, cut))
		return;
#endif

	CTFontRef font = copyFont(c, NULL);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceGray();
	CGFloat comps[2] = { level, 1 };
	CGColorRef color = CGColorCreate(space, comps);
	CFStringRef keys[2] = { kCTFontAttributeName, kCTForegroundColorAttributeName };
	CFTypeRef values[2] = { font, color };
	CFDictionaryRef attrs = CFDictionaryCreate(NULL, (const void**) keys, (const void**) values, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFAttributedStringRef attributed = CFAttributedStringCreate(NULL, string, attrs);
	CTLineRef line = CTLineCreateWithAttributedString(attributed);
	CGFloat ascent, descent, leading;
	double width = CTLineGetTypographicBounds(line, &ascent, &descent, &leading);
	CGFloat x = rect.origin.x;

	if (just == 0)
		x += (rect.size.width - width) / 2;
	else if (just > 0)
		x += rect.size.width - width;

	CGFloat baseline = rect.origin.y + (rect.size.height + ascent - descent) / 2;

	CGContextSaveGState(ctx);
	CGContextClipToRect(ctx, cut);
	if (crisp)
		CGContextSetShouldAntialias(ctx, false);
	CGContextSetTextMatrix(ctx, CGAffineTransformMakeScale(1, -1));
	CGContextSetTextPosition(ctx, x, baseline);
	CTLineDraw(line, ctx);
	CGContextRestoreGState(ctx);
	CFRelease(line);
	CFRelease(attributed);
	CFRelease(attrs);
	CGColorRelease(color);
	CGColorSpaceRelease(space);
	CFRelease(font);
}

static void drawStringIn(CGContextRef ctx, CFStringRef string, CGRect rect, int just, ControlRef c, CGFloat level, bool crisp)
{
	drawStringCut(ctx, string, rect, just, c, level, crisp, rect);
}

static void drawString(CGContextRef ctx, CFStringRef string, CGRect rect, int just, ControlRef c, bool dim)
{
	drawStringIn(ctx, string, rect, just, c, dim ? 0.5 : 0, false);
}

#ifndef __LP64__
// A white box with its text wrapped to the width that the scroll bar at its right leaves (as 10.14 draws it).
// Without a context the lines are only counted. Returns how far the text can be scrolled.
static CGFloat drawScrollingText(ControlRef c, CGContextRef ctx, CGRect bounds)
{
	CGRect text = CGRectInset(bounds, 3, 3);
	text.size.width = MAX(0, text.size.width - 15);
	CGFloat y = text.origin.y - c->textOffset;
	CGFloat lineHeight = sizeFont(c->size) + 3;

	if (ctx)
	{
		CGContextSaveGState(ctx);
		CGContextSetGrayFillColor(ctx, 1, 1);
		CGContextFillRect(ctx, bounds);
		CGContextClipToRect(ctx, text);
	}

	CTFontRef font = copyFont(c, NULL);
	const void* key = kCTFontAttributeName;
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, &key, (const void**) &font, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFAttributedStringRef all = c->title ? CFAttributedStringCreate(NULL, c->title, attributes) : NULL;
	CTTypesetterRef typesetter = all ? CTTypesetterCreateWithAttributedString(all) : NULL;
	CFIndex length = typesetter ? CFStringGetLength(c->title) : 0;

	for (CFIndex start = 0; start < length; y += lineHeight)
	{
		CFIndex end = start;
		while (end < length && CFStringGetCharacterAtIndex(c->title, end) != '\r' &&
		       CFStringGetCharacterAtIndex(c->title, end) != '\n')
			end++;
		CFIndex count = end - start;
		if (count > 0)
		{
			CFIndex fits = CTTypesetterSuggestLineBreak(typesetter, start, text.size.width);
			if (fits > 0 && fits < count)
				count = fits;
		}
		if (ctx && y + lineHeight > CGRectGetMinY(text) && y < CGRectGetMaxY(text))
		{
			CFStringRef line = CFStringCreateWithSubstring(NULL, c->title, CFRangeMake(start, count));
			if (line)
			{
				drawString(ctx, line, CGRectMake(text.origin.x, y, text.size.width, lineHeight), -1, c, !c->enabled);
				CFRelease(line);
			}
		}
		start += count;
		if (start == end)
			start++; // the return
	}
	if (typesetter)
		CFRelease(typesetter);
	if (all)
		CFRelease(all);
	CFRelease(attributes);
	CFRelease(font);
	if (ctx)
		CGContextRestoreGState(ctx);
	return MAX(0, y + c->textOffset - CGRectGetMaxY(text));
}

// The scroll bar keeps to the right edge and spans the text's lines. (Not from the drawing: a change of the bar
// draws the window at once.)
static void layoutScrollingText(ControlRef c)
{
	if (!c->scrollBar)
		return;
	CGRect bounds = CGRectMake(c->boundsOrigin.x, c->boundsOrigin.y, c->frame.size.width, c->frame.size.height);
	HIRect bar = CGRectMake(CGRectGetMaxX(bounds) - 15, bounds.origin.y, 15, bounds.size.height);
	HIViewSetFrame(c->scrollBar, &bar);
	c->textHeight = drawScrollingText(c, NULL, bounds);
	SetControl32BitMaximum(c->scrollBar, ceil(c->textHeight));
}
#endif

static CGRect bevelGraphicRect(ControlRef c, CGRect area, CGFloat width, CGFloat height)
{
	CGFloat x = (area.size.width - width) / 2;
	CGFloat y = (area.size.height - height) / 2;

	switch (c->bevelGraphicAlign)
	{
		case kControlBevelButtonAlignSysDirection:
		case kControlBevelButtonAlignLeft:
		case kControlBevelButtonAlignTopLeft:
		case kControlBevelButtonAlignBottomLeft:
			x = 0;
			break;
		case kControlBevelButtonAlignRight:
		case kControlBevelButtonAlignTopRight:
		case kControlBevelButtonAlignBottomRight:
			x = area.size.width - width;
			break;
	}
	switch (c->bevelGraphicAlign)
	{
		case kControlBevelButtonAlignTop:
		case kControlBevelButtonAlignTopLeft:
		case kControlBevelButtonAlignTopRight:
			y = 0;
			break;
		case kControlBevelButtonAlignBottom:
		case kControlBevelButtonAlignBottomLeft:
		case kControlBevelButtonAlignBottomRight:
			y = area.size.height - height;
			break;
	}
	return CGRectMake(area.origin.x + x + c->bevelGraphicOffset.h, area.origin.y + y + c->bevelGraphicOffset.v, width, height);
}

static CGRect localRect(ControlRef c)
{
	return CGRectMake(c->boundsOrigin.x, c->boundsOrigin.y, c->frame.size.width, c->frame.size.height);
}

static void drawBackgroundOf(ControlRef c, CGContextRef ctx, CGRect rect)
{
	CGColorRef color = c->window ? _HIWindowCopyBackgroundColor(c->window) : NULL;

	if (color)
	{
		CGContextSetFillColorWithColor(ctx, color);
		CGContextFillRect(ctx, rect);
		CGColorRelease(color);
	}
}

static bool bevelHasMenu(ControlRef c)
{
	return c->cls == kClassBevelButton && c->menu != NULL;
}

#ifndef __LP64__
// QuickDraw pictures: the 'PICT' resource GetPicture() reads and DrawPicture() plays into the current port
void GetPort(GrafPtr* port);
void SetPort(GrafPtr port);
RgnHandle NewRgn(void);
void DisposeRgn(RgnHandle region);
void ClipRect(const Rect* rect);
void GetClip(RgnHandle region);
void SetClip(RgnHandle region);

// The picture of a bevel button (a resource, or a handle the application keeps), drawn at its own size in the middle
// of the button, into the window's port
static void drawBevelPictureOf(ControlRef c, CGRect rect, Handle picture)
{
	if (!picture || !*picture || _RecordGetMMHandleSize(picture) < 10)
		return;

	// The picture's frame follows its size field: top, left, bottom and right, big endian
	const SInt16* frame = (const SInt16*) ((const char*) *picture + 2);
	int height = (int) (SInt16) CFSwapInt16BigToHost(frame[2]) - (int) (SInt16) CFSwapInt16BigToHost(frame[0]);
	int width = (int) (SInt16) CFSwapInt16BigToHost(frame[3]) - (int) (SInt16) CFSwapInt16BigToHost(frame[1]);
	CGRect where = windowFrame(c);
	Rect dst;
	GrafPtr saved = NULL, port = (GrafPtr) GetWindowPort(c->window);

	if (width <= 0 || height <= 0 || !port)
		return;
	rectToQD(bevelGraphicRect(c, CGRectOffset(rect, where.origin.x, where.origin.y), width, height), &dst);
	GetPort(&saved);
	SetPort(port);

	// A picture does not draw outside the button
	RgnHandle clip = NewRgn();
	Rect bounds;

	GetClip(clip);
	bounds.left = (SInt16) where.origin.x;
	bounds.top = (SInt16) where.origin.y;
	bounds.right = (SInt16) (where.origin.x + where.size.width);
	bounds.bottom = (SInt16) (where.origin.y + where.size.height);
	ClipRect(&bounds);
	DrawPicture((PicHandle) picture, &dst);
	SetClip(clip);
	DisposeRgn(clip);
	SetPort(saved);
}

static void drawBevelPicture(ControlRef c, CGRect rect)
{
	if (c->content.contentType != kControlContentPictRes)
	{
		drawBevelPictureOf(c, rect, c->content.u.picture);
		return;
	}

	// a classic program that keeps its resources packed has the picture unpacked (_HISetClassicResourceLoader)
	Handle checked = _HINewClassicResourceHandle('PICT', c->content.u.resID);

	drawBevelPictureOf(c, rect, checked ? checked : (Handle) GetPicture(c->content.u.resID));
	if (checked)
		DisposeHandle(checked);
}
#endif

#ifndef __LP64__
// The icon content of a bevel button (an icon suite, a color icon or an ICON, from a resource or a handle the application keeps),
// plotted in the middle of the button, into the window port, at its own size (a larger icon is cut off at the button: the
// button does not scale it, which kControlBevelButtonScaleIconTag asks for). A disabled button shows the disabled form of the
// icon, a pressed one the selected form.
static void plotBevelIcon(ControlRef c, const Rect* area, SInt16 transform)
{
	CIconHandle color = NULL;
	Handle plain = NULL;
	int width = 32, height = 32;
	Rect dst;

	switch (c->content.contentType)
	{
		case kControlContentCIconRes:
			color = GetCIcon(c->content.u.resID);
			break;
		case kControlContentCIconHandle:
			color = (CIconHandle) c->content.u.cIconHandle;
			break;
		case kControlContentICONRes:
			plain = GetIcon(c->content.u.resID);
			if (!plain)
				return;
			break;
		default:
			break;
	}
	if ((c->content.contentType == kControlContentCIconRes || c->content.contentType == kControlContentCIconHandle) && (!color || !*color))
		return;
	if (color)
	{
		width = (*color)->iconPMap.bounds.right - (*color)->iconPMap.bounds.left;
		height = (*color)->iconPMap.bounds.bottom - (*color)->iconPMap.bounds.top;
	}
	// an IconRef has every size: it is scaled into a smaller place
	if (c->content.contentType == kControlContentIconRef)
		width = height = MIN(width, MIN(area->right - area->left, area->bottom - area->top));
	rectToQD(bevelGraphicRect(c, rectFromQD(area), width, height), &dst);
	switch (c->content.contentType)
	{
		case kControlContentIconSuiteRes:
			PlotIconID(&dst, kAlignAbsoluteCenter, transform, c->content.u.resID);
			break;
		case kControlContentIconSuiteHandle:
			PlotIconSuite(&dst, kAlignAbsoluteCenter, transform, c->content.u.iconSuite);
			break;
		case kControlContentCIconRes:
		case kControlContentCIconHandle:
			PlotCIconHandle(&dst, kAlignAbsoluteCenter, transform, color);
			break;
		case kControlContentICONRes:
			PlotIcon(&dst, plain);
			break;
		case kControlContentIconRef:
			PlotIconRef(&dst, kAlignAbsoluteCenter, transform, kIconServicesNormalUsageFlag, c->content.u.iconRef);
			break;
		default:
			break;
	}
	if (c->content.contentType == kControlContentCIconRes)
		DisposeCIcon(color);
}

static void drawBevelIcon(ControlRef c, CGRect rect, bool dim, bool pressed)
{
	GrafPtr port = (GrafPtr) GetWindowPort(c->window), saved = NULL;
	CGRect where = windowFrame(c);
	CGRect inner = CGRectOffset(rect, where.origin.x, where.origin.y);
	Rect area, bounds;
	IconTransformType transform = c->bevelTransform;

	if (dim)
		transform = (transform & ~3) | kTransformDisabled;
	if (pressed)
		transform |= kTransformSelected;
	if (!port || inner.size.width < 1 || inner.size.height < 1)
		return;
	area.left = (SInt16) inner.origin.x;
	area.top = (SInt16) inner.origin.y;
	area.right = (SInt16) (inner.origin.x + inner.size.width);
	area.bottom = (SInt16) (inner.origin.y + inner.size.height);
	GetPort(&saved);
	SetPort(port);

	// an icon does not draw outside the inside of the button
	RgnHandle clip = NewRgn();

	GetClip(clip);
	bounds = area;
	ClipRect(&bounds);
	plotBevelIcon(c, &area, transform);
	SetClip(clip);
	DisposeRgn(clip);
	SetPort(saved);
}

// The small icon of a tab (the icon suite resources of that number), plotted into the window port
static void drawTabIcon(ControlRef c, CGRect rect, SInt16 resID, bool dim)
{
	if (!c->window)
		return;

	GrafPtr port = (GrafPtr) GetWindowPort(c->window), saved = NULL;
	CGRect where = windowFrame(c);
	Rect area;

	if (!port)
		return;
	area.left = (SInt16) (rect.origin.x + where.origin.x);
	area.top = (SInt16) (rect.origin.y + where.origin.y);
	area.right = (SInt16) (area.left + rect.size.width);
	area.bottom = (SInt16) (area.top + rect.size.height);
	GetPort(&saved);
	SetPort(port);
	PlotIconID(&area, kAlignAbsoluteCenter, dim ? kTransformDisabled : kTransformNone, resID);
	SetPort(saved);
}
#endif

static void drawBevelContent(ControlRef c, CGContextRef ctx, CGRect rect, bool dim)
{
	CGRect text = rect;
	int align = 0;

	if (c->bevelTextAlign == kControlBevelButtonAlignTextFlushLeft || c->bevelTextAlign == kControlBevelButtonAlignTextSysDirection)
		align = -1;
	else if (c->bevelTextAlign == kControlBevelButtonAlignTextFlushRight)
		align = 1;
	if (c->title && c->content.contentType != kControlNoContent)
	{
		// GUESS: divide the label area in half for explicit side-by-side placement.
		// The graphic keeps its own size and both parts remain clipped to the control.
		switch (c->bevelTextPlace)
		{
			case kControlBevelButtonPlaceSysDirection:
			case kControlBevelButtonPlaceToRightOfGraphic:
				CGRectDivide(rect, &rect, &text, rect.size.width / 2, CGRectMinXEdge);
				break;
			case kControlBevelButtonPlaceToLeftOfGraphic:
				CGRectDivide(rect, &rect, &text, rect.size.width / 2, CGRectMaxXEdge);
				break;
			case kControlBevelButtonPlaceBelowGraphic:
				CGRectDivide(rect, &rect, &text, rect.size.height / 2, CGRectMinYEdge);
				break;
			case kControlBevelButtonPlaceAboveGraphic:
				CGRectDivide(rect, &rect, &text, rect.size.height / 2, CGRectMaxYEdge);
				break;
		}
	}
	if (c->content.contentType == kControlContentCGImageRef && c->content.u.imageRef)
	{
		CGImageRef image = c->content.u.imageRef;
		CGFloat w = CGImageGetWidth(image), h = CGImageGetHeight(image);
		CGRect to = bevelGraphicRect(c, rect, w, h);

		CGContextSaveGState(ctx);
		CGContextTranslateCTM(ctx, 0, to.origin.y * 2 + h);
		CGContextScaleCTM(ctx, 1, -1);
		CGContextDrawImage(ctx, to, image);
		CGContextRestoreGState(ctx);
	}
#ifndef __LP64__
	else if (c->window && (c->content.contentType == kControlContentPictRes || c->content.contentType == kControlContentPictHandle))
		drawBevelPicture(c, rect);
	else if (c->window && (c->content.contentType == kControlContentIconSuiteRes || c->content.contentType == kControlContentIconSuiteHandle ||
		c->content.contentType == kControlContentCIconRes || c->content.contentType == kControlContentCIconHandle ||
		c->content.contentType == kControlContentICONRes || c->content.contentType == kControlContentIconRef))
		drawBevelIcon(c, rect, dim, c->hilite != 0 && c->hilite != kControlInactivePart && c->hilite != kControlDisabledPart);
#endif
	if (c->title)
		drawString(ctx, c->title, CGRectOffset(text, c->bevelTextOffset, 0), align, c, dim);
}

#ifndef __LP64__
extern Boolean _QDIsClassicEnvironment(void);
#endif

// Where the title of a classic program's push button may be drawn: the whole of the control's rectangle, which is what bounds a
// control's drawing (Inside Macintosh: Macintosh Toolbox Essentials, Control Manager). Such a program's buttons are sized for the
// 12-point system font of the classic system, and the title of ours is wider, so the theme's narrower label rectangle would cut it.
static bool classicTitleCut(ControlRef c, CGRect* cut)
{
#ifndef __LP64__
	if (c->cls == kClassPushButton && _QDIsClassicEnvironment())
	{
		*cut = localRect(c);
		return true;
	}
#endif
	return false;
}

// The bold outline of the default button: a round-cornered frame with a pen of 3 pixels whose outer edge is 4 pixels outside the button,
// its corner diameter half the frame's height and 2 ("Macintosh Toolbox Essentials", "Using an Application-Defined Item to Draw the Bold
// Outline for a Default Button")
static void drawDefaultOutline(CGContextRef ctx, CGRect button)
{
	CGRect frame = CGRectInset(button, -kDefaultOutlineOutset, -kDefaultOutlineOutset);
	CGFloat radius = (floor(frame.size.height / 2) + 2) / 2;
	CGPathRef path = CGPathCreateWithRoundedRect(CGRectInset(frame, 1.5, 1.5), radius - 1.5, radius - 1.5, NULL);

	CGContextSaveGState(ctx);
	CGContextSetShouldAntialias(ctx, false);
	CGContextSetRGBStrokeColor(ctx, 0, 0, 0, 1);
	CGContextSetLineWidth(ctx, 3);
	CGContextAddPath(ctx, path);
	CGContextStrokePath(ctx);
	CGContextRestoreGState(ctx);
	CGPathRelease(path);
}

static void drawButtonLike(ControlRef c, CGContextRef ctx)
{
	CGRect bounds = localRect(c);
	bool pressed = c->hilite != 0 && c->hilite != kControlInactivePart && c->hilite != kControlDisabledPart;
	HIThemeButtonDrawInfo info;
	HIRect label = bounds;
	bool dim = !c->enabled;
	// A pop-up control with a title and a title width draws the title as a label at the left (Macintosh Toolbox Essentials, pop-up
	// menu control; Control Manager, CreatePopupButtonControl) and the box, in the rest of the width, shows the current item
	HIRect titleRect = CGRectZero;
	bool titled = c->cls == kClassPopupButton && c->menu && c->title && CFStringGetLength(c->title) > 0 && c->popupTitleWidth > 0;
	int titleJust = c->popupTitleJust == 1 ? 0 : (c->popupTitleJust == -1 ? 1 : -1);
	// A pop-up control without a label (an empty title, or a title width of 0 that leaves the title no room) shows the current item in its
	// box like any other: the title is not the item's text
	bool popupShowsItem = c->cls == kClassPopupButton && c->menu && !titled;

	if (titled)
	{
		CGFloat width = c->popupTitleWidth < bounds.size.width ? c->popupTitleWidth : bounds.size.width;

		titleRect = CGRectMake(bounds.origin.x, bounds.origin.y, width, bounds.size.height);
		bounds.origin.x += width;
		bounds.size.width -= width;
		label = bounds;
	}

	memset(&info, 0, sizeof(info));
	info.version = 0;
	info.state = drawStateOf(c, pressed);
	info.value = c->value == 0 ? kThemeButtonOff : (c->value == 2 && (c->cls == kClassCheckBox || c->cls == kClassRadioButton) ? kThemeButtonMixed : kThemeButtonOn);
	info.adornment = kThemeAdornmentNone;

	switch (c->cls)
	{
		case kClassPushButton:
		{
			ControlRef root = c->window ? _HIWindowGetRootControl(c->window) : NULL;

			info.kind = c->size == kControlSizeSmall ? kThemePushButtonSmall : kThemePushButton;
#ifndef __LP64__
			// The window's default button has the default look in a program that is not a classic one (which outlines it)
			if (root && root->defaultButton == c && !_HIDialogsClassicProgram())
				info.adornment = kThemeAdornmentDefault;
#endif
			break;
		}
		case kClassCheckBox:
			info.kind = kThemeCheckBox;
			break;
		case kClassRadioButton:
			info.kind = kThemeRadioButton;
			break;
		case kClassDisclosureTriangle:
			info.kind = kThemeDisclosureTriangle;
			info.value = c->value ? kThemeDisclosureDown : (c->leftFacing ? kThemeDisclosureLeft : kThemeDisclosureRight);
			break;
		case kClassPopupButton:
			info.kind = kThemePopupButton;
			break;
		default:
			if (c->rounded)
				info.kind = kThemeRoundedBevelButton;
			else if (c->bevelThickness == 1 || bounds.size.height <= 16)
				info.kind = kThemeBevelButtonSmall;
			else if (c->bevelThickness == 3)
				info.kind = kThemeBevelButtonLarge;
			else
				info.kind = kThemeBevelButton;
			// A bevel button is on while its value is, when it toggles or sticks; with a menu the value is the menu's
			if (!(c->behavior & (kControlBehaviorToggles | kControlBehaviorSticky)) || c->menu)
				info.value = kThemeButtonOff;
			break;
	}
	if (c->cls == kClassBevelButton && (c->behavior & (kControlBehaviorToggles | kControlBehaviorSticky)) && c->value && info.state == kThemeStateActive)
		info.state = kThemeStatePressed;
	if (c->cls == kClassPopupButton || c->cls == kClassBevelButton)
	{
		if (c->cls == kClassPopupButton)
			info.adornment = kThemeAdornmentNone;
	}
	if (monochromeOf(c) && _HIThemeDrawMonochromeButton(&bounds, &info, ctx, &label) == noErr)
	{
		// The title in black (white in a pressed push button), dimmed with the whole control when it is inactive or disabled
		CFStringRef title = titled || popupShowsItem ? NULL : c->title, text = NULL;

		if (titled)
			drawStringIn(ctx, c->title, titleRect, titleJust, c, 0, true);
		if (c->cls == kClassPopupButton && !title && c->menu && c->value > 0 && c->value <= (SInt32) CountMenuItems(c->menu))
		{
			CopyMenuItemTextAsCFString(c->menu, (MenuItemIndex) c->value, &text);
			title = text;
		}
		CGRect cut = label;

		classicTitleCut(c, &cut);
		drawStringCut(ctx, title, label, c->cls == kClassPushButton ? 0 : -1, c, c->cls == kClassPushButton && pressed ? 1 : 0, true, cut);
		if (text)
			CFRelease(text);
		CGFloat outset = outlineOutset(c);
		if (outset > 0)
			drawDefaultOutline(ctx, localRect(c));
		if (!c->enabled || hiliteInactive(c) || hiliteDisabled(c))
		{
			CGRect whole = CGRectInset(localRect(c), -outset, -outset);

			_HIThemeDimMonochrome(ctx, &whole);
		}
		return;
	}
	HIThemeDrawButton(&bounds, &info, ctx, kHIThemeOrientationNormal, &label);

	if (c->cls == kClassDisclosureTriangle)
	{
		if (c->drawTitle)
			drawString(ctx, c->title, label, -1, c, dim);
		return;
	}
#ifndef __LP64__
	if (c->cls == kClassPushButton && c->kindOverride == kControlKindPushIconButton)
	{
		CGFloat side = MIN(16, CGRectGetHeight(label));
		CGRect icon = CGRectMake(c->iconAlignment == kControlPushButtonIconOnLeft ? CGRectGetMinX(label) :
			CGRectGetMaxX(label) - side, CGRectGetMidY(label) - side / 2, side, side);
		drawBevelIcon(c, icon, dim, pressed);
		if (c->iconAlignment == kControlPushButtonIconOnLeft)
			label.origin.x += side + 3;
		label.size.width -= side + 3;
	}
#endif
	if (c->cls == kClassCheckBox || c->cls == kClassRadioButton || c->cls == kClassPushButton || c->cls == kClassPopupButton)
	{
		CFStringRef title = titled || popupShowsItem ? NULL : c->title;

		if (titled)
			drawString(ctx, c->title, titleRect, titleJust, c, dim);

		if (c->cls == kClassPopupButton && c->menu)
		{
			// The title of a pop-up button is its current item
			if (!title && c->value > 0 && c->value <= (SInt32) CountMenuItems(c->menu))
			{
				CFStringRef text = NULL;

				CopyMenuItemTextAsCFString(c->menu, (MenuItemIndex) c->value, &text);
				drawString(ctx, text, label, c->cls == kClassPopupButton ? -1 : 0, c, dim);
				if (text)
					CFRelease(text);
				return;
			}
		}
		if (c->cls == kClassPushButton)
		{
			// QUIRK: the title of a push button is centred in the label rectangle of the theme but cut 3 points outside it on each side, so that
			// "Cancel" shows whole in the 60 point button of a dialog item list, whose label rectangle is 36 points wide. Not documented.
			// Evidence: black-box observation on macOS 26.7.3 (tier 2): a 20 point high button of any width with a title too long for it shows
			// ink from 9 points inside its left edge to 10 inside its right edge, where HIThemeGetButtonContentBounds gives 12 and 12 (14 and
			// 11/12 at a height of 21 and 22). Test: test_quirk_push_button_title_cut_outset (tests/src/hitoolbox_push_button_title.c)
			// white on the blue of an active or pressed default button, as in AppKit
			bool white = info.adornment == kThemeAdornmentDefault && (info.state == kThemeStateActive || info.state == kThemeStatePressed);

			CGRect cut = CGRectInset(label, -kPushButtonTitleCutOutset, 0);

			classicTitleCut(c, &cut);
			drawStringCut(ctx, title, label, 0, c, white ? 1 : (dim ? 0.5 : 0), false, cut);
		}
		else
			drawString(ctx, title, label, (c->cls == kClassCheckBox || c->cls == kClassRadioButton) ? -1 : (c->cls == kClassPopupButton ? -1 : 0), c, dim);
	}
	else
	{
		drawBevelContent(c, ctx, CGRectInset(bounds, 3, 2), dim);
		if (bevelHasMenu(c))
		{
			HIThemePopupArrowDrawInfo arrow = { 0, info.state, kThemeArrowDown, kThemeArrow5pt };
			HIRect arrowRect;

			if (c->menuPlacement == kControlBevelButtonMenuOnRight)
				arrowRect = CGRectMake(bounds.origin.x + bounds.size.width - 12, bounds.origin.y + (bounds.size.height - 6) / 2, 8, 6);
			else
				arrowRect = CGRectMake(bounds.origin.x + (bounds.size.width - 8) / 2, bounds.origin.y + bounds.size.height - 8, 8, 6);
			if (c->menuPlacement == kControlBevelButtonMenuOnRight)
				arrow.orientation = kThemeArrowRight;
			HIThemeDrawPopupArrow(&arrowRect, &arrow, ctx, kHIThemeOrientationNormal);
		}
	}
}

static void trackInfoOf(ControlRef c, HIThemeTrackDrawInfo* info)
{
	CGRect bounds = localRect(c);
	bool horizontal = c->cls == kClassScrollBar ? bounds.size.width >= bounds.size.height : c->horizontal;

	memset(info, 0, sizeof(*info));
	info->version = 0;
	info->bounds = CGRectMake(0, 0, bounds.size.width, bounds.size.height);
	info->min = c->min;
	info->max = c->max;
	info->value = c->value;
	info->attributes = (horizontal ? kThemeTrackHorizontal : 0) | kThemeTrackShowThumb;
	bool active = c->activated && windowIsActive(c) && !hiliteInactive(c);
	bool mono = c->cls == kClassScrollBar && monochromeOf(c);

	if (!c->enabled || hiliteDisabled(c))
		info->enableState = kThemeTrackDisabled;
	else if (!active)
		info->enableState = kThemeTrackInactive;
	else if (c->cls == kClassScrollBar && c->max <= c->min)
		info->enableState = kThemeTrackNothingToScroll;
	else
		info->enableState = kThemeTrackActive;

	if (c->cls == kClassScrollBar)
	{
		CGFloat thickness = horizontal ? bounds.size.height : bounds.size.width;

		info->kind = thickness <= 12 ? kThemeScrollBarSmall : kThemeScrollBarMedium;
		// The arrows of a scroll bar are hidden unless the control asks for them (kControlScrollBarShowsArrowsTag); the
		// scroll bar of the monochrome form always has them, as the Control Manager's scroll bars had before that tag
		if (mono)
			info->kind = kHIThemeMonochromeScrollBar;
		else if (!c->showsArrows)
			info->attributes |= kThemeTrackNoScrollBarArrows;
		if (!mono && hasIndexedColors(c))
			info->attributes |= kHIThemeTrackIndexedColors;
		info->trackInfo.scrollbar.viewsize = c->viewSize;
		switch (c->hilite)
		{
			case kControlUpButtonPart: info->trackInfo.scrollbar.pressState = kThemeLeftOutsideArrowPressed; break;
			case kControlDownButtonPart: info->trackInfo.scrollbar.pressState = kThemeRightOutsideArrowPressed; break;
			case kControlPageUpPart: info->trackInfo.scrollbar.pressState = kThemeLeftTrackPressed; break;
			case kControlPageDownPart: info->trackInfo.scrollbar.pressState = kThemeRightTrackPressed; break;
			case kControlIndicatorPart: info->trackInfo.scrollbar.pressState = kThemeThumbPressed; break;
			default: break;
		}
	}
	else if (c->cls == kClassSlider)
	{
		CGFloat thickness = horizontal ? bounds.size.height : bounds.size.width;

		info->kind = thickness <= 16 ? kThemeSliderSmall : kThemeSliderMedium;
		info->trackInfo.slider.thumbDir = c->ticks ? kThemeThumbDownward : kThemeThumbPlain;
		if (c->hilite == kControlIndicatorPart)
			info->trackInfo.slider.pressState = kThemeThumbPressed;
	}
	else
	{
		info->kind = c->cls == kClassRelevanceBar ? kThemeRelevanceBar :
			(bounds.size.height <= 10 ? kThemeProgressBarMini : kThemeProgressBarMedium);
		if (c->indeterminate)
			info->kind = kThemeIndeterminateBarMedium;
	}
}

#ifndef __LP64__
// ------------------------------------------------------------------------------------------------
// Tabs, arrows, placards, headers, clocks, wells, round buttons and list boxes: drawing and hit testing
// ------------------------------------------------------------------------------------------------

static CGFloat textWidth(ControlRef c, CFStringRef string)
{
	if (!string || CFStringGetLength(string) == 0)
		return 0;

	CTFontRef font = copyFont(c, NULL);
	const void* keys[] = { kCTFontAttributeName };
	const void* values[] = { font };
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, keys, values, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFAttributedStringRef attributed = CFAttributedStringCreate(NULL, string, attributes);
	CTLineRef line = CTLineCreateWithAttributedString(attributed);
	CGFloat width = CTLineGetTypographicBounds(line, NULL, NULL, NULL);

	CFRelease(line);
	CFRelease(attributed);
	CFRelease(attributes);
	CFRelease(font);
	return ceil(width);
}

static CGFloat tabThickness(ControlRef c)
{
	return c->size == kControlSizeSmall ? 18 : 22;
}

// The side of a tab's icon and the space between the icon and the name
static const CGFloat kTabIcon = 16, kTabIconGap = 4;

static CGFloat tabIconLength(ControlRef c, SInt32 index)
{
#ifndef __LP64__
	if (c->tabs[index].iconSuiteID)
		return kTabIcon + (textWidth(c, c->tabs[index].name) > 0 ? kTabIconGap : 0);
#endif
	return 0;
}

static CGFloat tabLength(ControlRef c, SInt32 index)
{
	CGFloat length = textWidth(c, c->tabs[index].name) + tabIconLength(c, index) + 24;

	return length < 40 ? 40 : length;
}

// The rectangle of a tab (index from 0) in the control: the tabs are centred along their side of the pane
static CGRect tabRect(ControlRef c, SInt32 index)
{
	CGRect bounds = localRect(c);
	CGFloat thickness = tabThickness(c), total = 0, before = 0;
	bool vertical = c->tabDirection == kThemeTabEast || c->tabDirection == kThemeTabWest;

	for (SInt32 i = 0; i < c->tabCount; i++)
	{
		if (i < index)
			before += tabLength(c, i);
		total += tabLength(c, i);
	}

	CGFloat room = vertical ? bounds.size.height : bounds.size.width;
	CGFloat start = (total < room ? floor((room - total) / 2) : 0) + before;
	CGFloat length = tabLength(c, index);

	switch (c->tabDirection)
	{
		case kThemeTabSouth:
			return CGRectMake(bounds.origin.x + start, bounds.origin.y + bounds.size.height - thickness, length, thickness);
		case kThemeTabEast:
			return CGRectMake(bounds.origin.x + bounds.size.width - thickness, bounds.origin.y + start, thickness, length);
		case kThemeTabWest:
			return CGRectMake(bounds.origin.x, bounds.origin.y + start, thickness, length);
		default:
			return CGRectMake(bounds.origin.x + start, bounds.origin.y, length, thickness);
	}
}

static CGRect tabPaneRect(ControlRef c)
{
	CGRect r = localRect(c);
	CGFloat cut = tabThickness(c) - 1;

	switch (c->tabDirection)
	{
		case kThemeTabSouth:
			r.size.height -= cut;
			break;
		case kThemeTabEast:
			r.size.width -= cut;
			break;
		case kThemeTabWest:
			r.origin.x += cut;
			r.size.width -= cut;
			break;
		default:
			r.origin.y += cut;
			r.size.height -= cut;
			break;
	}
	return r;
}

// The part code of a tab is its number; a disabled tab and the pane are no part
static ControlPartCode tabPartAt(ControlRef c, CGPoint local)
{
	for (SInt32 i = 0; i < c->tabCount; i++)
	{
		if (CGRectContainsPoint(tabRect(c, i), local))
			return c->tabs[i].enabled ? (ControlPartCode) (i + 1) : kControlNoPart;
	}
	return kControlNoPart;
}

static void drawTabs(ControlRef c, CGContextRef ctx)
{
	CGRect pane = tabPaneRect(c);
	HIThemeTabPaneDrawInfo paneInfo = { 1, drawStateOf(c, false), c->tabDirection,
		c->size == kControlSizeSmall ? kHIThemeTabSizeSmall : kHIThemeTabSizeNormal, kHIThemeTabKindNormal, kHIThemeTabPaneAdornmentNormal };

	HIThemeDrawTabPane(&pane, &paneInfo, ctx, kHIThemeOrientationNormal);
	for (SInt32 i = 0; i < c->tabCount; i++)
	{
		CGRect r = tabRect(c, i);
		HIThemeTabDrawInfo info;
		bool front = c->value == i + 1;
		bool active = c->activated && windowIsActive(c) && !hiliteInactive(c);
		bool usable = c->enabled && !hiliteDisabled(c) && c->tabs[i].enabled;

		memset(&info, 0, sizeof(info));
		info.version = 1;
		info.direction = c->tabDirection;
		info.size = paneInfo.size;
		info.position = c->tabCount == 1 ? kHIThemeTabPositionOnly :
			(i == 0 ? kHIThemeTabPositionFirst : (i == c->tabCount - 1 ? kHIThemeTabPositionLast : kHIThemeTabPositionMiddle));
		if (front)
			info.style = !usable ? kThemeTabFrontUnavailable : (active ? kThemeTabFront : kThemeTabFrontInactive);
		else
			info.style = !usable ? kThemeTabNonFrontUnavailable :
				(!active ? kThemeTabNonFrontInactive : (c->hilite == i + 1 ? kThemeTabNonFrontPressed : kThemeTabNonFront));
		HIThemeDrawTab(&r, &info, ctx, kHIThemeOrientationNormal, NULL);

		CGRect label = r;
		CGFloat icon = tabIconLength(c, i);

		if (icon > 0)
		{
			// The icon and the name are centered together: on a side tab the icon comes first in reading direction
			bool side = c->tabDirection == kThemeTabEast || c->tabDirection == kThemeTabWest;
			CGFloat along = side ? r.size.height : r.size.width;
			CGFloat start = floor((along - icon - textWidth(c, c->tabs[i].name)) / 2);
			CGRect where = CGRectMake(r.origin.x + start, floor(CGRectGetMidY(r) - kTabIcon / 2), kTabIcon, kTabIcon);

			if (start < 0)
				start = 0;
			if (side)
			{
				where.origin.x = floor(CGRectGetMidX(r) - kTabIcon / 2);
				where.origin.y = c->tabDirection == kThemeTabWest ? CGRectGetMaxY(r) - start - kTabIcon : r.origin.y + start;
				label.size.height -= icon;
				if (c->tabDirection == kThemeTabEast)
					label.origin.y += icon;
			}
			else
			{
				where.origin.x = r.origin.x + start;
				label.origin.x += icon;
				label.size.width -= icon;
			}
#ifndef __LP64__
			drawTabIcon(c, where, c->tabs[i].iconSuiteID, !usable);
#endif
		}

		if (c->tabDirection == kThemeTabEast || c->tabDirection == kThemeTabWest)
		{
			CGContextSaveGState(ctx);
			CGContextTranslateCTM(ctx, CGRectGetMidX(label), CGRectGetMidY(label));
			CGContextRotateCTM(ctx, c->tabDirection == kThemeTabWest ? -M_PI_2 : M_PI_2);
			drawString(ctx, c->tabs[i].name, CGRectMake(-label.size.height / 2, -label.size.width / 2, label.size.height, label.size.width), 0, c, !usable);
			CGContextRestoreGState(ctx);
		}
		else
			drawString(ctx, c->tabs[i].name, label, 0, c, !usable);
	}
}

static void fillTriangle(CGContextRef ctx, CGRect r, bool up, CGFloat level)
{
	CGFloat x = CGRectGetMidX(r), y = CGRectGetMidY(r);
	CGFloat w = floor(r.size.width / 2) - 2, h = w * 0.8;

	if (w < 2)
		w = 2, h = 2;
	CGContextSetRGBFillColor(ctx, level, level, level, 1);
	CGContextBeginPath(ctx);
	CGContextMoveToPoint(ctx, x, y + (up ? -h / 2 : h / 2));
	CGContextAddLineToPoint(ctx, x - w, y + (up ? h / 2 : -h / 2));
	CGContextAddLineToPoint(ctx, x + w, y + (up ? h / 2 : -h / 2));
	CGContextClosePath(ctx);
	CGContextFillPath(ctx);
}

static void drawLittleArrows(ControlRef c, CGContextRef ctx)
{
	CGRect bounds = localRect(c);
	CGRect halves[2];
	const ControlPartCode parts[2] = { kControlUpButtonPart, kControlDownButtonPart };
	bool usable = c->enabled && !hiliteDisabled(c);

	CGRectDivide(bounds, &halves[0], &halves[1], floor(bounds.size.height / 2), CGRectMinYEdge);
	drawBackgroundOf(c, ctx, bounds);
	for (int i = 0; i < 2; i++)
	{
		CGFloat fill = c->hilite == parts[i] ? 0.75 : 0.95;

		CGContextSetRGBFillColor(ctx, fill, fill, fill, 1);
		CGContextFillRect(ctx, halves[i]);
		CGContextSetRGBStrokeColor(ctx, 0.55, 0.55, 0.55, 1);
		CGContextStrokeRect(ctx, CGRectInset(halves[i], 0.5, 0.5));
		fillTriangle(ctx, halves[i], i == 0, usable ? 0.15 : 0.6);
	}
}

// The text of a clock, in the formats of the user
static CFStringRef copyClockText(ControlRef c)
{
	LongDateTime time = c->clockTime;
	Str255 text;

	switch (c->clockType)
	{
		case kControlClockTypeMonthDayYear:
			LongDateString(&time, shortDate, text, NULL);
			break;
		case kControlClockTypeMonthYear:
		{
			LongDateRec date;

			LongSecondsToDate(&time, &date);
			return CFStringCreateWithFormat(NULL, NULL, CFSTR("%d/%d"), date.ld.month, date.ld.year);
		}
		default:
			LongTimeString(&time, c->clockType == kControlClockTypeHourMinuteSecond, text, NULL);
			break;
	}
	return CFStringCreateWithPascalString(NULL, text, kCFStringEncodingMacRoman);
}

static void drawExtra(ControlRef c, CGContextRef ctx)
{
	CGRect bounds = localRect(c);

	switch (c->cls)
	{
		case kClassTabs:
			drawTabs(c, ctx);
			break;
		case kClassLittleArrows:
			drawLittleArrows(c, ctx);
			break;
		case kClassChasingArrows:
		{
			HIThemeChasingArrowsDrawInfo info = { 0, drawStateOf(c, false), c->animationIndex };

			// the spokes are translucent: what the last step drew is erased
			drawBackgroundOf(c, ctx, bounds);
			HIThemeDrawChasingArrows(&bounds, &info, ctx, kHIThemeOrientationNormal);
			break;
		}
		case kClassPlacard:
		{
			HIThemePlacardDrawInfo info = { 0, drawStateOf(c, false) };

			HIThemeDrawPlacard(&bounds, &info, ctx, kHIThemeOrientationNormal);
			break;
		}
		case kClassWindowHeader:
		{
			HIThemeHeaderDrawInfo info = { 0, drawStateOf(c, false), c->listHeader ? kHIThemeHeaderKindList : kHIThemeHeaderKindWindow };

			HIThemeDrawHeader(&bounds, &info, ctx, kHIThemeOrientationNormal);
			break;
		}
		case kClassClock:
		{
			CFStringRef text = copyClockText(c);

			drawBackgroundOf(c, ctx, bounds);
			if (text)
			{
				drawString(ctx, text, bounds, 0, c, !c->enabled);
				CFRelease(text);
			}
			break;
		}
		case kClassImageWell:
			CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
			CGContextFillRect(ctx, bounds);
			CGContextSetRGBStrokeColor(ctx, 0.45, 0.45, 0.45, 1);
			CGContextStrokeRect(ctx, CGRectInset(bounds, 0.5, 0.5));
			drawBevelContent(c, ctx, CGRectInset(bounds, 3, 3), !c->enabled);
			break;
		case kClassRoundButton:
		{
			CGRect circle = CGRectInset(bounds, 0.5, 0.5);
			bool pressed = c->hilite == kControlButtonPart;
			CGFloat fill = pressed ? 0.75 : 0.93;

			drawBackgroundOf(c, ctx, bounds);
			CGContextSetRGBFillColor(ctx, fill, fill, fill, 1);
			CGContextFillEllipseInRect(ctx, circle);
			CGContextSetRGBStrokeColor(ctx, 0.5, 0.5, 0.5, 1);
			CGContextStrokeEllipseInRect(ctx, circle);
			drawBevelContent(c, ctx, CGRectInset(bounds, 3, 3), !c->enabled);
			break;
		}
		case kClassListBox:
		{
			CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
			CGContextFillRect(ctx, bounds);
			CGContextSetRGBStrokeColor(ctx, 0.45, 0.45, 0.45, 1);
			CGContextStrokeRect(ctx, CGRectInset(bounds, 0.5, 0.5));
			// The List Manager draws the cells into the window's port; the scroll bars are subviews and draw themselves
			if (c->list && c->window)
			{
				RgnHandle view = NewRgn();

				RectRgn(view, &(*c->list)->rView);
				LUpdate(view, c->list);
				DisposeRgn(view);
			}
			break;
		}
		default:
			break;
	}
}

static ControlPartCode hitTestExtra(ControlRef c, CGPoint local)
{
	CGRect bounds = localRect(c);

	switch (c->cls)
	{
		case kClassTabs:
			return tabPartAt(c, local);
		case kClassLittleArrows:
			return local.y < bounds.origin.y + floor(bounds.size.height / 2) ? kControlUpButtonPart : kControlDownButtonPart;
		case kClassImageWell:
		case kClassRoundButton:
			return kControlButtonPart;
		case kClassListBox:
			return kControlListBoxPart;
		case kClassClock:
		case kClassPlacard:
		case kClassWindowHeader:
		case kClassChasingArrows:
		default:
			return kControlNoPart;
	}
}
#endif

static OSStatus defaultDraw(ControlRef c, CGContextRef ctx)
{
	CGRect bounds = localRect(c);

	switch (c->cls)
	{
		case kClassRoot:
			drawBackgroundOf(c, ctx, bounds);
			break;
#ifndef __LP64__
		case kClassCustom:
			drawCustom(c);
			break;
		case kClassUserPane:
			drawUserPane(c);
			break;
#endif
		case kClassPushButton:
		case kClassCheckBox:
		case kClassRadioButton:
		case kClassBevelButton:
		case kClassPopupButton:
		case kClassDisclosureTriangle:
			drawButtonLike(c, ctx);
			break;
		case kClassSlider:
		case kClassScrollBar:
		case kClassProgressBar:
		case kClassRelevanceBar:
		{
			HIThemeTrackDrawInfo info;

			trackInfoOf(c, &info);
			// The track is drawn in a frame whose origin is the view's origin
			CGContextSaveGState(ctx);
			CGContextTranslateCTM(ctx, bounds.origin.x, bounds.origin.y);
			HIThemeDrawTrack(&info, NULL, ctx, kHIThemeOrientationNormal);
			if (c->cls == kClassSlider && c->ticks > 1)
				HIThemeDrawTrackTickMarks(&info, c->ticks, ctx, kHIThemeOrientationNormal);
			CGContextRestoreGState(ctx);
			break;
		}
		case kClassStaticText:
		{
			int just = -1;

			if (c->hasFontStyle && (c->fontStyle.flags & (1 << 3)))
				just = c->fontStyle.just == 0 ? -1 : (c->fontStyle.just == 1 ? 0 : 1);
			drawString(ctx, c->title, bounds, just, c, !c->enabled);
			break;
		}
		case kClassEditText:
		{
			CFStringRef text = copyText(c);
			CFStringRef shown = text;

			if (c->password)
			{
				// the characters of a password are not shown
				CFMutableStringRef dots = CFStringCreateMutable(NULL, 0);

				for (CFIndex i = 0; i < CFStringGetLength(text); i++)
				{
					UniChar bullet = 0x2022;

					CFStringAppendCharacters(dots, &bullet, 1);
				}
				shown = dots;
			}
			CGContextSaveGState(ctx);
			CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
			CGContextFillRect(ctx, bounds);
			CGContextSetRGBStrokeColor(ctx, 0.35, 0.35, 0.35, 1);
			CGContextSetLineWidth(ctx, 1);
			CGContextStrokeRect(ctx, CGRectInset(bounds, 0.5, 0.5));
			CGContextRestoreGState(ctx);
			drawString(ctx, shown, CGRectInset(bounds, 3, 2), -1, c, !c->enabled);
			if (shown != text)
				CFRelease(shown);
			CFRelease(text);
			break;
		}
#ifndef __LP64__
		case kClassPopupArrow:
		{
			static const int dx[] = { 1, -1, 0, 0 };
			static const int dy[] = { 0, 0, -1, 1 };
			CGFloat side = c->size == kControlSizeSmall ? 3 : 5;
			CGFloat x = CGRectGetMidX(bounds), y = CGRectGetMidY(bounds);
			int horizontal = dx[c->arrowOrientation], vertical = dy[c->arrowOrientation];

			CGContextBeginPath(ctx);
			CGContextMoveToPoint(ctx, x + horizontal * side, y + vertical * side);
			CGContextAddLineToPoint(ctx, x - horizontal * side + vertical * side, y - vertical * side - horizontal * side);
			CGContextAddLineToPoint(ctx, x - horizontal * side - vertical * side, y - vertical * side + horizontal * side);
			CGContextClosePath(ctx);
			CGContextSetGrayFillColor(ctx, c->enabled ? 0.2 : 0.5, 1);
			CGContextFillPath(ctx);
			break;
		}
		case kClassScrollingText:
			drawScrollingText(c, ctx, bounds);
			break;
#endif
		case kClassGroupBox:
		{
			HIThemeGroupBoxDrawInfo info = { 0, drawStateOf(c, false), c->primary ? kHIThemeGroupBoxKindPrimary : kHIThemeGroupBoxKindSecondary };
			CGRect box = bounds;

			bool hasTitle = c->title != NULL;
#ifndef __LP64__
			hasTitle |= c->groupTitle != NULL;
#endif
			if (hasTitle)
			{
				box.origin.y += 8;
				box.size.height -= 8;
			}
			HIThemeDrawGroupBox(&box, &info, ctx, kHIThemeOrientationNormal);
			if (c->title)
				drawString(ctx, c->title, CGRectMake(bounds.origin.x + 12, bounds.origin.y, bounds.size.width - 24, 16), -1, c, !c->enabled);
			break;
		}
		case kClassSeparator:
		{
			HIThemeSeparatorDrawInfo info = { 0, drawStateOf(c, false) };

			HIThemeDrawSeparator(&bounds, &info, ctx, kHIThemeOrientationNormal);
			break;
		}
		default:
#ifndef __LP64__
			drawExtra(c, ctx);
#endif
			break;
	}
	return noErr;
}

#ifndef __LP64__
// An object that draws with QuickDraw finds the window's port in the event, and as the current port, clipped to the control
static void sendDrawWithPort(ControlRef c, EventRef event)
{
	GrafPtr saved = NULL, port = (GrafPtr) GetWindowPort(c->window);
	Rect r;

	if (!port)
	{
		SendEventToEventTarget(event, c->target);
		return;
	}
	GetPort(&saved);
	SetPort(port);

	RgnHandle clip = NewRgn(), box = NewRgn();

	GetClip(clip);
	rectToQD(windowFrame(c), &r);
	RectRgn(box, &r);
	SectRgn(clip, box, box);
	SetClip(box);
	SetEventParameter(event, kEventParamGrafPort, typeGrafPtr, sizeof(port), &port);
	QDSynchronizeCGContexts((CGrafPtr) port);
	SendEventToEventTarget(event, c->target);
	QDSynchronizeCGContexts((CGrafPtr) port);
	SetPort(port);
	SetClip(clip);
	DisposeRgn(clip);
	DisposeRgn(box);
	SetPort(saved);
}
#endif

// Draws the view and its subviews, the parts that intersect the rectangle (window coordinates)
static void drawView(ControlRef c, CGContextRef ctx, CGRect dirty, CGRect clip, bool skipOwnDrawing, bool offscreen)
{
	if (!c->visible)
		return;

	CGRect frame = windowFrame(c);
	CGRect visible = CGRectIntersection(drawnFrame(c), clip);

	if (CGRectIsNull(visible))
		return;

	CGRect part = CGRectIntersection(visible, dirty);

	if (CGRectIsNull(part) || CGRectIsEmpty(part))
		return;
#if !__LP64__
	skipOwnDrawing = skipOwnDrawing || (c->viewFeaturesSet & kHIViewFeatureDoesNotDraw);
#endif
	if (c->drawingEnabled && !skipOwnDrawing)
	{
#if !__LP64__
		if (!offscreen && c->displayDamage)
			updateViewDamageRect(c, CGRectOffset(part, c->boundsOrigin.x - frame.origin.x,
				c->boundsOrigin.y - frame.origin.y), false);
#endif
		CGContextSaveGState(ctx);
		CGContextClipToRect(ctx, part);
		CGContextTranslateCTM(ctx, frame.origin.x - c->boundsOrigin.x, frame.origin.y - c->boundsOrigin.y);

		EventRef event;

		if (CreateEvent(NULL, kEventClassControl, kEventControlDraw, _HICurrentTime(), kEventAttributeNone, &event) == noErr)
		{
			ControlPartCode entire = kControlEntireControl;

			SetEventParameter(event, kEventParamDirectObject, typeControlRef, sizeof(c), &c);
			SetEventParameter(event, kEventParamCGContextRef, typeCGContextRef, sizeof(ctx), &ctx);
			SetEventParameter(event, kEventParamControlPart, typeControlPartCode, sizeof(entire), &entire);
#ifndef __LP64__
			if (c->objectClass && !_HIWindowIsCompositing(c->window))
				sendDrawWithPort(c, event);
			else
#endif
			SendEventToEventTarget(event, c->target);
			ReleaseEvent(event);
		}
		CGContextRestoreGState(ctx);
	}
	for (ControlRef child = c->firstChild; child; child = child->next)
		drawView(child, ctx, dirty, visible, false, offscreen);
}

void _HIControlsDrawWindow(WindowRef window, CGContextRef context, CGRect dirty)
{
	ControlRef root = _HIWindowGetRootControl(window);

	if (!root)
		return;
	takeRecords(root);
	// A window that is not a compositing window shows its application's background: the root draws none
	drawView(root, context, dirty, windowFrame(root), !_HIWindowIsCompositing(window), false);
}

// Draws the controls of a classic window now, whole or what intersects a rectangle (window coordinates)
static void drawControlsNow(ControlRef root, CGRect rect, ControlRef only)
{
	WindowRef window = root->window;
	CGContextRef ctx = _HIWindowBeginDrawing(window);

	if (!ctx)
		return;
	takeRecords(root);
#ifndef __LP64__
	_HIControlsClipToPort(ctx, window);
#endif
	if (only)
		drawView(only, ctx, CGRectIntersection(rect, drawnFrame(only)), windowFrame(root), false, false);
	else
		drawView(root, ctx, rect, windowFrame(root), true, false);
	_HIWindowEndDrawing(window, ctx, rect);
}

#ifndef __LP64__
void DrawControls(WindowRef theWindow)
{
	ControlRef root = IsValidWindowPtr(theWindow) ? _HIWindowGetRootControl(theWindow) : NULL;

	if (root)
		drawControlsNow(root, windowFrame(root), NULL);
}

void UpdateControls(WindowRef inWindow, RgnHandle inRegion)
{
	ControlRef root = IsValidWindowPtr(inWindow) ? _HIWindowGetRootControl(inWindow) : NULL;

	if (!root)
		return;

	Rect box;

	if (inRegion)
		GetRegionBounds(inRegion, &box);
	else
		rectToQD(windowFrame(root), &box);
	drawControlsNow(root, rectFromQD(&box), NULL);
}

void Draw1Control(ControlRef theControl)
{
	if (isControl(theControl) && theControl->window && _HIWindowGetRootControl(theControl->window))
		drawControlsNow(_HIWindowGetRootControl(theControl->window), drawnFrame(theControl), theControl);
}
#endif

// ------------------------------------------------------------------------------------------------
// Hit testing
// ------------------------------------------------------------------------------------------------

static CGPoint toLocal(ControlRef c, CGPoint windowPoint)
{
	CGRect f = windowFrame(c);

	return CGPointMake(windowPoint.x - f.origin.x + c->boundsOrigin.x, windowPoint.y - f.origin.y + c->boundsOrigin.y);
}

static ControlPartCode scrollBarPartAt(ControlRef c, CGPoint local)
{
	HIThemeTrackDrawInfo info;
	ControlPartCode part = 0;
	HIPoint p = CGPointMake(local.x - c->boundsOrigin.x, local.y - c->boundsOrigin.y);

	trackInfoOf(c, &info);
	if (HIThemeHitTestTrack(&info, &p, &part))
		return part;
	return 0;
}

static ControlPartCode defaultHitTest(ControlRef c, CGPoint local)
{
	CGRect bounds = localRect(c);

	if (!CGRectContainsPoint(bounds, local))
		return kControlNoPart;
	switch (c->cls)
	{
		case kClassPushButton:
		case kClassBevelButton:
		case kClassPopupButton:
			return c->cls == kClassPopupButton ? kControlMenuPart : kControlButtonPart;
		case kClassCheckBox:
		case kClassRadioButton:
			return kControlCheckBoxPart;
		case kClassDisclosureTriangle:
			return kControlTrianglePart;
		case kClassSlider:
		{
			HIThemeTrackDrawInfo info;
			ControlPartCode part = 0;
			HIPoint p = CGPointMake(local.x - bounds.origin.x, local.y - bounds.origin.y);

			trackInfoOf(c, &info);
			if (HIThemeHitTestTrack(&info, &p, &part))
				return part == kAppearancePartIndicator ? kControlIndicatorPart : part;
			return kControlIndicatorPart;
		}
		case kClassScrollBar:
			return scrollBarPartAt(c, local);
#ifndef __LP64__
		case kClassCustom:
		{
			CGRect f = windowFrame(c);

			return testCustom(c, CGPointMake(local.x + f.origin.x - c->boundsOrigin.x, local.y + f.origin.y - c->boundsOrigin.y));
		}
		case kClassUserPane:
		{
			CGRect f = windowFrame(c);

			if (c->paneHitTest)
				return testUserPane(c, CGPointMake(local.x + f.origin.x - c->boundsOrigin.x, local.y + f.origin.y - c->boundsOrigin.y));
			return hitTestExtra(c, local);
		}
#endif
		default:
#ifndef __LP64__
			return hitTestExtra(c, local);
#else
			return kControlNoPart;
#endif
	}
}

// The part of the control a point (in the window's content) hits; the control's own handlers decide
static OSStatus hitTestControl(ControlRef c, CGPoint windowPoint, ControlPartCode* outPart)
{
	EventRef event;
	CGPoint local = toLocal(c, windowPoint);

	*outPart = kControlNoPart;
	if (CreateEvent(NULL, kEventClassControl, kEventControlHitTest, _HICurrentTime(), kEventAttributeNone, &event) != noErr)
		return memFullErr;
	SetEventParameter(event, kEventParamDirectObject, typeControlRef, sizeof(c), &c);
	SetEventParameter(event, kEventParamMouseLocation, typeHIPoint, sizeof(local), &local);

	OSStatus status = SendEventToEventTarget(event, c->target);
	ControlPartCode part = kControlNoPart;

	if (GetEventParameter(event, kEventParamControlPart, typeControlPartCode, NULL, sizeof(part), NULL, &part) == noErr)
		*outPart = part;
	ReleaseEvent(event);
	return status;
}

// The deepest visible control at a point of the window's content
static ControlRef hitView(ControlRef c, CGPoint p, ControlPartCode* outPart, bool deep)
{
	if (!c->visible)
		return NULL;

	CGRect frame = windowFrame(c);

	if (!CGRectContainsPoint(frame, p))
		return NULL;
	for (ControlRef child = c->lastChild; child; child = child->prev)
	{
		ControlRef found = hitView(child, p, outPart, deep);

		if (found)
			return found;
	}
	if (c->cls == kClassRoot || (c->id.signature == kHIViewWindowContentID.signature && c->id.id == kHIViewWindowContentID.id))
		return NULL;

#if !__LP64__
	if (c->viewFeaturesSet & kHIViewFeatureIgnoresClicks)
		return NULL;
#endif
	ControlPartCode part;

	hitTestControl(c, p, &part);
	// QUIRK: FindControlUnderMouse() returns the topmost visible control that contains the point also when the point
	// is in no part of it (static text, a user pane: part 0), and a disabled control with the part 0. Not documented.
	// Evidence: black-box observation on macOS 10.14.4 i386 (tier 2). Test: test_quirk_find_control_returns_inert_controls
	if (outPart)
		*outPart = c->enabled ? part : kControlNoPart;
	return c;
}

#ifndef __LP64__
OSStatus HIViewGetSubviewHit(HIViewRef inView, const HIPoint* inPoint, Boolean inDeep, HIViewRef* outView)
{
	if (!isView(inView) || !inPoint || !outView)
		return paramErr;

	// The point is in the coordinates of the view
	CGRect f = windowFrame(inView);
	CGPoint p = CGPointMake(inPoint->x + f.origin.x - inView->boundsOrigin.x, inPoint->y + f.origin.y - inView->boundsOrigin.y);

	*outView = NULL;
	for (ControlRef child = inView->lastChild; child; child = child->prev)
	{
		ControlRef found = hitView(child, p, NULL, inDeep);

		if (found)
		{
			*outView = found;
			break;
		}
	}
	return noErr;
}
#endif

OSStatus HIViewGetViewForMouseEvent(HIViewRef inView, EventRef inEvent, HIViewRef* outView)
{
	if (!isView(inView) || !inEvent || !outView)
		return paramErr;

	HIPoint location;
	CGRect f = windowFrame(inView);

	*outView = NULL;
	if (GetEventParameter(inEvent, kEventParamWindowMouseLocation, typeHIPoint, NULL, sizeof(location), NULL, &location) != noErr)
		return eventParameterNotFoundErr;

	ControlRef found = hitView(inView, CGPointMake(location.x, location.y), NULL, true);

	(void) f;
	*outView = found ? found : (inView->cls == kClassRoot ? NULL : inView);
	return noErr;
}

// The control at a point of the window's content (the window's coordinates)
ControlRef FindControlUnderMouse(Point inWhere, WindowRef inWindow, ControlPartCode* outPart)
{
	ControlRef root = IsValidWindowPtr(inWindow) ? _HIWindowGetRootControl(inWindow) : NULL;
	ControlPartCode part = kControlNoPart;

	if (outPart)
		*outPart = kControlNoPart;
	if (!root)
		return NULL;

	takeRecords(root);

	ControlRef found = hitView(root, CGPointMake(inWhere.h, inWhere.v), &part, true);

	if (found && outPart)
		*outPart = part;
	return found;
}

#ifndef __LP64__
ControlPartCode FindControl(Point testPoint, WindowRef theWindow, ControlRef* theControl)
{
	ControlRef root = IsValidWindowPtr(theWindow) ? _HIWindowGetRootControl(theWindow) : NULL;
	ControlPartCode part = kControlNoPart;

	if (theControl)
		*theControl = NULL;
	if (!root)
		return kControlNoPart;

	takeRecords(root);

	ControlRef found = hitView(root, CGPointMake(testPoint.h, testPoint.v), &part, true);

	if (theControl)
		*theControl = found;
	return found ? part : kControlNoPart;
}

ControlPartCode TestControl(ControlRef theControl, Point testPoint)
{
	ControlPartCode part;

	if (!isControl(theControl) || !theControl->visible)
		return kControlNoPart;
	hitTestControl(theControl, CGPointMake(testPoint.h, testPoint.v), &part);
	return theControl->enabled || part == kControlNoPart ? part : kControlDisabledPart;
}
#endif

// ------------------------------------------------------------------------------------------------
// Clicking and tracking
// ------------------------------------------------------------------------------------------------

static OSStatus sendHit(ControlRef c, ControlPartCode part, UInt32 modifiers)
{
	EventRef event;
	OSStatus status;

	if (CreateEvent(NULL, kEventClassControl, kEventControlHit, _HICurrentTime(), kEventAttributeNone, &event) != noErr)
		return eventNotHandledErr;
	SetEventParameter(event, kEventParamDirectObject, typeControlRef, sizeof(c), &c);
	SetEventParameter(event, kEventParamControlPart, typeControlPartCode, sizeof(part), &part);
	SetEventParameter(event, kEventParamKeyModifiers, typeUInt32, sizeof(modifiers), &modifiers);
	status = SendEventToEventTarget(event, c->target);
	ReleaseEvent(event);
	return status;
}

#ifndef __LP64__
static void clickButton(ControlRef button)
{
	HiliteControl(button, kControlButtonPart);
	_HIWindowRenderNow(button->window);
	usleep(100000); // the button stays pressed for a moment, as with a click of the mouse
	if (isControl(button))
	{
		HiliteControl(button, kControlNoPart);
		sendHit(button, kControlButtonPart, 0);
	}
}
#endif

// The mouse events of a tracking loop. Returns false when the event queue ended; kind is 0 for a timeout.
static Boolean mouseFilter(EventRef event, void* info)
{
	return GetEventClass(event) == kEventClassMouse;
}

static bool nextMouseEvent(ControlRef c, EventTimeout timeout, UInt32* kind, CGPoint* windowPoint)
{
	EventRef event;
	OSStatus status = _HIReceiveNextEventMatching(mouseFilter, NULL, NULL, timeout, true, &event);

	*kind = 0;
	if (status == eventLoopTimedOutErr)
		return true;
	if (status != noErr)
		return status != eventLoopQuitErr;

	HIPoint global;

	*kind = GetEventKind(event);
	if (GetEventParameter(event, kEventParamMouseLocation, typeHIPoint, NULL, sizeof(global), NULL, &global) == noErr)
	{
		CGRect content = _HIWindowGetContentRect(c->window);

		*windowPoint = CGPointMake(global.x - content.origin.x, global.y - content.origin.y);
	}
	ReleaseEvent(event);
	return true;
}

static bool isMouseUp(UInt32 kind)
{
	return kind == kEventMouseUp;
}

// The action function to run for a tracking call that was given proc: (ControlActionUPP) -1 stands for the control's own action
// function, the one in its record (Macintosh Toolbox Essentials, Control Manager, TrackControl). NULL when there is none to run,
// also when the record holds -1, which leaves the tracking to the definition function.
static ControlActionUPP actionFor(ControlRef c, ControlActionUPP proc)
{
	const ControlActionUPP defaultAction = (ControlActionUPP) -1L;

	if (!proc || proc == defaultAction)
		proc = c->action;
	return proc == defaultAction ? NULL : proc;
}

static void callAction(ControlRef c, ControlActionUPP proc, ControlPartCode part)
{
	ControlActionUPP run = actionFor(c, proc);

	if (run)
		run(c, part);
}

static void setHilite(ControlRef c, ControlPartCode part)
{
	if (c->hilite != part)
	{
		c->hilite = part;
		changed(c);
	}
}

// Tracks a button until the mouse is released: it is highlighted while the pointer is in it
static ControlPartCode trackButton(ControlRef c, CGPoint start, ControlPartCode part, ControlActionUPP action)
{
	CGPoint p = start;
	bool inside = true;
	UInt32 kind;

	setHilite(c, part);
	for (;;)
	{
		if (!nextMouseEvent(c, kEventDurationForever, &kind, &p))
			break;
		if (kind == 0)
			continue;
		inside = CGRectContainsPoint(windowFrame(c), p);
		if (isMouseUp(kind))
			break;
		setHilite(c, inside ? part : kControlNoPart);
	}
	setHilite(c, kControlNoPart);
	_HIWindowReleaseMouseGrab();
	if (!inside)
		return kControlNoPart;

	return part;
}

// Sends the command of an item of the control's menu, as a command event from a menu, to the control
static void sendMenuCommand(ControlRef c, MenuItemIndex item)
{
	struct HIMenuItemInfo info;
	EventRef event;
	HICommand hi;

	if (item < 1 || item > _HIMenuItemCount(c->menu))
		return;
	_HIMenuGetItem(c->menu, item, &info);
	if (info.command == 0)
		return;
	memset(&hi, 0, sizeof(hi));
	hi.attributes = kHICommandFromMenu;
	hi.commandID = info.command;
	hi.menu.menuRef = c->menu;
	hi.menu.menuItemIndex = item;
	if (CreateEvent(NULL, kEventClassCommand, kEventCommandProcess, _HICurrentTime(), kEventAttributeNone, &event) == noErr)
	{
		SetEventParameter(event, kEventParamDirectObject, typeHICommand, sizeof(hi), &hi);
		SendEventToEventTarget(event, c->target);
		ReleaseEvent(event);
	}
}

// Opens the pop-up menu of a control: the choice becomes its menu value
static ControlPartCode trackMenu(ControlRef c, CGPoint start)
{
	CGRect frame = windowFrame(c);
	CGRect content = _HIWindowGetContentRect(c->window);
	SInt16 top = (SInt16) (content.origin.y + frame.origin.y + frame.size.height);
	SInt16 left = (SInt16) (content.origin.x + frame.origin.x);

	if (c->cls == kClassPopupButton || c->menuPlacement == kControlBevelButtonMenuOnRight)
	{
		if (c->cls != kClassPopupButton)
		{
			top = (SInt16) (content.origin.y + frame.origin.y);
			left = (SInt16) (content.origin.x + frame.origin.x + frame.size.width);
		}
	}
	setHilite(c, kControlMenuPart);
	UInt32 choice = PopUpMenuSelect(c->menu, top, left, c->cls == kClassPopupButton ? (SInt16) c->value : (SInt16) c->menuValue);
	setHilite(c, kControlNoPart);
	_HIWindowReleaseMouseGrab();

	MenuItemIndex item = (MenuItemIndex) (choice & 0xffff);

	if (choice == 0 || item == 0)
		return kControlNoPart;
	if (c->cls == kClassPopupButton)
		HIViewSetValue(c, item);
	else if (!(c->menuBehavior & kControlBehaviorCommandMenu))
	{
		c->menuValue = (SInt16) item;
		if (c->menuBehavior & kControlBehaviorMultiValueMenu)
			; // the menu's own checks are the value
		changed(c);
	}
	// An item with a command makes its command event, sent to the control: it travels from the control
	// to its window and the application, so that a window that holds controls with menus handles their
	// commands, also when it is not the window that has the focus (a palette)
	sendMenuCommand(c, item);
	return kControlMenuPart;
}

static SInt32 valueForPoint(ControlRef c, CGPoint local, CGFloat grabOffset)
{
	HIThemeTrackDrawInfo info;
	CGFloat position = 0;
	SInt32 value = c->value;

	trackInfoOf(c, &info);

	bool horizontal = (info.attributes & kThemeTrackHorizontal) != 0;
	HIPoint offset = CGPointMake(local.x - c->boundsOrigin.x - (horizontal ? grabOffset : 0), local.y - c->boundsOrigin.y - (horizontal ? 0 : grabOffset));

	if (HIThemeGetTrackThumbPositionFromOffset(&info, &offset, &position) == noErr &&
		HIThemeGetTrackLiveValue(&info, position, &value) == noErr)
		return value;
	return c->value;
}

static ControlPartCode trackSlider(ControlRef c, CGPoint start, ControlActionUPP action)
{
	CGPoint p = start;
	UInt32 kind;
	HIThemeTrackDrawInfo info;
	HIRect thumb;
	CGFloat grab = 0;
	bool horizontal;

	trackInfoOf(c, &info);
	horizontal = (info.attributes & kThemeTrackHorizontal) != 0;
	if (HIThemeGetTrackPartBounds(&info, kAppearancePartIndicator, &thumb) == noErr)
	{
		CGPoint local = toLocal(c, start);

		// A click on the thumb keeps the grabbed point under the pointer; a click in the groove puts the thumb's centre there
		if (CGRectContainsPoint(thumb, CGPointMake(local.x - c->boundsOrigin.x, local.y - c->boundsOrigin.y)))
			grab = horizontal ? (local.x - c->boundsOrigin.x - thumb.origin.x) : (local.y - c->boundsOrigin.y - thumb.origin.y);
		else
			grab = (horizontal ? thumb.size.width : thumb.size.height) / 2;
	}
	setHilite(c, kControlIndicatorPart);
	{
		SInt32 value = valueForPoint(c, toLocal(c, start), grab);

		if (value != c->value)
			HIViewSetValue(c, value);
		callAction(c, action, kControlIndicatorPart);
	}
	for (;;)
	{
		if (!nextMouseEvent(c, kEventDurationForever, &kind, &p))
			break;
		if (kind == 0)
			continue;
		if (isMouseUp(kind))
			break;

		SInt32 value = valueForPoint(c, toLocal(c, p), grab);

		if (value != c->value)
		{
			HIViewSetValue(c, value);
			callAction(c, action, kControlIndicatorPart);
		}
	}
	setHilite(c, kControlNoPart);
	_HIWindowReleaseMouseGrab();
	return kControlIndicatorPart;
}

// The standard action of a scroll bar's parts, when there is no action function
static void standardScrollAction(ControlRef c, ControlPartCode part)
{
	SInt32 page = c->viewSize > 1 ? c->viewSize - 1 : 1;

	switch (part)
	{
		case kControlUpButtonPart: HIViewSetValue(c, c->value - 1); break;
		case kControlDownButtonPart: HIViewSetValue(c, c->value + 1); break;
		case kControlPageUpPart: HIViewSetValue(c, c->value - page); break;
		case kControlPageDownPart: HIViewSetValue(c, c->value + page); break;
		default: break;
	}
}

static ControlPartCode trackScrollBar(ControlRef c, CGPoint start, ControlPartCode part, ControlActionUPP action)
{
	CGPoint p = start;
	UInt32 kind;
	ControlActionUPP proc = actionFor(c, action);

	if (part == kControlIndicatorPart)
	{
		HIThemeTrackDrawInfo info;
		HIRect thumb;
		CGFloat grab = 0;
		bool horizontal;
		SInt32 startValue = c->value;

		trackInfoOf(c, &info);
		horizontal = (info.attributes & kThemeTrackHorizontal) != 0;
		if (HIThemeGetTrackPartBounds(&info, kAppearancePartIndicator, &thumb) == noErr)
		{
			CGPoint local = toLocal(c, start);

			grab = horizontal ? (local.x - c->boundsOrigin.x - thumb.origin.x) : (local.y - c->boundsOrigin.y - thumb.origin.y);
		}
		setHilite(c, kControlIndicatorPart);
		for (;;)
		{
			if (!nextMouseEvent(c, kEventDurationForever, &kind, &p))
				break;
			if (kind == 0)
				continue;
			if (isMouseUp(kind))
				break;

			SInt32 value = valueForPoint(c, toLocal(c, p), grab);

			if (value != c->value)
			{
				HIViewSetValue(c, value);
				callAction(c, action, kControlIndicatorPart);
			}
		}
		setHilite(c, kControlNoPart);
		_HIWindowReleaseMouseGrab();
		(void) startValue;
		return kControlIndicatorPart;
	}

	// The arrows and the page areas repeat while the pointer is held on them
	bool inside = true;
	EventTimeout delay = 0.35;

	setHilite(c, part);
	for (;;)
	{
		if (inside)
		{
			if (proc)
				proc(c, part);
			else
				standardScrollAction(c, part);
		}
		for (;;)
		{
			if (!nextMouseEvent(c, delay, &kind, &p))
				goto done;
			if (kind == 0)
				break;
			if (isMouseUp(kind))
				goto done;
			// The pointer left the part: the repeat stops until it is back
			ControlPartCode now = scrollBarPartAt(c, toLocal(c, p));

			inside = (now == part);
			setHilite(c, inside ? part : kControlNoPart);
		}
		delay = 0.06;
	}
done:
	setHilite(c, kControlNoPart);
	_HIWindowReleaseMouseGrab();
	return part;
}

#ifndef __LP64__
// Tracks a part of a control of a definition function until the mouse is released (Macintosh Toolbox Essentials, Control Manager,
// TrackControl): the part is highlighted while the pointer is in it, which the definition function's testCntl says, and the action
// function runs repeatedly meanwhile
static ControlPartCode trackWithTest(ControlRef c, CGPoint start, ControlPartCode part, ControlActionUPP action,
	ControlPartCode (*test)(ControlRef c, CGPoint windowPoint))
{
	CGPoint p = start;
	bool inside = true;
	UInt32 kind;

	setHilite(c, part);
	for (;;)
	{
		if (inside)
			callAction(c, action, part);
		if (!nextMouseEvent(c, actionFor(c, action) ? 0.03 : kEventDurationForever, &kind, &p))
			break;
		if (kind == 0)
			continue;
		inside = test(c, p) == part;
		if (isMouseUp(kind))
			break;
		setHilite(c, inside ? part : kControlNoPart);
	}
	setHilite(c, kControlNoPart);
	_HIWindowReleaseMouseGrab();
	return inside ? part : kControlNoPart;
}

static ControlPartCode trackCustom(ControlRef c, CGPoint start, ControlPartCode part, ControlActionUPP action)
{
	return trackWithTest(c, start, part, action, testCustom);
}

// A user pane follows the mouse with its tracking function, which says which part the mouse was released in; without one, the part
// its hit test function found is tracked as a control of a definition function is (Control Manager Reference, "User Pane Functions")
static ControlPartCode trackUserPane(ControlRef c, CGPoint start, ControlPartCode part, ControlActionUPP action)
{
	if (c->paneTracking)
	{
		Point where = { (short) floor(start.y), (short) floor(start.x) };
		ControlPartCode result = c->paneTracking(c, where, action);

		_HIWindowReleaseMouseGrab();
		return result;
	}
	return trackWithTest(c, start, part, action, testUserPane);
}
#endif

#ifndef __LP64__
// Tabs, little arrows, wells, round buttons and list boxes follow the mouse until it is released
static ControlPartCode trackExtra(ControlRef c, CGPoint start, ControlPartCode part, ControlActionUPP action)
{
	CGPoint p = start;
	UInt32 kind;
	bool inside = true;

	if (c->cls == kClassImageWell || c->cls == kClassRoundButton)
		return trackButton(c, start, part, action);
	if (c->cls == kClassListBox)
	{
		Point where = { (short) start.y, (short) start.x };

		if (!c->list)
			return kControlNoPart;
		c->listTracking = true;
		c->listDoubleClick = LClick(where, (EventModifiers) c->clickModifiers, c->list);
		c->listTracking = false;
		_HIWindowReleaseMouseGrab();
		return c->listDoubleClick ? kControlListBoxDoubleClickPart : kControlListBoxPart;
	}
	if (c->cls != kClassTabs && c->cls != kClassLittleArrows)
		return kControlNoPart;

	// An arrow repeats its action while the pointer is held on it
	EventTimeout delay = c->cls == kClassLittleArrows ? 0.35 : kEventDurationForever;

	setHilite(c, part);
	for (;;)
	{
		if (inside && c->cls == kClassLittleArrows)
			callAction(c, action, part);
		if (!nextMouseEvent(c, delay, &kind, &p))
			break;
		if (kind == 0)
		{
			delay = 0.06;
			continue;
		}
		inside = hitTestExtra(c, toLocal(c, p)) == part;
		if (isMouseUp(kind))
			break;
		setHilite(c, inside ? part : kControlNoPart);
	}
	setHilite(c, kControlNoPart);
	_HIWindowReleaseMouseGrab();
	if (!inside)
		return kControlNoPart;
	if (c->cls == kClassTabs)
		HIViewSetValue(c, part);
	return part;
}
#endif

static ControlPartCode trackControlDefault(ControlRef c, CGPoint start, ControlPartCode part, ControlActionUPP action)
{
#ifndef __LP64__
	// The scroll bars of a list box scroll its list, which the List Manager does from LClick()
	if (c->cls == kClassScrollBar && c->parent && c->parent->cls == kClassListBox && c->parent->list && !c->parent->listTracking &&
		!action && !c->action)
	{
		ControlRef box = c->parent;
		Point where = { (short) start.y, (short) start.x };

		box->listTracking = true;
		LClick(where, (EventModifiers) box->clickModifiers, box->list);
		box->listTracking = false;
		return part;
	}
#endif
	switch (c->cls)
	{
#ifndef __LP64__
		case kClassCustom:
			return trackCustom(c, start, part, action);
		case kClassUserPane:
			return trackUserPane(c, start, part, action);
#endif
		case kClassPushButton:
		case kClassCheckBox:
		case kClassRadioButton:
		case kClassDisclosureTriangle:
			return trackButton(c, start, part, action);
		case kClassBevelButton:
			if (c->menu)
			{
				ControlPartCode result = trackMenu(c, start);

				if (c->menuBehavior & kControlBehaviorCommandMenu)
					return result;
				return result;
			}
			return trackButton(c, start, part, action);
		case kClassPopupButton:
			return trackMenu(c, start);
		case kClassSlider:
			return trackSlider(c, start, action);
		case kClassScrollBar:
			return trackScrollBar(c, start, part, action);
		default:
#ifndef __LP64__
			return trackExtra(c, start, part, action);
#else
			return kControlNoPart;
#endif
	}
}

// Sends the tracking event and returns the part that was hit when the mouse was released
static ControlPartCode trackControlEvent(ControlRef c, CGPoint startWindow, UInt32 modifiers, ControlActionUPP action)
{
	EventRef event;
	CGPoint local = toLocal(c, startWindow);
	ControlPartCode part = kControlNoPart;

	if (CreateEvent(NULL, kEventClassControl, kEventControlTrack, _HICurrentTime(), kEventAttributeNone, &event) != noErr)
		return kControlNoPart;
	SetEventParameter(event, kEventParamDirectObject, typeControlRef, sizeof(c), &c);
	SetEventParameter(event, kEventParamMouseLocation, typeHIPoint, sizeof(local), &local);
	SetEventParameter(event, kEventParamKeyModifiers, typeUInt32, sizeof(modifiers), &modifiers);
	if (action)
		SetEventParameter(event, kEventParamControlAction, typeControlActionUPP, sizeof(action), &action);
	if (SendEventToEventTarget(event, c->target) == noErr)
		GetEventParameter(event, kEventParamControlPart, typeControlPartCode, NULL, sizeof(part), NULL, &part);
	ReleaseEvent(event);
	return part;
}

static ControlPartCode clickControl(ControlRef c, CGPoint startWindow, UInt32 modifiers, ControlActionUPP action)
{
	EventRef event;
	CGPoint local = toLocal(c, startWindow);
	ControlPartCode part = kControlNoPart;
	EventMouseButton button = kEventMouseButtonPrimary;
	UInt32 clicks = 1;

	if (CreateEvent(NULL, kEventClassControl, kEventControlClick, _HICurrentTime(), kEventAttributeNone, &event) != noErr)
		return kControlNoPart;
	SetEventParameter(event, kEventParamDirectObject, typeControlRef, sizeof(c), &c);
	SetEventParameter(event, kEventParamMouseLocation, typeHIPoint, sizeof(local), &local);
	SetEventParameter(event, kEventParamKeyModifiers, typeUInt32, sizeof(modifiers), &modifiers);
	SetEventParameter(event, kEventParamMouseButton, typeMouseButton, sizeof(button), &button);
	SetEventParameter(event, kEventParamClickCount, typeUInt32, sizeof(clicks), &clicks);
	if (action)
		SetEventParameter(event, kEventParamControlAction, typeControlActionUPP, sizeof(action), &action);
	if (SendEventToEventTarget(event, c->target) == noErr)
		GetEventParameter(event, kEventParamControlPart, typeControlPartCode, NULL, sizeof(part), NULL, &part);
	ReleaseEvent(event);
	return part;
}

// The click of a control: the control tracks the mouse, then (when a part was hit) the hit is reported
static OSStatus defaultClick(ControlRef c, EventRef event)
{
	HIPoint local;
	UInt32 modifiers = 0;
	ControlActionUPP action = NULL;
	ControlPartCode part;
	CGRect f = windowFrame(c);

	if (GetEventParameter(event, kEventParamMouseLocation, typeHIPoint, NULL, sizeof(local), NULL, &local) != noErr)
		return eventNotHandledErr;
	GetEventParameter(event, kEventParamKeyModifiers, typeUInt32, NULL, sizeof(modifiers), NULL, &modifiers);
	GetEventParameter(event, kEventParamControlAction, typeControlActionUPP, NULL, sizeof(action), NULL, &action);

	CGPoint windowPoint = CGPointMake(local.x + f.origin.x - c->boundsOrigin.x, local.y + f.origin.y - c->boundsOrigin.y);

	if (!c->enabled || !c->visible)
		return noErr;
#ifndef __LP64__
	c->clickModifiers = modifiers;
	if (c->parent && c->parent->cls == kClassListBox)
		c->parent->clickModifiers = modifiers;
#endif
	part = trackControlEvent(c, windowPoint, modifiers, action);
	SetEventParameter(event, kEventParamControlPart, typeControlPartCode, sizeof(part), &part);
	if (part != kControlNoPart)
		sendHit(c, part, modifiers);
	return noErr;
}

static OSStatus defaultTrack(ControlRef c, EventRef event)
{
	HIPoint local;
	ControlActionUPP action = NULL;
	CGRect f = windowFrame(c);

	if (GetEventParameter(event, kEventParamMouseLocation, typeHIPoint, NULL, sizeof(local), NULL, &local) != noErr)
		return eventNotHandledErr;
	GetEventParameter(event, kEventParamControlAction, typeControlActionUPP, NULL, sizeof(action), NULL, &action);

	CGPoint windowPoint = CGPointMake(local.x + f.origin.x - c->boundsOrigin.x, local.y + f.origin.y - c->boundsOrigin.y);
	ControlPartCode part;

	hitTestControl(c, windowPoint, &part);
	if (part == kControlNoPart)
		return noErr;

	ControlPartCode result = trackControlDefault(c, windowPoint, part, action);

	SetEventParameter(event, kEventParamControlPart, typeControlPartCode, sizeof(result), &result);
	return noErr;
}

// What a hit does when no handler of the control took it: the command of the control is processed
static OSStatus defaultHit(ControlRef c, EventRef event)
{
	// What the standard control does when it is hit: check boxes and radio buttons that toggle by themselves, and bevel
	// buttons that toggle or stick, change their value
	// (a radio group selects its buttons itself, and a selected one stays selected when clicked again)
	bool grouped = false;
#ifndef __LP64__
	grouped = c->cls == kClassRadioButton && c->parent && c->parent->cls == kClassRadioGroup;
#endif
	if (grouped)
		HIViewSetValue(c, 1);
	else if ((c->cls == kClassCheckBox || c->cls == kClassRadioButton) && c->autoToggle)
		// (a mixed check box becomes checked)
		HIViewSetValue(c, c->value == 1 ? 0 : 1);
	else if (c->cls == kClassDisclosureTriangle && c->autoToggle)
		HIViewSetValue(c, c->value ? 0 : 1);
	else if (c->cls == kClassBevelButton && !c->menu && (c->behavior & kControlBehaviorToggles))
		HIViewSetValue(c, c->value ? 0 : 1);
	else if (c->cls == kClassBevelButton && !c->menu && (c->behavior & kControlBehaviorSticky))
		HIViewSetValue(c, 1);
	else if (c->cls == kClassTabs)
	{
		ControlPartCode part = kControlNoPart;

		if (GetEventParameter(event, kEventParamControlPart, typeControlPartCode, NULL, sizeof(part), NULL, &part) == noErr && part > 0)
			HIViewSetValue(c, part);
	}
	OSStatus result = eventNotHandledErr;

	if (c->command)
	{
		EventRef command;
		HICommand hi;

		memset(&hi, 0, sizeof(hi));
		hi.attributes = kHICommandFromControl;
		hi.commandID = c->command;
		if (CreateEvent(NULL, kEventClassCommand, kEventCommandProcess, _HICurrentTime(), kEventAttributeNone, &command) == noErr)
		{
			SetEventParameter(command, kEventParamDirectObject, typeHICommand, sizeof(hi), &hi);
			// The hit is handled when the command it makes was
			EventTargetRef target = c->target;
#if !__LP64__
			if (c->viewAttributes & kHIViewAttributeSendCommandToUserFocus)
				target = GetUserFocusEventTarget();
#endif
			if (SendEventToEventTarget(command, target) == noErr)
				result = noErr;
			ReleaseEvent(command);
		}
	}
	return result;
}

static OSStatus defaultSimulateHit(ControlRef c, EventRef event)
{
	ControlPartCode part = kControlButtonPart;
	UInt32 modifiers = 0;

	GetEventParameter(event, kEventParamControlPart, typeControlPartCode, NULL, sizeof(part), NULL, &part);
	GetEventParameter(event, kEventParamKeyModifiers, typeUInt32, NULL, sizeof(modifiers), NULL, &modifiers);
	if (part != kControlNoPart)
		return sendHit(c, part, modifiers);
	return eventNotHandledErr;
}

static OSStatus controlHandler(EventHandlerCallRef call, EventRef event, void* userData)
{
	ControlRef c = userData;

	if (!isControl(c))
		return eventNotHandledErr;
	switch (GetEventKind(event))
	{
		case kEventControlDraw:
		{
			CGContextRef ctx = NULL;

			if (GetEventParameter(event, kEventParamCGContextRef, typeCGContextRef, NULL, sizeof(ctx), NULL, &ctx) != noErr || !ctx)
				return eventNotHandledErr;
			return defaultDraw(c, ctx);
		}
		case kEventControlHitTest:
		{
			CGPoint local;

			if (GetEventParameter(event, kEventParamMouseLocation, typeHIPoint, NULL, sizeof(local), NULL, &local) != noErr)
				return eventNotHandledErr;

			ControlPartCode part = defaultHitTest(c, local);

			SetEventParameter(event, kEventParamControlPart, typeControlPartCode, sizeof(part), &part);
			return noErr;
		}
		case kEventControlClick:
			return defaultClick(c, event);
		case kEventControlTrack:
			return defaultTrack(c, event);
		case kEventControlSimulateHit:
			return defaultSimulateHit(c, event);
		case kEventControlHit:
			return defaultHit(c, event);
	}
	return eventNotHandledErr;
}

#ifndef __LP64__
static bool treeHolds(ControlRef c, const void* control)
{
	if (c == control)
		return true;
	for (ControlRef child = c->firstChild; child; child = child->next)
	{
		if (treeHolds(child, control))
			return true;
	}
	return false;
}

// Whether `control` is one of the window's controls; the pointer is only compared
Boolean _HIControlIsInWindow(const void* control, WindowRef window)
{
	ControlRef root = IsValidWindowPtr(window) ? _HIWindowGetRootControl(window) : NULL;

	return root && treeHolds(root, control);
}

ControlPartCode HandleControlClick(ControlRef inControl, Point inWhere, EventModifiers inModifiers, ControlActionUPP inAction)
{
	if (!isControl(inControl) || !inControl->window)
		return kControlNoPart;
	return clickControl(inControl, CGPointMake(inWhere.h, inWhere.v), inModifiers, inAction);
}

ControlPartCode TrackControl(ControlRef theControl, Point startPoint, ControlActionUPP actionProc)
{
	if (!isControl(theControl) || !theControl->window)
		return kControlNoPart;
	// The tracking lasts while the mouse button is down, and ends with its release (Macintosh Toolbox Essentials, Control Manager:
	// TrackControl). A button that is up already (the release came before the call) leaves nothing to wait for: the part under the mouse
	// is the answer, and no action procedure runs.
	if (!StillDown() && !(theControl->cls == kClassUserPane && theControl->paneTracking))
	{
		Point global;
		CGRect content = _HIWindowGetContentRect(theControl->window);
		ControlPartCode part = kControlNoPart;

		GetGlobalMouse(&global);
		hitTestControl(theControl, CGPointMake(global.h - content.origin.x, global.v - content.origin.y), &part);
		return part;
	}
	return trackControlEvent(theControl, CGPointMake(startPoint.h, startPoint.v), 0, actionProc);
}

ControlActionUPP NewControlActionUPP(ControlActionProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeControlActionUPP(ControlActionUPP userUPP)
{
}

void InvokeControlActionUPP(ControlRef theControl, ControlPartCode partCode, ControlActionUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(theControl, partCode);
}

Boolean IsValidControlHandle(ControlRef theControl)
{
	for (ControlRef control = liveControls; control; control = control->nextLive)
	{
		if (control == theControl)
			return true;
	}
	return false;
}

static OSStatus controlDragEvent(ControlRef control, UInt32 kind, DragReference drag, Boolean* accepts)
{
	if (accepts)
		*accepts = false;
	if (!IsValidControlHandle(control))
		return controlHandleInvalidErr;

	DragAttributes attributes;
	OSStatus status = GetDragAttributes(drag, &attributes);

	if (status != noErr)
		return status;
	EventRef event;

	status = CreateEvent(NULL, kEventClassControl, kind, GetCurrentEventTime(), 0, &event);
	if (status != noErr)
		return status;
	status = SetEventParameter(event, kEventParamDirectObject, typeControlRef, sizeof(control), &control);
	if (status == noErr)
		status = SetEventParameter(event, kEventParamDragRef, typeDragRef, sizeof(drag), &drag);
	if (status == noErr)
		status = SendEventToEventTargetWithOptions(event, GetControlEventTarget(control), kEventTargetDontPropagate);
	if (status == noErr && accepts && kind == kEventControlDragEnter)
		GetEventParameter(event, kEventParamControlWouldAcceptDrop, typeBoolean, NULL, sizeof(*accepts), NULL, accepts);
	ReleaseEvent(event);
	return status;
}

OSStatus HandleControlDragTracking(ControlRef inControl, DragTrackingMessage inMessage, DragReference inDrag, Boolean* outLikesDrag)
{
	UInt32 kind;

	switch (inMessage)
	{
		case kDragTrackingEnterControl: kind = kEventControlDragEnter; break;
		case kDragTrackingInControl: kind = kEventControlDragWithin; break;
		case kDragTrackingLeaveControl: kind = kEventControlDragLeave; break;
		default: return paramErr;
	}
	OSStatus status = controlDragEvent(inControl, kind, inDrag, outLikesDrag);

	return status == eventNotHandledErr ? noErr : status;
}

OSStatus HandleControlDragReceive(ControlRef inControl, DragReference inDrag)
{
	OSStatus status = controlDragEvent(inControl, kEventControlDragReceive, inDrag, NULL);

	return status == eventNotHandledErr ? dragNotAcceptedErr : status;
}

OSStatus SetControlDragTrackingEnabled(ControlRef inControl, Boolean inTracks)
{
	if (!IsValidControlHandle(inControl))
		return controlHandleInvalidErr;
	inControl->tracksDrag = inTracks != 0;
	return noErr;
}

OSStatus IsControlDragTrackingEnabled(ControlRef inControl, Boolean* outTracks)
{
	if (!IsValidControlHandle(inControl))
		return controlHandleInvalidErr;
	if (!outTracks)
		return paramErr;
	*outTracks = inControl->tracksDrag;
	return noErr;
}

static ControlRef dragControlAt(WindowRef window, DragRef drag)
{
	Point point;
	Rect bounds;

	if (GetDragMouse(drag, &point, NULL) != noErr || GetWindowBounds(window, kWindowContentRgn, &bounds) != noErr)
		return NULL;
	point.h -= bounds.left;
	point.v -= bounds.top;
	return FindControlUnderMouse(point, window, NULL);
}

static ControlRef acceptControlDrag(ControlRef hit, DragRef drag)
{
	for (ControlRef control = hit; IsValidControlHandle(control); control = HIViewGetSuperview(control))
	{
		Boolean accepts = false;

		if (control->tracksDrag && HandleControlDragTracking(control, kDragTrackingEnterControl, drag, &accepts) == noErr && accepts)
			return IsValidControlHandle(control) ? control : NULL;
		if (!IsValidControlHandle(control))
			break;
	}
	return NULL;
}

static OSErr automaticControlTracking(DragTrackingMessage message, WindowRef window, void* context, DragRef drag)
{
	ControlRef root = context;

	if (!IsValidControlHandle(root) || !root->automaticDrag)
		return dragNotAcceptedErr;
	if (message == kDragTrackingEnterWindow)
	{
		root->trackedDrag = drag;
		root->dragHit = root->dragReceiver = NULL;
	}
	else if (message == kDragTrackingLeaveWindow)
	{
		if (IsValidControlHandle(root->dragReceiver))
			HandleControlDragTracking(root->dragReceiver, kDragTrackingLeaveControl, drag, NULL);
		return noErr;
	}
	else if (message != kDragTrackingInWindow)
		return noErr;

	ControlRef hit = dragControlAt(window, drag);

	if (hit != root->dragHit)
	{
		ControlRef previous = root->dragReceiver;

		root->dragReceiver = NULL;
		root->dragHit = hit;
		if (IsValidControlHandle(previous))
			HandleControlDragTracking(previous, kDragTrackingLeaveControl, drag, NULL);
		if (IsValidControlHandle(root) && root->automaticDrag && root->trackedDrag == drag)
		{
			ControlRef receiver = acceptControlDrag(hit, drag);

			if (IsValidControlHandle(root) && root->automaticDrag && root->trackedDrag == drag)
				root->dragReceiver = receiver;
		}
	}
	if (IsValidControlHandle(root) && root->automaticDrag && message == kDragTrackingInWindow &&
		IsValidControlHandle(root->dragReceiver))
		HandleControlDragTracking(root->dragReceiver, kDragTrackingInControl, drag, NULL);
	return noErr;
}

static OSErr automaticControlReceive(WindowRef window, void* context, DragRef drag)
{
	ControlRef root = context;

	if (!IsValidControlHandle(root) || !root->automaticDrag)
		return dragNotAcceptedErr;
	ControlRef hit = dragControlAt(window, drag);
	ControlRef receiver = root->trackedDrag == drag && root->dragHit == hit ? root->dragReceiver : acceptControlDrag(hit, drag);

	if (!IsValidControlHandle(receiver) || receiver->window != window || !receiver->tracksDrag)
		return dragNotAcceptedErr;
	return (OSErr) HandleControlDragReceive(receiver, drag);
}

OSStatus SetAutomaticControlDragTrackingEnabledForWindow(WindowRef inWindow, Boolean inTracks)
{
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	ControlRef root = _HIWindowGetRootControl(inWindow);

	if (!root && inTracks)
	{
		OSStatus status = CreateRootControl(inWindow, &root);

		if (status != noErr)
			return status;
	}
	if (!root || root->automaticDrag == (inTracks != 0))
		return noErr;
	if (inTracks)
	{
		OSStatus status = InstallTrackingHandler(automaticControlTracking, inWindow, root);

		if (status != noErr)
			return status;
		status = InstallReceiveHandler(automaticControlReceive, inWindow, root);
		if (status != noErr)
		{
			RemoveTrackingHandler(automaticControlTracking, inWindow);
			return status;
		}
	}
	else
	{
		RemoveTrackingHandler(automaticControlTracking, inWindow);
		RemoveReceiveHandler(automaticControlReceive, inWindow);
		root->trackedDrag = NULL;
		root->dragHit = root->dragReceiver = NULL;
	}
	root->automaticDrag = inTracks != 0;
	return noErr;
}

OSStatus IsAutomaticControlDragTrackingEnabledForWindow(WindowRef inWindow, Boolean* outTracks)
{
	if (!IsValidWindowPtr(inWindow))
		return errInvalidWindowPtr;
	if (!outTracks)
		return paramErr;
	ControlRef root = _HIWindowGetRootControl(inWindow);

	*outTracks = root && root->automaticDrag;
	return noErr;
}

static OSStatus sendControlMouseRequest(ControlRef control, UInt32 kind, Point where, EventModifiers modifiers,
	ClickActivationResult* activation)
{
	if (!IsValidControlHandle(control))
		return controlHandleInvalidErr;

	EventRef event;
	OSStatus status = CreateEvent(NULL, kEventClassControl, kind, GetCurrentEventTime(), 0, &event);

	if (status != noErr)
		return status;
	HIPoint location = CGPointMake(where.h, where.v);
	UInt32 keys = modifiers;

	SetEventParameter(event, kEventParamDirectObject, typeControlRef, sizeof(control), &control);
	SetEventParameter(event, kEventParamMouseLocation, typeHIPoint, sizeof(location), &location);
	SetEventParameter(event, kEventParamKeyModifiers, typeUInt32, sizeof(keys), &keys);
	status = SendEventToEventTargetWithOptions(event, GetControlEventTarget(control), kEventTargetDontPropagate);
	if (status == noErr && activation)
		status = GetEventParameter(event, kEventParamClickActivation, typeUInt32, NULL, sizeof(*activation), NULL, activation);
	ReleaseEvent(event);
	return status;
}

OSStatus HandleControlContextualMenuClick(ControlRef inControl, Point inWhere, Boolean* menuDisplayed)
{
	if (!menuDisplayed)
		return paramErr;
	OSStatus status = sendControlMouseRequest(inControl, kEventControlContextualMenuClick, inWhere, 0, NULL);

	*menuDisplayed = status == noErr;
	return status == eventNotHandledErr ? noErr : status;
}

OSStatus GetControlClickActivation(ControlRef inControl, Point inWhere, EventModifiers inModifiers, ClickActivationResult* outResult)
{
	if (!outResult)
		return paramErr;
	*outResult = kActivateAndIgnoreClick;
	OSStatus status = sendControlMouseRequest(inControl, kEventControlGetClickActivation, inWhere, inModifiers, outResult);

	return status == eventNotHandledErr ? noErr : status;
}

OSStatus HandleControlSetCursor(ControlRef control, Point localPoint, EventModifiers modifiers, Boolean* cursorWasSet)
{
	if (!cursorWasSet)
		return paramErr;
	OSStatus status = sendControlMouseRequest(control, kEventControlSetCursor, localPoint, modifiers, NULL);

	*cursorWasSet = status == noErr;
	return status == eventNotHandledErr ? noErr : status;
}

ControlPartCode HandleControlKey(ControlRef inControl, SInt16 inKeyCode, SInt16 inCharCode, EventModifiers inModifiers)
{
	// a control that cannot be seen or is disabled gets no keys (10.14 does not call a pane of a hidden window)
	if (!IsValidControlHandle(inControl) || !IsControlEnabled(inControl) || !HIViewIsVisible(inControl))
		return kControlNoPart;
	if (inControl->cls == kClassUserPane && inControl->paneKeyDown)
		return _MixedModeCallableProc(inControl->paneKeyDown)(inControl, inKeyCode, inCharCode, (SInt16) inModifiers);
	return kControlNoPart;
}

Boolean IsControlHilited(ControlRef control)
{
	ControlPartCode part = GetControlHilite(control);

	return part != kControlNoPart && part != kControlDisabledPart && part != kControlInactivePart;
}

Handle GetControlDataHandle(ControlRef control)
{
	if (!isControl(control))
		return NULL;
	syncRecord(control);
	return control->dataHandle;
}

void SetControlDataHandle(ControlRef control, Handle dataHandle)
{
	if (isControl(control))
	{
		syncRecord(control);
		control->dataHandle = dataHandle;
		syncRecord(control);
	}
}

SInt32 SendControlMessage(ControlRef inControl, SInt16 inMessage, void* inParam)
{
	if (!isControl(inControl))
		return 0;
	if (inControl->defProc)
		return callDefinition(inControl, inMessage, (SInt32) (uintptr_t) inParam);
	switch (inControl->cls)
	{
		case kClassPushButton:
			return _HIStandardControlDefinition(0, inControl, inMessage, inParam);
		case kClassCheckBox:
			return _HIStandardControlDefinition(1, inControl, inMessage, inParam);
		case kClassRadioButton:
			return _HIStandardControlDefinition(2, inControl, inMessage, inParam);
		default:
			return 0;
	}
}

OSStatus GetControlRegion(ControlRef inControl, ControlPartCode inPart, RgnHandle outRegion)
{
	if (!IsValidControlHandle(inControl))
		return controlHandleInvalidErr;
	if (!outRegion)
		return paramErr;

	EventRef event;
	OSStatus status = CreateEvent(NULL, kEventClassControl, kEventControlGetPartRegion, GetCurrentEventTime(), 0, &event);

	if (status != noErr)
		return status;
	SetEventParameter(event, kEventParamDirectObject, typeControlRef, sizeof(inControl), &inControl);
	SetEventParameter(event, kEventParamControlPart, typeControlPartCode, sizeof(inPart), &inPart);
	SetEventParameter(event, kEventParamControlRegion, typeQDRgnHandle, sizeof(outRegion), &outRegion);
	status = SendEventToEventTargetWithOptions(event, GetControlEventTarget(inControl), kEventTargetDontPropagate);
	ReleaseEvent(event);
	if (status != eventNotHandledErr)
		return status;
	if (!IsValidControlHandle(inControl))
		return controlHandleInvalidErr;
	// QUIRK: of the parts of a scroll bar only the indicator has a region, across the whole width of the bar; the arrows and the page
	// areas are invalid parts. Not documented. Evidence: black-box observation on Mac OS X 10.14.4, i386 (tier 2).
	// Test: test_scroll_bar_region in tests/src/carbon_cb_controls.c
	if (inPart == kControlIndicatorPart && inControl->cls == kClassScrollBar && !inControl->defProc)
	{
		HIThemeTrackDrawInfo info;
		HIRect thumb;
		Rect bounds;

		trackInfoOf(inControl, &info);
		if (HIThemeGetTrackPartBounds(&info, kAppearancePartIndicator, &thumb) != noErr)
			return errInvalidPartCode;
		GetControlBounds(inControl, &bounds);
		if (info.attributes & kThemeTrackHorizontal)
		{
			bounds.right = (short) (bounds.left + lround(CGRectGetMaxX(thumb)));
			bounds.left = (short) (bounds.left + lround(CGRectGetMinX(thumb)));
		}
		else
		{
			bounds.bottom = (short) (bounds.top + lround(CGRectGetMaxY(thumb)));
			bounds.top = (short) (bounds.top + lround(CGRectGetMinY(thumb)));
		}
		RectRgn(outRegion, &bounds);
		return noErr;
	}
	if (inPart != kControlStructureMetaPart)
		return errInvalidPartCode;
	if (inControl->defProc)
		callDefinition(inControl, calcCntlRgn, (SInt32) (uintptr_t) outRegion);
	else
	{
		Rect bounds;

		GetControlBounds(inControl, &bounds);
		RectRgn(outRegion, &bounds);
	}
	return noErr;
}

void DragControl(ControlRef theControl, Point startPoint, const Rect* limitRect, const Rect* slopRect, DragConstraint axis)
{
	if (!isControl(theControl) || !theControl->window)
		return;

	RgnHandle outline = NewRgn();
	Rect bounds;

	if (!outline)
		return;
	GetControlBounds(theControl, &bounds);
	if (GetControlRegion(theControl, kControlStructureMetaPart, outline) != noErr || !IsValidControlHandle(theControl))
	{
		DisposeRgn(outline);
		return;
	}

	GrafPtr saved;

	GetPort(&saved);
	SetPortWindowPort(theControl->window);
	UInt32 offset = (UInt32) DragGrayRgn(outline, startPoint, limitRect, slopRect, axis, NULL);

	SetPort(saved);
	DisposeRgn(outline);
	if (offset != 0x80008000 && IsValidControlHandle(theControl))
		MoveControl(theControl, bounds.left + (SInt16) offset, bounds.top + (SInt16) (offset >> 16));
}

void SetControlAction(ControlRef theControl, ControlActionUPP actionProc)
{
	if (isControl(theControl))
	{
		theControl->action = actionProc;
		syncRecord(theControl);
	}
}

ControlActionUPP GetControlAction(ControlRef theControl)
{
	return isControl(theControl) ? theControl->action : NULL;
}
#endif

#ifndef __LP64__
OSStatus HIViewClick(HIViewRef inView, EventRef inEvent)
{
	if (!isView(inView) || !inEvent || !inView->window)
		return paramErr;

	HIPoint location;
	UInt32 modifiers = 0;

	if (GetEventParameter(inEvent, kEventParamWindowMouseLocation, typeHIPoint, NULL, sizeof(location), NULL, &location) != noErr)
		return eventParameterNotFoundErr;
	GetEventParameter(inEvent, kEventParamKeyModifiers, typeUInt32, NULL, sizeof(modifiers), NULL, &modifiers);
	clickControl(inView, CGPointMake(location.x, location.y), modifiers, NULL);
	return noErr;
}
#endif

OSStatus HIViewSimulateClick(HIViewRef inView, HIViewPartCode inPartToClick, OptionBits inModifiers, ControlPartCode* outPartClicked)
{
	if (!isView(inView))
		return paramErr;
	// QUIRK: simulating a click on a disabled or hidden control sends no event and leaves the part untouched; part 0
	// sends the kEventControlSimulateHit event, with part 0, and nothing follows. Not documented. Evidence: black-box
	// observation on macOS 10.14.4 i386 (tier 2). Test: test_quirk_simulate_click_disabled_and_part_zero
	if (!inView->enabled || !inView->visible)
		return noErr;
	if (outPartClicked)
		*outPartClicked = kControlNoPart;

	EventRef event;
	ControlPartCode part = inPartToClick;
	UInt32 modifiers = inModifiers;

	if (CreateEvent(NULL, kEventClassControl, kEventControlSimulateHit, _HICurrentTime(), kEventAttributeNone, &event) != noErr)
		return memFullErr;
	SetEventParameter(event, kEventParamDirectObject, typeControlRef, sizeof(inView), &inView);
	SetEventParameter(event, kEventParamControlPart, typeControlPartCode, sizeof(part), &part);
	SetEventParameter(event, kEventParamKeyModifiers, typeUInt32, sizeof(modifiers), &modifiers);
	// QUIRK: the part that HIViewSimulateClick() reports is 0 when the hit was handled: by a handler of the control or
	// because the command it makes was handled. A hit that nobody handled reports the part. Not documented. Evidence:
	// black-box observation on macOS 10.14.4 i386 (tier 2). Test: test_quirk_simulate_click_part_when_handled
	OSStatus result = SendEventToEventTarget(event, inView->target);

	if (outPartClicked)
		*outPartClicked = result == noErr ? kControlNoPart : part;
	ReleaseEvent(event);
	return noErr;
}

// The window gets the mouse down in its content: the control under it handles it
bool _HIControlsWindowClick(WindowRef window, Point local, UInt32 modifiers)
{
	ControlRef root = _HIWindowGetRootControl(window);

	if (!root)
		return false;

	ControlPartCode part = kControlNoPart;
	ControlRef c = hitView(root, CGPointMake(local.h, local.v), &part, true);

	if (!c || part == kControlNoPart)
		return false;
	clickControl(c, CGPointMake(local.h, local.v), modifiers, NULL);
	return true;
}

// ------------------------------------------------------------------------------------------------
// Control data
// ------------------------------------------------------------------------------------------------

static OSStatus copyData(const void* source, Size size, Size bufferSize, void* buffer, Size* actual)
{
	if (actual)
		*actual = size;
	if (buffer)
	{
		// QUIRK: the buffer of a tag of a fixed size must be of exactly that size, a larger one is as wrong as a smaller one.
		// Not documented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2). Test: test_quirk_control_data_exact_size
		if (bufferSize != size)
			return errDataSizeMismatch;
		memcpy(buffer, source, size);
	}
	return noErr;
}

// The text tags of static and edit text (MacRoman bytes: what fits is copied, and the length of all of it is the size)
static OSStatus getTextData(ControlRef c, Size bufferSize, void* buffer, Size* actualSize)
{
	CFStringRef text = copyText(c);
	CFIndex length = 0, capacity = CFStringGetMaximumSizeForEncoding(CFStringGetLength(text), kCFStringEncodingMacRoman) + 1;
	UInt8* bytes = malloc(capacity);

	if (!bytes)
	{
		CFRelease(text);
		return memFullErr;
	}
	if (CFStringGetBytes(text, CFRangeMake(0, CFStringGetLength(text)), kCFStringEncodingMacRoman, '?', false, bytes, capacity, &length) <= 0)
		length = 0;
	if (actualSize)
		*actualSize = (Size) length;
	if (buffer && bufferSize > 0)
		memcpy(buffer, bytes, length < bufferSize ? length : bufferSize);
	free(bytes);
	CFRelease(text);
	return noErr;
}

// The CFString tags: a reference the caller releases
static OSStatus copyTextData(ControlRef c, Size bufferSize, void* buffer, Size* actualSize)
{
	CFStringRef text = copyText(c);
	OSStatus status = copyData(&text, sizeof(text), bufferSize, buffer, actualSize);

	if (status != noErr || !buffer)
		CFRelease(text);
	return status;
}

static OSStatus setTextData(ControlRef c, const void* bytes, Size size)
{
	CFStringRef text = CFStringCreateWithBytes(NULL, bytes ? bytes : (const UInt8*) "", size, kCFStringEncodingMacRoman, false);
	OSStatus status = SetControlTitleWithCFString(c, text);

	if (text)
		CFRelease(text);
	return status;
}

static OSStatus checkPart(ControlRef c, ControlPartCode part)
{
	return part == kControlEntireControl ? noErr : errDataNotSupported;
}

#ifndef __LP64__
struct BevelDataTag
{
	ResType tag;
	size_t offset, size;
};

#define BEVEL_TAG(tag, field) { tag, offsetof(struct OpaqueControlRef, field), sizeof(((ControlRef) 0)->field) }
static const struct BevelDataTag kBevelDataTags[] = {
	BEVEL_TAG(kControlBevelButtonTransformTag, bevelTransform),
	BEVEL_TAG(kControlBevelButtonTextAlignTag, bevelTextAlign),
	BEVEL_TAG(kControlBevelButtonTextOffsetTag, bevelTextOffset),
	BEVEL_TAG(kControlBevelButtonGraphicAlignTag, bevelGraphicAlign),
	BEVEL_TAG(kControlBevelButtonGraphicOffsetTag, bevelGraphicOffset),
	BEVEL_TAG(kControlBevelButtonTextPlaceTag, bevelTextPlace),
};
#undef BEVEL_TAG

static const struct BevelDataTag* bevelDataTag(ResType tag)
{
	for (size_t i = 0; i < sizeof(kBevelDataTags) / sizeof(kBevelDataTags[0]); i++)
	{
		if (kBevelDataTags[i].tag == tag)
			return &kBevelDataTags[i];
	}
	return NULL;
}

static OSStatus setExtraData(ControlRef c, ControlPartCode part, ResType tag, Size size, const void* data)
{
	switch (c->cls)
	{
		case kClassTabs:
		{
			if (tag != kControlTabInfoTag && tag != kControlTabEnabledFlagTag)
				break;
			if (part < 1 || part > c->tabCount)
				return errInvalidPartCode;

			struct TabEntry* tab = &c->tabs[part - 1];

			if (tag == kControlTabEnabledFlagTag)
			{
				if (size != sizeof(Boolean))
					return errDataSizeMismatch;
				tab->enabled = *(const Boolean*) data != 0;
			}
			else
			{
				CFStringRef name = NULL;

				if (size < (Size) sizeof(SInt16))
					return errDataSizeMismatch;
				if (*(const SInt16*) data == kControlTabInfoVersionOne)
				{
					const ControlTabInfoRecV1* info = data;

					if (size != sizeof(*info))
						return errDataSizeMismatch;
					tab->iconSuiteID = info->iconSuiteID;
					if (info->name)
						name = CFStringCreateCopy(NULL, info->name);
				}
				else
				{
					const ControlTabInfoRec* info = data;

					if (size != sizeof(*info))
						return errDataSizeMismatch;
					tab->iconSuiteID = info->iconSuiteID;
					name = CFStringCreateWithPascalString(NULL, info->name, kCFStringEncodingMacRoman);
				}
				if (tab->name)
					CFRelease(tab->name);
				tab->name = name;
			}
			changed(c);
			return noErr;
		}
		case kClassLittleArrows:
			if (tag != kControlLittleArrowsIncrementValueTag)
				break;
			if (size != sizeof(SInt32))
				return errDataSizeMismatch;
			c->increment = *(const SInt32*) data;
			return noErr;
		case kClassChasingArrows:
			if (tag != kControlChasingArrowsAnimatingTag)
				break;
			if (size != sizeof(Boolean))
				return errDataSizeMismatch;
			c->animating = *(const Boolean*) data != 0;
			return noErr;
		case kClassClock:
			if (tag != kControlClockLongDateTag)
				break;
			if (size != sizeof(LongDateRec))
				return errDataSizeMismatch;
			LongDateToSeconds(data, &c->clockTime);
			valueChanged(c);
			return noErr;
		case kClassImageWell:
		case kClassRoundButton:
			if (tag == kControlImageWellContentTag)
			{
				if (size != sizeof(ControlButtonContentInfo))
					return errDataSizeMismatch;
				c->content = *(const ControlButtonContentInfo*) data;
				changed(c);
				return noErr;
			}
			if (c->cls != kClassImageWell)
				break;
			if (tag == kControlImageWellTransformTag)
			{
				if (size != sizeof(SInt16))
					return errDataSizeMismatch;
				c->wellTransform = *(const SInt16*) data;
				return noErr;
			}
			if (tag == kControlImageWellIsDragDestinationTag)
			{
				if (size != sizeof(Boolean))
					return errDataSizeMismatch;
				c->wellDragDestination = *(const Boolean*) data != 0;
				return noErr;
			}
			break;
		default:
			break;
	}
	return errDataNotSupported;
}

static OSStatus getExtraData(ControlRef c, ControlPartCode part, ResType tag, Size bufferSize, void* buffer, Size* actualSize)
{
	switch (c->cls)
	{
		case kClassTabs:
		{
			if (tag == kControlTabContentRectTag)
			{
				// the inside of the pane, in the window's coordinates
				CGRect frame = windowFrame(c);
				CGRect pane = CGRectOffset(CGRectInset(tabPaneRect(c), 2, 2), frame.origin.x - c->boundsOrigin.x,
					frame.origin.y - c->boundsOrigin.y);
				Rect content;

				rectToQD(pane, &content);
				return copyData(&content, sizeof(content), bufferSize, buffer, actualSize);
			}
			if (tag != kControlTabInfoTag && tag != kControlTabEnabledFlagTag)
				break;
			if (part < 1 || part > c->tabCount)
				return errInvalidPartCode;

			const struct TabEntry* tab = &c->tabs[part - 1];

			if (tag == kControlTabEnabledFlagTag)
			{
				Boolean enabled = tab->enabled;

				return copyData(&enabled, sizeof(enabled), bufferSize, buffer, actualSize);
			}
			// The caller says in the version which record it has; the CFString of version 1 is the caller's to release
			if (!buffer || bufferSize < (Size) sizeof(SInt16))
			{
				if (actualSize)
					*actualSize = sizeof(ControlTabInfoRec);
				return buffer ? errDataSizeMismatch : noErr;
			}
			if (*(const SInt16*) buffer == kControlTabInfoVersionOne)
			{
				ControlTabInfoRecV1 info = { kControlTabInfoVersionOne, tab->iconSuiteID,
					tab->name ? CFStringCreateCopy(NULL, tab->name) : NULL };
				OSStatus status = copyData(&info, sizeof(info), bufferSize, buffer, actualSize);

				if (status != noErr && info.name)
					CFRelease(info.name);
				return status;
			}
			else
			{
				ControlTabInfoRec info;

				memset(&info, 0, sizeof(info));
				info.version = kControlTabInfoVersionZero;
				info.iconSuiteID = tab->iconSuiteID;
				if (tab->name)
					CFStringGetPascalString(tab->name, info.name, sizeof(info.name), kCFStringEncodingMacRoman);
				return copyData(&info, sizeof(info), bufferSize, buffer, actualSize);
			}
		}
		case kClassLittleArrows:
			if (tag == kControlLittleArrowsIncrementValueTag)
				return copyData(&c->increment, sizeof(c->increment), bufferSize, buffer, actualSize);
			break;
		case kClassChasingArrows:
			if (tag == kControlChasingArrowsAnimatingTag)
			{
				Boolean animating = c->animating;

				return copyData(&animating, sizeof(animating), bufferSize, buffer, actualSize);
			}
			break;
		case kClassClock:
			if (tag == kControlClockLongDateTag)
			{
				LongDateTime time = c->clockTime;
				LongDateRec date;

				LongSecondsToDate(&time, &date);
				return copyData(&date, sizeof(date), bufferSize, buffer, actualSize);
			}
			break;
		case kClassImageWell:
		case kClassRoundButton:
			if (tag == kControlImageWellContentTag)
				return copyData(&c->content, sizeof(c->content), bufferSize, buffer, actualSize);
			if (c->cls == kClassImageWell && tag == kControlImageWellTransformTag)
				return copyData(&c->wellTransform, sizeof(c->wellTransform), bufferSize, buffer, actualSize);
			if (c->cls == kClassImageWell && tag == kControlImageWellIsDragDestinationTag)
			{
				Boolean destination = c->wellDragDestination;

				return copyData(&destination, sizeof(destination), bufferSize, buffer, actualSize);
			}
			break;
		case kClassListBox:
			if (tag == kControlListBoxListHandleTag)
				return copyData(&c->list, sizeof(c->list), bufferSize, buffer, actualSize);
			if (tag == kControlListBoxDoubleClickTag)
			{
				Boolean twice = c->listDoubleClick;

				return copyData(&twice, sizeof(twice), bufferSize, buffer, actualSize);
			}
			break;
		default:
			break;
	}
	return errDataNotSupported;
}
#endif

#ifndef __LP64__
// Where a user pane keeps the function of a tag, or NULL for a tag that names none
static void** userPaneSlot(ControlRef c, ResType tag)
{
	switch (tag)
	{
		case kControlUserPaneDrawProcTag: return (void**) &c->paneDraw;
		case kControlUserPaneHitTestProcTag: return (void**) &c->paneHitTest;
		case kControlUserPaneTrackingProcTag: return (void**) &c->paneTracking;
		case kControlUserPaneIdleProcTag: return (void**) &c->paneIdle;
		case kControlUserPaneKeyDownProcTag: return (void**) &c->paneKeyDown;
		case kControlUserPaneActivateProcTag: return (void**) &c->paneActivate;
		case kControlUserPaneFocusProcTag: return (void**) &c->paneFocus;
		case kControlUserPaneBackgroundProcTag: return (void**) &c->paneBackground;
		default: return NULL;
	}
}

// The universal procedure pointers of the user pane functions are the functions themselves
ControlUserPaneDrawUPP NewControlUserPaneDrawUPP(ControlUserPaneDrawProcPtr userRoutine) { return userRoutine; }
ControlUserPaneHitTestUPP NewControlUserPaneHitTestUPP(ControlUserPaneHitTestProcPtr userRoutine) { return userRoutine; }
ControlUserPaneTrackingUPP NewControlUserPaneTrackingUPP(ControlUserPaneTrackingProcPtr userRoutine) { return userRoutine; }
ControlUserPaneIdleUPP NewControlUserPaneIdleUPP(ControlUserPaneIdleProcPtr userRoutine) { return userRoutine; }
ControlUserPaneKeyDownUPP NewControlUserPaneKeyDownUPP(ControlUserPaneKeyDownProcPtr userRoutine) { return userRoutine; }
ControlUserPaneActivateUPP NewControlUserPaneActivateUPP(ControlUserPaneActivateProcPtr userRoutine) { return userRoutine; }
ControlUserPaneFocusUPP NewControlUserPaneFocusUPP(ControlUserPaneFocusProcPtr userRoutine) { return userRoutine; }
ControlUserPaneBackgroundUPP NewControlUserPaneBackgroundUPP(ControlUserPaneBackgroundProcPtr userRoutine) { return userRoutine; }
void DisposeControlUserPaneDrawUPP(ControlUserPaneDrawUPP userUPP) { (void) userUPP; }
void DisposeControlUserPaneHitTestUPP(ControlUserPaneHitTestUPP userUPP) { (void) userUPP; }
void DisposeControlUserPaneTrackingUPP(ControlUserPaneTrackingUPP userUPP) { (void) userUPP; }
void DisposeControlUserPaneIdleUPP(ControlUserPaneIdleUPP userUPP) { (void) userUPP; }
void DisposeControlUserPaneKeyDownUPP(ControlUserPaneKeyDownUPP userUPP) { (void) userUPP; }
void DisposeControlUserPaneActivateUPP(ControlUserPaneActivateUPP userUPP) { (void) userUPP; }
void DisposeControlUserPaneFocusUPP(ControlUserPaneFocusUPP userUPP) { (void) userUPP; }
void DisposeControlUserPaneBackgroundUPP(ControlUserPaneBackgroundUPP userUPP) { (void) userUPP; }
void InvokeControlUserPaneDrawUPP(ControlRef control, SInt16 part, ControlUserPaneDrawUPP userUPP) { userUPP(control, part); }
ControlPartCode InvokeControlUserPaneHitTestUPP(ControlRef control, Point where, ControlUserPaneHitTestUPP userUPP)
{
	return userUPP(control, where);
}
ControlPartCode InvokeControlUserPaneTrackingUPP(ControlRef control, Point startPt, ControlActionUPP actionProc, ControlUserPaneTrackingUPP userUPP)
{
	return userUPP(control, startPt, actionProc);
}
void InvokeControlUserPaneIdleUPP(ControlRef control, ControlUserPaneIdleUPP userUPP) { userUPP(control); }
ControlPartCode InvokeControlUserPaneKeyDownUPP(ControlRef control, SInt16 keyCode, SInt16 charCode, SInt16 modifiers,
	ControlUserPaneKeyDownUPP userUPP)
{
	return userUPP(control, keyCode, charCode, modifiers);
}
void InvokeControlUserPaneActivateUPP(ControlRef control, Boolean activating, ControlUserPaneActivateUPP userUPP)
{
	userUPP(control, activating);
}
ControlPartCode InvokeControlUserPaneFocusUPP(ControlRef control, ControlFocusPart action, ControlUserPaneFocusUPP userUPP)
{
	return userUPP(control, action);
}
void InvokeControlUserPaneBackgroundUPP(ControlRef control, ControlBackgroundPtr info, ControlUserPaneBackgroundUPP userUPP)
{
	userUPP(control, info);
}
#endif

#ifndef __LP64__
static OSStatus animateScrollingText(ControlRef c, Boolean enabled);
static OSStatus setScrollingTextResource(ControlRef c, SInt16 resourceID);

static void* scrollingTag(ControlRef c, ResType tag, Size* size)
{
	switch (tag)
	{
		case kControlScrollTextBoxDelayBeforeAutoScrollTag:
			*size = sizeof(c->scrollDelay);
			return &c->scrollDelay;
		case kControlScrollTextBoxDelayBetweenAutoScrollTag:
			*size = sizeof(c->scrollInterval);
			return &c->scrollInterval;
		case kControlScrollTextBoxAutoScrollAmountTag:
			*size = sizeof(c->scrollAmount);
			return &c->scrollAmount;
		case kControlScrollTextBoxContentsTag:
			*size = sizeof(c->textResource);
			return &c->textResource;
	}
	return NULL;
}
#endif

OSStatus SetControlData(ControlRef inControl, ControlPartCode inPart, ResType inTagName, Size inSize, const void* inData)
{
	if (!isControl(inControl) || (inSize && !inData))
		return paramErr;

	ControlRef c = inControl;

#ifndef __LP64__
	if (c->cls == kClassPopupButton && inTagName == kControlPopupButtonMenuRefTag)
	{
		if (inSize != sizeof(MenuRef))
			return errDataSizeMismatch;
		MenuRef menu;
		memcpy(&menu, inData, sizeof(menu));
		if (menu && !IsValidMenu(menu))
			return paramErr;
		if (c->menu != menu)
			SetControlPopupMenuHandle(c, menu);
		return noErr;
	}
	if (c->cls == kClassGroupBox && c->kindOverride == kControlKindPopupGroupBox && c->groupTitle &&
	    inTagName == kControlGroupBoxMenuRefTag)
		return SetControlData(c->groupTitle, inPart, kControlPopupButtonMenuRefTag, inSize, inData);
	if (c->cls == kClassScrollingText)
	{
		Size expected;
		void* field = scrollingTag(c, inTagName, &expected);

		if (inTagName == kControlScrollTextBoxAnimatingTag)
			return inSize == sizeof(Boolean) ? animateScrollingText(c, *(const Boolean*) inData) : errDataSizeMismatch;
		if (field)
		{
			if (inSize != expected)
				return errDataSizeMismatch;
			if (inTagName == kControlScrollTextBoxContentsTag)
				return setScrollingTextResource(c, *(const SInt16*) inData);
			memcpy(field, inData, expected);
			return c->scrollTimer ? animateScrollingText(c, true) : noErr;
		}
	}
#endif

	switch (inTagName)
	{
		case kControlKindTag:
			return errDataNotSupported;
		case kControlSizeTag:
			if (inSize != sizeof(ControlSize))
				return errDataSizeMismatch;
			c->size = *(const ControlSize*) inData;
			changed(c);
			return noErr;
		case kControlFontStyleTag:
			if (inSize != sizeof(ControlFontStyleRec))
				return errDataSizeMismatch;
			c->fontStyle = *(const ControlFontStyleRec*) inData;
			c->hasFontStyle = true;
			changed(c);
			return noErr;
		default:
			break;
	}
#ifndef __LP64__
	if (c->cls == kClassUserPane)
	{
		void** slot = userPaneSlot(c, inTagName);

		if (slot)
		{
			if (inSize != sizeof(void*))
				return errDataSizeMismatch;
			memcpy(slot, inData, sizeof(void*));
			if (inTagName == kControlUserPaneDrawProcTag)
				changed(c);
			return noErr;
		}
	}
#endif
	switch (c->cls)
	{
		case kClassBevelButton:
			if (inTagName == kControlBevelButtonMenuValueTag)
			{
				if (inSize != sizeof(SInt16))
					return errDataSizeMismatch;
				c->menuValue = *(const SInt16*) inData;
				changed(c);
				return noErr;
			}
			if (inTagName == kControlBevelButtonMenuRefTag)
			{
				if (inSize != sizeof(MenuRef))
					return errDataSizeMismatch;
				if (c->menu && c->menuOwned)
					CFRelease((CFTypeRef) c->menu);
				c->menu = *(MenuRef const*) inData;
				c->menuOwned = false;
				changed(c);
				return noErr;
			}
			if (inTagName == kControlBevelButtonContentTag)
			{
				if (inSize != sizeof(ControlButtonContentInfo))
					return errDataSizeMismatch;
				c->content = *(const ControlButtonContentInfo*) inData;
				changed(c);
				return noErr;
			}
#ifndef __LP64__
			{
				const struct BevelDataTag* tag = bevelDataTag(inTagName);

				if (tag)
				{
					if (inSize != (Size) tag->size)
						return errDataSizeMismatch;
					memcpy((char*) c + tag->offset, inData, tag->size);
					changed(c);
					return noErr;
				}
			}
#endif
			if (inTagName == kControlBevelButtonCenterPopupGlyphTag || inTagName == kControlBevelButtonMenuDelayTag ||
				inTagName == kControlBevelButtonScaleIconTag)
				return noErr;
			break;
		case kClassDisclosureTriangle:
			if (inTagName != kControlTriangleLastValueTag)
				break;
			if (inPart != kControlEntireControl)
				return errInvalidPartCode;
			if (inSize != sizeof(SInt16))
				return errDataSizeMismatch;
			c->disclosureLastValue = *(const SInt16*) inData;
			return noErr;
		case kClassStaticText:
			if (inTagName == kControlStaticTextCFStringTag)
			{
				if (inSize != sizeof(CFStringRef))
					return errDataSizeMismatch;
				return SetControlTitleWithCFString(c, *(const CFStringRef*) inData);
			}
			if (inTagName == kControlStaticTextTextTag)
				return setTextData(c, inData, inSize);
			if (inTagName == kControlStaticTextTruncTag || inTagName == kControlStaticTextTextHeightTag)
				return noErr;
			break;
		case kClassEditText:
			if (inTagName == kControlEditTextCFStringTag || inTagName == kControlEditTextPasswordCFStringTag)
			{
				if (inSize != sizeof(CFStringRef))
					return errDataSizeMismatch;
				return SetControlTitleWithCFString(c, *(const CFStringRef*) inData);
			}
			if (inTagName == kControlEditTextTextTag || inTagName == kControlEditTextPasswordTag)
				return setTextData(c, inData, inSize);
			if (inTagName == kControlEditTextSelectionTag)
			{
				const ControlEditTextSelectionRec* selection = inData;

				if (inSize != sizeof(ControlEditTextSelectionRec))
					return errDataSizeMismatch;
				if (c->textOwner && c->textOwner->setSelection)
					return c->textOwner->setSelection(c, selection->selStart, selection->selEnd, c->textOwnerRef);
				c->selStart = selection->selStart;
				c->selEnd = selection->selEnd;
				changed(c);
				return noErr;
			}
			break;
		case kClassPicture:
			if (inTagName == kControlPictureHandleTag)
			{
				if (inSize != sizeof(Handle))
					return errDataSizeMismatch;
				c->content.contentType = kControlContentPictHandle;
				c->content.u.picture = *(Handle const*) inData;
				changed(c);
				return noErr;
			}
			if (inTagName == kControlIconContentTag)
			{
				if (inSize != sizeof(ControlButtonContentInfo))
					return errDataSizeMismatch;
				c->content = *(const ControlButtonContentInfo*) inData;
				changed(c);
				return noErr;
			}
			break;
		case kClassIcon:
			if (inTagName == kControlIconContentTag)
			{
				if (inSize != sizeof(ControlButtonContentInfo))
					return errDataSizeMismatch;
				c->content = *(const ControlButtonContentInfo*) inData;
				changed(c);
				return noErr;
			}
			if (inTagName == kControlIconResourceIDTag)
			{
				if (inSize != sizeof(SInt16))
					return errDataSizeMismatch;
				c->content.contentType = kControlContentIconSuiteRes;
				c->content.u.resID = *(const SInt16*) inData;
				changed(c);
				return noErr;
			}
			if (inTagName == kControlIconTransformTag || inTagName == kControlIconAlignmentTag)
				return noErr;
			break;
		case kClassScrollBar:
			if (inTagName == kControlScrollBarShowsArrowsTag)
			{
				if (inSize != sizeof(Boolean))
					return errDataSizeMismatch;
				c->showsArrows = *(const Boolean*) inData != 0;
				changed(c);
				return noErr;
			}
			break;
		default:
#ifndef __LP64__
			return setExtraData(c, inPart, inTagName, inSize, inData);
#else
			break;
#endif
	}
	(void) inPart;
	return errDataNotSupported;
}

OSStatus GetControlData(ControlRef inControl, ControlPartCode inPart, ResType inTagName, Size inBufferSize, void* inBuffer, Size* outActualSize)
{
	if (!isControl(inControl))
		return paramErr;

	ControlRef c = inControl;

#ifndef __LP64__
	if (c->cls == kClassPopupButton && inTagName == kControlPopupButtonMenuRefTag)
		return copyData(&c->menu, sizeof(c->menu), inBufferSize, inBuffer, outActualSize);
	if (c->cls == kClassGroupBox)
	{
		if (inTagName == kControlGroupBoxMenuRefTag && c->kindOverride == kControlKindPopupGroupBox && c->groupTitle)
			return GetControlData(c->groupTitle, inPart, kControlPopupButtonMenuRefTag, inBufferSize, inBuffer, outActualSize);
		if (inTagName == kControlGroupBoxTitleRectTag || inTagName == kControlGroupBoxFrameRectTag)
		{
			CGRect bounds = localRect(c);
			Rect rect;
			if (inTagName == kControlGroupBoxTitleRectTag)
				bounds = c->groupTitle ? c->groupTitle->frame :
					CGRectMake(12, 0, MAX(0, bounds.size.width - 24), c->title ? 16 : 0);
			else if (c->title || c->groupTitle)
			{
				bounds.origin.y += 8;
				bounds.size.height = MAX(0, bounds.size.height - 8);
			}
			rectToQD(bounds, &rect);
			return copyData(&rect, sizeof(rect), inBufferSize, inBuffer, outActualSize);
		}
	}
	if (c->cls == kClassScrollingText)
	{
		Size size;
		void* field = scrollingTag(c, inTagName, &size);
		if (field)
			return copyData(field, size, inBufferSize, inBuffer, outActualSize);
		if (inTagName == kControlScrollTextBoxAnimatingTag)
		{
			Boolean enabled = c->scrollTimer != NULL;
			return copyData(&enabled, sizeof(enabled), inBufferSize, inBuffer, outActualSize);
		}
	}
#endif

	switch (inTagName)
	{
		case kControlKindTag:
		{
			ControlKind kind;

			GetControlKind(c, &kind);
			return copyData(&kind, sizeof(kind), inBufferSize, inBuffer, outActualSize);
		}
		case kControlSizeTag:
			return copyData(&c->size, sizeof(ControlSize), inBufferSize, inBuffer, outActualSize);
		case kControlFontStyleTag:
			return copyData(&c->fontStyle, sizeof(ControlFontStyleRec), inBufferSize, inBuffer, outActualSize);
		default:
			break;
	}
#ifndef __LP64__
	if (c->cls == kClassUserPane)
	{
		void** slot = userPaneSlot(c, inTagName);

		if (slot)
			return copyData(slot, sizeof(void*), inBufferSize, inBuffer, outActualSize);
	}
#endif
	switch (c->cls)
	{
		case kClassBevelButton:
			if (inTagName == kControlBevelButtonMenuValueTag)
				return copyData(&c->menuValue, sizeof(SInt16), inBufferSize, inBuffer, outActualSize);
			if (inTagName == kControlBevelButtonMenuRefTag && c->menu)
				return copyData(&c->menu, sizeof(MenuRef), inBufferSize, inBuffer, outActualSize);
			if (inTagName == kControlBevelButtonContentTag)
				return copyData(&c->content, sizeof(ControlButtonContentInfo), inBufferSize, inBuffer, outActualSize);
#ifndef __LP64__
			{
				const struct BevelDataTag* tag = bevelDataTag(inTagName);

				if (tag)
				{
					return copyData((char*) c + tag->offset, tag->size, inBufferSize, inBuffer, outActualSize);
				}
			}
#endif
			break;
		case kClassDisclosureTriangle:
			if (inTagName == kControlTriangleLastValueTag && inPart == kControlEntireControl)
				return copyData(&c->disclosureLastValue, sizeof(c->disclosureLastValue), inBufferSize, inBuffer, outActualSize);
			break;
		case kClassScrollBar:
			if (inTagName == kControlScrollBarShowsArrowsTag)
			{
				Boolean shows = c->showsArrows;

				return copyData(&shows, sizeof(shows), inBufferSize, inBuffer, outActualSize);
			}
			break;
		case kClassStaticText:
			if (inTagName == kControlStaticTextCFStringTag)
				return copyTextData(c, inBufferSize, inBuffer, outActualSize);
			if (inTagName == kControlStaticTextTextTag)
				return getTextData(c, inBufferSize, inBuffer, outActualSize);
			break;
		case kClassEditText:
			if (inTagName == kControlEditTextCFStringTag || inTagName == kControlEditTextPasswordCFStringTag)
				return copyTextData(c, inBufferSize, inBuffer, outActualSize);
			if (inTagName == kControlEditTextTextTag || inTagName == kControlEditTextPasswordTag)
				return getTextData(c, inBufferSize, inBuffer, outActualSize);
			if (inTagName == kControlEditTextSelectionTag)
			{
				ControlEditTextSelectionRec selection = { c->selStart, c->selEnd };

				if (c->textOwner && c->textOwner->getSelection &&
					c->textOwner->getSelection(c, &selection.selStart, &selection.selEnd, c->textOwnerRef) != noErr)
					return errDataNotSupported;
				return copyData(&selection, sizeof(selection), inBufferSize, inBuffer, outActualSize);
			}
			break;
		case kClassPicture:
			if (inTagName == kControlPictureHandleTag)
			{
				Handle picture = c->content.contentType == kControlContentPictHandle ? c->content.u.picture :
					c->content.contentType == kControlContentPictRes ? GetResource('PICT', c->content.u.resID) : NULL;

				return copyData(&picture, sizeof(picture), inBufferSize, inBuffer, outActualSize);
			}
			if (inTagName == kControlIconContentTag)
				return copyData(&c->content, sizeof(ControlButtonContentInfo), inBufferSize, inBuffer, outActualSize);
			break;
		case kClassIcon:
			if (inTagName == kControlIconContentTag)
				return copyData(&c->content, sizeof(ControlButtonContentInfo), inBufferSize, inBuffer, outActualSize);
			if (inTagName == kControlIconResourceIDTag &&
				(c->content.contentType == kControlContentIconSuiteRes || c->content.contentType == kControlContentCIconRes))
				return copyData(&c->content.u.resID, sizeof(SInt16), inBufferSize, inBuffer, outActualSize);
			break;
		default:
#ifndef __LP64__
			return getExtraData(c, inPart, inTagName, inBufferSize, inBuffer, outActualSize);
#else
			break;
#endif
	}
	(void) inPart;
	return errDataNotSupported;
}

#ifndef __LP64__
OSStatus GetControlDataSize(ControlRef inControl, ControlPartCode inPart, ResType inTagName, Size* outMaxSize)
{
	return GetControlData(inControl, inPart, inTagName, 0, NULL, outMaxSize);
}
#endif

// ------------------------------------------------------------------------------------------------
// Creating
// ------------------------------------------------------------------------------------------------

// Puts a new control in a window (its content), or leaves it loose without one
static OSStatus placeControl(WindowRef window, ControlRef c, const Rect* bounds)
{
	if (!c)
		return memFullErr;
	if (!window)
		return noErr;

	ControlRef container = embeddingRoot(window);

	if (!container)
	{
		disposeTree(c);
		return errNoRootControl;
	}
	// The rectangle is in the window's coordinates
	CGRect parentFrame = windowFrame(container);

	c->frame.origin.x -= parentFrame.origin.x - container->boundsOrigin.x;
	c->frame.origin.y -= parentFrame.origin.y - container->boundsOrigin.y;
	return HIViewAddSubview(container, c);
}

static OSStatus makeControl(WindowRef window, const Rect* bounds, int cls, ControlRef* out, ControlRef* made)
{
	if (!out || !bounds)
		return paramErr;
	*out = NULL;
	if (window && !IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	if (window && !embeddingRoot(window))
		return errNoRootControl;

	ControlRef c = newControl(cls, rectFromQD(bounds));

	if (!c)
		return memFullErr;
	*made = c;
	return noErr;
}

static OSStatus finishControl(WindowRef window, ControlRef c, const Rect* bounds, ControlRef* out)
{
	OSStatus status = placeControl(window, c, bounds);

	if (status == noErr)
		*out = c;
	return status;
}

#ifndef __LP64__
OSStatus _HIControlsCreateDataBrowser(WindowRef window, const Rect* boundsRect, ControlRef* outControl)
{
	ControlRef c;
	OSStatus status;

	if (!outControl)
		return paramErr;
	status = makeControl(window, boundsRect, kClassDataBrowser, outControl, &c);
	if (status != noErr)
		return status;
	return finishControl(window, c, boundsRect, outControl);
}
#endif

static void setTitle(ControlRef c, CFStringRef title)
{
	if (title)
		c->title = CFStringCreateCopy(NULL, title);
}

static OSStatus createBevelButton(WindowRef window, const Rect* boundsRect, CFStringRef title, UInt16 thickness, UInt16 behavior, ControlButtonContentInfoPtr info, SInt16 menuID, UInt16 menuBehavior, UInt16 menuPlacement, ControlRef* outControl)
{
	ControlRef c;
	OSStatus status;

	if (!outControl)
		return paramErr;
	status = makeControl(window, boundsRect, kClassBevelButton, outControl, &c);
	if (status != noErr)
		return status;
	setTitle(c, title);
	c->max = 2;
	c->bevelThickness = thickness;
	c->behavior = behavior;
	c->menuBehavior = menuBehavior;
	c->menuPlacement = menuPlacement;
	c->menuID = menuID;
	if (menuID != 0)
		c->menu = GetMenuHandle(menuID);
	if (c->menu)
		c->menuValue = 1;
	if (info)
		c->content = *info;
	return finishControl(window, c, boundsRect, outControl);
}

OSStatus CreatePushButtonControl(WindowRef window, const Rect* boundsRect, CFStringRef title, ControlRef* outControl)
{
	ControlRef c;
	OSStatus status;

	if (!outControl)
		return paramErr;
	status = makeControl(window, boundsRect, kClassPushButton, outControl, &c);
	if (status != noErr)
		return status;
	setTitle(c, title);
	return finishControl(window, c, boundsRect, outControl);
}

static OSStatus createToggle(int cls, WindowRef window, const Rect* boundsRect, CFStringRef title, SInt32 initialValue, Boolean autoToggle, ControlRef* outControl)
{
	ControlRef c;
	OSStatus status;

	if (!outControl)
		return paramErr;
	status = makeControl(window, boundsRect, cls, outControl, &c);
	if (status != noErr)
		return status;
	setTitle(c, title);
	c->max = 2;
	c->value = initialValue;
	c->autoToggle = autoToggle;
	c->varCode = cls == kClassRadioButton ? 2 : 1;  // checkBoxProc and radioButProc; pushButProc is 0
	return finishControl(window, c, boundsRect, outControl);
}

// A disclosure triangle: value 0 is closed (pointing right, or left when it was made left-facing), 1 is open (pointing down), and a
// click toggles it when it was made to (Control Manager Reference, CreateDisclosureTriangleControl)
OSStatus CreateDisclosureTriangleControl(WindowRef window, const Rect* boundsRect, ControlDisclosureTriangleOrientation orientation, CFStringRef title, SInt32 initialValue, Boolean drawTitle, Boolean autoToggles, ControlRef* outControl)
{
	ControlRef c;
	OSStatus status;

	if (!outControl)
		return paramErr;
	status = makeControl(window, boundsRect, kClassDisclosureTriangle, outControl, &c);
	if (status != noErr)
		return status;
	setTitle(c, title);
	c->min = 0;
	c->max = 1;
	c->value = initialValue ? 1 : 0;
	c->autoToggle = autoToggles;
	c->leftFacing = orientation == kControlDisclosureTrianglePointLeft;
	c->drawTitle = drawTitle;
	c->disclosureLastValue = c->value;
	return finishControl(window, c, boundsRect, outControl);
}

OSStatus CreateCheckBoxControl(WindowRef window, const Rect* boundsRect, CFStringRef title, SInt32 initialValue, Boolean autoToggle, ControlRef* outControl)
{
	return createToggle(kClassCheckBox, window, boundsRect, title, initialValue, autoToggle, outControl);
}

static OSStatus createRadioButton(WindowRef window, const Rect* boundsRect, CFStringRef title, SInt32 initialValue, Boolean autoToggle, ControlRef* outControl)
{
	return createToggle(kClassRadioButton, window, boundsRect, title, initialValue, autoToggle, outControl);
}

static OSStatus createSlider(WindowRef window, const Rect* boundsRect, SInt32 value, SInt32 minimum, SInt32 maximum, ControlSliderOrientation orientation, UInt16 numTickMarks, Boolean liveTracking, ControlActionUPP liveTrackingProc, ControlRef* outControl)
{
	ControlRef c;
	OSStatus status;

	if (!outControl)
		return paramErr;
	status = makeControl(window, boundsRect, kClassSlider, outControl, &c);
	if (status != noErr)
		return status;
	c->min = minimum;
	c->max = maximum;
	c->value = value;
	c->ticks = numTickMarks;
	c->live = liveTracking;
	c->action = liveTrackingProc;
	c->horizontal = (boundsRect->right - boundsRect->left) >= (boundsRect->bottom - boundsRect->top);
	return finishControl(window, c, boundsRect, outControl);
}

static OSStatus createScrollBar(WindowRef window, const Rect* boundsRect, SInt32 value, SInt32 minimum, SInt32 maximum, SInt32 viewSize, Boolean liveTracking, ControlActionUPP liveTrackingProc, ControlRef* outControl)
{
	ControlRef c;
	OSStatus status;

	if (!outControl)
		return paramErr;
	status = makeControl(window, boundsRect, kClassScrollBar, outControl, &c);
	if (status != noErr)
		return status;
	c->min = minimum;
	c->max = maximum;
	c->value = value;
	c->viewSize = viewSize;
	c->live = liveTracking;
	c->action = liveTrackingProc;
	return finishControl(window, c, boundsRect, outControl);
}

OSStatus CreateStaticTextControl(WindowRef window, const Rect* boundsRect, CFStringRef text, const ControlFontStyleRec* style, ControlRef* outControl)
{
	ControlRef c;
	OSStatus status;

	if (!outControl)
		return paramErr;
	status = makeControl(window, boundsRect, kClassStaticText, outControl, &c);
	if (status != noErr)
		return status;
	setTitle(c, text);
	if (style)
	{
		c->fontStyle = *style;
		c->hasFontStyle = true;
	}
	return finishControl(window, c, boundsRect, outControl);
}

OSStatus CreateEditTextControl(WindowRef window, const Rect* boundsRect, CFStringRef text, Boolean isPassword, Boolean useInlineInput, const ControlFontStyleRec* style, ControlRef* outControl)
{
	ControlRef c;
	OSStatus status;

	if (!outControl)
		return paramErr;
	status = makeControl(window, boundsRect, kClassEditText, outControl, &c);
	if (status != noErr)
		return status;
	setTitle(c, text);
	c->password = isPassword != 0;
	if (style)
	{
		c->fontStyle = *style;
		c->hasFontStyle = true;
	}
	return finishControl(window, c, boundsRect, outControl);
}

static OSStatus createContentControl(int cls, WindowRef window, const Rect* boundsRect, const ControlButtonContentInfo* content, ControlRef* outControl)
{
	ControlRef c;
	OSStatus status;

	if (!outControl)
		return paramErr;
	status = makeControl(window, boundsRect, cls, outControl, &c);
	if (status != noErr)
		return status;
	if (content)
		c->content = *content;
	return finishControl(window, c, boundsRect, outControl);
}

OSStatus CreatePictureControl(WindowRef window, const Rect* boundsRect, const ControlButtonContentInfo* content, Boolean dontTrack, ControlRef* outControl)
{
	return createContentControl(kClassPicture, window, boundsRect, content, outControl);
}

OSStatus CreateIconControl(WindowRef window, const Rect* boundsRect, const ControlButtonContentInfo* icon, Boolean dontTrack, ControlRef* outControl)
{
	return createContentControl(kClassIcon, window, boundsRect, icon, outControl);
}

static OSStatus createGroupBox(WindowRef window, const Rect* boundsRect, CFStringRef title, Boolean primary, ControlRef* outControl)
{
	ControlRef c;
	OSStatus status;

	if (!outControl)
		return paramErr;
	status = makeControl(window, boundsRect, kClassGroupBox, outControl, &c);
	if (status != noErr)
		return status;
	setTitle(c, title);
	c->primary = primary;
	return finishControl(window, c, boundsRect, outControl);
}

static OSStatus createSeparator(WindowRef window, const Rect* boundsRect, ControlRef* outControl)
{
	ControlRef c;
	OSStatus status;

	if (!outControl)
		return paramErr;
	status = makeControl(window, boundsRect, kClassSeparator, outControl, &c);
	if (status != noErr)
		return status;
	return finishControl(window, c, boundsRect, outControl);
}

static OSStatus createUserPane(WindowRef window, const Rect* boundsRect, UInt32 features, ControlRef* outControl)
{
	ControlRef c;
	OSStatus status;

	if (!outControl)
		return paramErr;
	status = makeControl(window, boundsRect, kClassUserPane, outControl, &c);
	if (status != noErr)
		return status;
	c->features = features;
	return finishControl(window, c, boundsRect, outControl);
}

static OSStatus createPopupButton(WindowRef window, const Rect* boundsRect, CFStringRef title, SInt16 menuID, Boolean variableWidth, SInt16 titleWidth, SInt16 titleJustification, UInt8 titleStyle, ControlRef* outControl)
{
	ControlRef c;
	OSStatus status;

	if (!outControl)
		return paramErr;
	status = makeControl(window, boundsRect, kClassPopupButton, outControl, &c);
	if (status != noErr)
		return status;
	setTitle(c, title);
	c->menuID = menuID;
	if (menuID != 0)
		c->menu = GetMenuHandle(menuID);
	c->value = c->menu ? 1 : 0;
	c->min = 0;
	c->max = c->menu ? CountMenuItems(c->menu) : 0;
	c->popupTitleWidth = titleWidth;
	c->popupTitleJust = titleJustification;
	return finishControl(window, c, boundsRect, outControl);
}

static OSStatus createProgressBar(WindowRef window, const Rect* boundsRect, SInt32 value, SInt32 minimum, SInt32 maximum, Boolean indeterminate, ControlRef* outControl)
{
	ControlRef c;
	OSStatus status;

	if (!outControl)
		return paramErr;
	status = makeControl(window, boundsRect, kClassProgressBar, outControl, &c);
	if (status != noErr)
		return status;
	c->min = minimum;
	c->max = maximum;
	c->value = value;
	c->indeterminate = indeterminate;
	return finishControl(window, c, boundsRect, outControl);
}

#if !__LP64__
OSStatus CreateRelevanceBarControl(WindowRef window, const Rect* boundsRect, SInt32 value, SInt32 minimum, SInt32 maximum, ControlRef* outControl)
{
	if (minimum > maximum)
		return paramErr;
	ControlRef control;
	OSStatus status = makeControl(window, boundsRect, kClassRelevanceBar, outControl, &control);

	if (status != noErr)
		return status;
	control->horizontal = true;
	control->min = minimum;
	control->max = maximum;
	control->value = value < minimum ? minimum : value > maximum ? maximum : value;
	return finishControl(window, control, boundsRect, outControl);
}
#endif


#ifndef __LP64__
OSStatus CreateBevelButtonControl(WindowRef window, const Rect* boundsRect, CFStringRef title, UInt16 thickness, UInt16 behavior, ControlButtonContentInfoPtr info, SInt16 menuID, UInt16 menuBehavior, UInt16 menuPlacement, ControlRef* outControl)
{
	return createBevelButton(window, boundsRect, title, thickness, behavior, info, menuID, menuBehavior, menuPlacement, outControl);
}

#ifndef __LP64__
static OSStatus groupTitleChanged(EventHandlerCallRef call, EventRef event, void* context)
{
	ControlRef group = context, title = group->groupTitle;

	if (GetEventKind(event) == kEventControlDispose)
		group->groupTitle = NULL;
	else if (group->value != title->value)
	{
		group->value = title->value;
		valueChanged(group);
	}
	return eventNotHandledErr;
}

static OSStatus finishTitledGroup(ControlRef group, ControlRef title, ControlRef* outControl)
{
	static const EventTypeSpec events[] = {
		{ kEventClassControl, kEventControlValueFieldChanged },
		{ kEventClassControl, kEventControlDispose }
	};
	OSStatus status = HIViewAddSubview(group, title);

	if (status == noErr)
		status = InstallEventHandler(title->target, groupTitleChanged, sizeof(events) / sizeof(events[0]), events, group,
			&group->groupTitleHandler);
	if (status == noErr)
	{
		group->groupTitle = title;
		group->value = title->value;
		group->min = title->min;
		group->max = title->max;
		*outControl = group;
	}
	return status;
}

OSStatus CreateCheckGroupBoxControl(WindowRef window, const Rect* boundsRect, CFStringRef title, SInt32 initialValue,
	Boolean primary, Boolean autoToggle, ControlRef* outControl)
{
	if (!outControl || !boundsRect)
		return paramErr;
	*outControl = NULL;
	ControlRef group, checkbox = NULL;
	OSStatus status = createGroupBox(window, boundsRect, NULL, primary, &group);
	if (status != noErr)
		return status;
	group->kindOverride = kControlKindCheckGroupBox;
	Rect header = { 0, 9, 18, MAX(9, boundsRect->right - boundsRect->left - 9) };

	status = CreateCheckBoxControl(NULL, &header, title, initialValue, autoToggle, &checkbox);
	// QUIRK: a check group box has the maximum 2, the mixed state. Not documented. Evidence: black-box observation on Mac OS X 10.14.4 i386 (tier 2).
	// Test: tests/src/carbon_cb_control_definitions.c
	if (status == noErr)
		checkbox->max = 2;
	if (status == noErr)
		status = finishTitledGroup(group, checkbox, outControl);
	if (status != noErr)
	{
		if (checkbox && !checkbox->parent)
			DisposeControl(checkbox);
		DisposeControl(group);
	}
	return status;
}

OSStatus CreatePopupGroupBoxControl(WindowRef window, const Rect* boundsRect, CFStringRef title, Boolean primary,
	SInt16 menuID, Boolean variableWidth, SInt16 titleWidth, SInt16 titleJustification, Style titleStyle, ControlRef* outControl)
{
	if (!outControl || !boundsRect)
		return paramErr;
	*outControl = NULL;
	// (-12345: the menu is the program's to supply later)
	if (menuID != -12345 && !GetMenuHandle(menuID) && !GetResource('MENU', menuID))
		return resNotFound;
	ControlRef group, button = NULL;
	OSStatus status = createGroupBox(window, boundsRect, NULL, primary, &group);
	if (status != noErr)
		return status;
	group->kindOverride = kControlKindPopupGroupBox;
	// (the height of the pop-up button's artwork)
	Rect header = { 0, 9, 22, MAX(9, boundsRect->right - boundsRect->left - 9) };

	status = createPopupButton(NULL, &header, title, menuID, variableWidth, titleWidth, titleJustification, titleStyle, &button);
	if (status == noErr)
		status = finishTitledGroup(group, button, outControl);
	if (status != noErr)
	{
		if (button && !button->parent)
			DisposeControl(button);
		DisposeControl(group);
	}
	return status;
}

OSStatus CreatePopupArrowControl(WindowRef window, const Rect* boundsRect, ControlPopupArrowOrientation orientation,
	ControlPopupArrowSize size, ControlRef* outControl)
{
	if (!outControl || orientation > kControlPopupArrowOrientationSouth || size > kControlPopupArrowSizeSmall)
		return paramErr;
	ControlRef c;
	OSStatus status = makeControl(window, boundsRect, kClassPopupArrow, outControl, &c);

	if (status != noErr)
		return status;
	c->arrowOrientation = orientation;
	c->size = size == kControlPopupArrowSizeSmall ? kControlSizeSmall : kControlSizeNormal;
	return finishControl(window, c, boundsRect, outControl);
}

OSStatus CreatePushButtonWithIconControl(WindowRef window, const Rect* boundsRect, CFStringRef title,
	ControlButtonContentInfo* icon, ControlPushButtonIconAlignment iconAlignment, ControlRef* outControl)
{
	if (!outControl || !icon || (iconAlignment != kControlPushButtonIconOnLeft && iconAlignment != kControlPushButtonIconOnRight))
		return paramErr;
	ControlRef c;
	OSStatus status = makeControl(window, boundsRect, kClassPushButton, outControl, &c);

	if (status != noErr)
		return status;
	setTitle(c, title);
	c->kindOverride = kControlKindPushIconButton;
	c->content = *icon;
	c->iconAlignment = iconAlignment;
	return finishControl(window, c, boundsRect, outControl);
}

OSStatus CreateRadioGroupControl(WindowRef window, const Rect* boundsRect, ControlRef* outControl)
{
	if (!outControl)
		return paramErr;
	ControlRef c;
	OSStatus status = makeControl(window, boundsRect, kClassRadioGroup, outControl, &c);

	if (status != noErr)
		return status;
	c->min = -1;
	c->max = 0;
	return finishControl(window, c, boundsRect, outControl);
}

static void scrollText(EventLoopTimerRef timer, void* context)
{
	ControlRef c = context;
	if (c->textOffset >= c->textHeight)
		return;
	c->textOffset = MIN(c->textHeight, c->textOffset + c->scrollAmount);
	if (c->scrollBar)
		SetControl32BitValue(c->scrollBar, c->textOffset);
	changed(c);
}

static OSStatus animateScrollingText(ControlRef c, Boolean enabled)
{
	if (c->scrollTimer)
	{
		RemoveEventLoopTimer(c->scrollTimer);
		c->scrollTimer = NULL;
	}
	if (!enabled)
		return noErr;
	return InstallEventLoopTimer(GetCurrentEventLoop(), c->scrollDelay / 60.0, MAX(c->scrollInterval, 1) / 60.0,
		scrollText, c, &c->scrollTimer);
}

// The arrows and pages of the box's scroll bar, and its indicator
static void scrollTextBar(ControlRef bar, ControlPartCode part)
{
	ControlRef c = (ControlRef) GetControlReference(bar);
	CGFloat line = sizeFont(c->size) + 3;
	CGFloat page = MAX(line, c->frame.size.height - line);
	SInt32 value = GetControl32BitValue(bar);

	if (part == kControlUpButtonPart)
		value -= line;
	else if (part == kControlDownButtonPart)
		value += line;
	else if (part == kControlPageUpPart)
		value -= page;
	else if (part == kControlPageDownPart)
		value += page;
	SetControl32BitValue(bar, value);
	c->textOffset = GetControl32BitValue(bar);
	changed(c);
}

static OSStatus setScrollingTextResource(ControlRef c, SInt16 resourceID)
{
	Handle resource = GetResource('TEXT', resourceID);
	if (!resource)
		return ResError() ? ResError() : resNotFound;
	CFStringRef text = CFStringCreateWithBytes(NULL, (const UInt8*) *resource, GetHandleSize(resource),
		kCFStringEncodingMacRoman, false);
	ReleaseResource(resource);
	if (!text)
		return memFullErr;
	setTitle(c, text);
	CFRelease(text);
	c->textResource = resourceID;
	c->textOffset = 0;
	if (c->scrollBar)
		SetControl32BitValue(c->scrollBar, 0);
	layoutScrollingText(c);
	changed(c);
	return noErr;
}

OSStatus CreateScrollingTextBoxControl(WindowRef window, const Rect* boundsRect, SInt16 contentResID,
	Boolean autoScroll, UInt32 delayBeforeAutoScroll, UInt32 delayBetweenAutoScroll, UInt16 autoScrollAmount, ControlRef* outControl)
{
	if (!outControl)
		return paramErr;
	ControlRef c;
	OSStatus status = makeControl(window, boundsRect, kClassScrollingText, outControl, &c);

	if (status != noErr)
		return status;
	c->scrollDelay = delayBeforeAutoScroll;
	c->scrollInterval = delayBetweenAutoScroll;
	c->scrollAmount = autoScrollAmount;
	// QUIRK: a missing text resource is no error: the box is empty. Not documented. Evidence: black-box observation on
	// Mac OS X 10.14.4 i386 (tier 2). Test: tests/src/carbon_cb_control_definitions.c
	c->textResource = contentResID;
	status = setScrollingTextResource(c, contentResID);
	if (status == resNotFound)
		status = noErr;
	if (status == noErr)
	{
		Rect bar = { 0, 0, 0, 0 };
		status = CreateScrollBarControl(NULL, &bar, 0, 0, 0, 0, true, NewControlActionUPP(scrollTextBar), &c->scrollBar);
	}
	if (status == noErr)
	{
		SetControlReference(c->scrollBar, (SRefCon) c);
		status = HIViewAddSubview(c, c->scrollBar);
		layoutScrollingText(c);
	}
	if (status == noErr && autoScroll)
		status = animateScrollingText(c, true);
	if (status == noErr)
		status = finishControl(window, c, boundsRect, outControl);
	if (status != noErr && IsValidControlHandle(c))
		disposeTree(c);
	return status;
}
#endif

OSStatus CreateGroupBoxControl(WindowRef window, const Rect* boundsRect, CFStringRef title, Boolean primary, ControlRef* outControl)
{
	return createGroupBox(window, boundsRect, title, primary, outControl);
}

OSStatus CreatePopupButtonControl(WindowRef window, const Rect* boundsRect, CFStringRef title, SInt16 menuID, Boolean variableWidth, SInt16 titleWidth, SInt16 titleJustification, UInt8 titleStyle, ControlRef* outControl)
{
	return createPopupButton(window, boundsRect, title, menuID, variableWidth, titleWidth, titleJustification, titleStyle, outControl);
}

#ifndef __LP64__
// The menu of a pop-up control is replaced; the control does not own it (an application's menu stays the application's)
void SetControlPopupMenuHandle(ControlRef control, struct OpaqueMenuRef* popupMenu)
{
	if (!isControl(control) || control->cls != kClassPopupButton)
		return;
	if (control->menu && control->menuOwned)
		CFRelease((CFTypeRef) control->menu);
	control->menu = popupMenu;
	control->menuOwned = false;
	control->menuID = 0;
	control->min = 0;
	control->max = popupMenu ? CountMenuItems(popupMenu) : 0;
	if (control->value > control->max || (control->value < 1 && control->max > 0))
		control->value = control->max > 0 ? 1 : 0;
	if (control->window)
		_HIWindowInvalidateRect(control->window, windowFrame(control));
}
#endif

OSStatus CreateProgressBarControl(WindowRef window, const Rect* boundsRect, SInt32 value, SInt32 minimum, SInt32 maximum, Boolean indeterminate, ControlRef* outControl)
{
	return createProgressBar(window, boundsRect, value, minimum, maximum, indeterminate, outControl);
}

OSStatus CreateRadioButtonControl(WindowRef window, const Rect* boundsRect, CFStringRef title, SInt32 initialValue, Boolean autoToggle, ControlRef* outControl)
{
	return createRadioButton(window, boundsRect, title, initialValue, autoToggle, outControl);
}

OSStatus CreateScrollBarControl(WindowRef window, const Rect* boundsRect, SInt32 value, SInt32 minimum, SInt32 maximum, SInt32 viewSize, Boolean liveTracking, ControlActionUPP liveTrackingProc, ControlRef* outControl)
{
	return createScrollBar(window, boundsRect, value, minimum, maximum, viewSize, liveTracking, liveTrackingProc, outControl);
}

OSStatus CreateSeparatorControl(WindowRef window, const Rect* boundsRect, ControlRef* outControl)
{
	return createSeparator(window, boundsRect, outControl);
}

OSStatus CreateSliderControl(WindowRef window, const Rect* boundsRect, SInt32 value, SInt32 minimum, SInt32 maximum, ControlSliderOrientation orientation, UInt16 numTickMarks, Boolean liveTracking, ControlActionUPP liveTrackingProc, ControlRef* outControl)
{
	return createSlider(window, boundsRect, value, minimum, maximum, orientation, numTickMarks, liveTracking, liveTrackingProc, outControl);
}

OSStatus CreateUserPaneControl(WindowRef window, const Rect* boundsRect, UInt32 features, ControlRef* outControl)
{
	return createUserPane(window, boundsRect, features, outControl);
}

#endif

#ifndef __LP64__
static void disposeExtraData(ControlRef c)
{
	if (c->list)
	{
		// disposes of the scroll bars too, which are subviews of the list box
		ListHandle list = c->list;

		c->list = NULL;
		LDispose(list);
	}
	for (SInt32 i = 0; i < c->tabCount; i++)
	{
		if (c->tabs[i].name)
			CFRelease(c->tabs[i].name);
	}
	free(c->tabs);
	c->tabs = NULL;
	c->tabCount = 0;
}

static void resizeTabs(ControlRef c, SInt32 count)
{
	if (count < 0)
		count = 0;
	// part codes of tabs end below the indicator part
	if (count > kControlIndicatorPart - 1)
		count = kControlIndicatorPart - 1;
	for (SInt32 i = count; i < c->tabCount; i++)
	{
		if (c->tabs[i].name)
			CFRelease(c->tabs[i].name);
	}
	if (count > c->tabCount)
	{
		struct TabEntry* grown = realloc(c->tabs, count * sizeof(*grown));

		if (!grown)
			return;
		for (SInt32 i = c->tabCount; i < count; i++)
			grown[i] = (struct TabEntry) { NULL, 0, true };
		c->tabs = grown;
	}
	c->tabCount = count;
	if (c->value < 1 && count > 0)
		c->value = 1;
}

// Makes a control of one of these classes, to be set up and then given to finishControl()
#define MAKE_CONTROL(cls) \
	ControlRef c; \
	OSStatus status; \
	if (!outControl) \
		return paramErr; \
	status = makeControl(window, boundsRect, cls, outControl, &c); \
	if (status != noErr) \
		return status

OSStatus CreateTabsControl(WindowRef window, const Rect* boundsRect, ControlTabSize size, ControlTabDirection direction, UInt16 numTabs, const ControlTabEntry* tabArray, ControlRef* outControl)
{
	if (direction > kThemeTabWest || (numTabs && !tabArray))
		return paramErr;
	MAKE_CONTROL(kClassTabs);
	c->size = size;
	c->tabDirection = direction;
	resizeTabs(c, numTabs);
	for (SInt32 i = 0; i < c->tabCount; i++)
	{
		if (tabArray[i].name)
			c->tabs[i].name = CFStringCreateCopy(NULL, tabArray[i].name);
		if (tabArray[i].icon && tabArray[i].icon->contentType == kControlContentIconSuiteRes)
			c->tabs[i].iconSuiteID = tabArray[i].icon->u.resID;
		c->tabs[i].enabled = tabArray[i].enabled != 0;
	}
	c->max = c->tabCount;
	return finishControl(window, c, boundsRect, outControl);
}

OSStatus CreateLittleArrowsControl(WindowRef window, const Rect* boundsRect, SInt32 value, SInt32 minimum, SInt32 maximum, SInt32 increment, ControlRef* outControl)
{
	MAKE_CONTROL(kClassLittleArrows);
	c->value = value;
	c->min = minimum;
	c->max = maximum;
	c->increment = increment;
	return finishControl(window, c, boundsRect, outControl);
}

OSStatus CreateChasingArrowsControl(WindowRef window, const Rect* boundsRect, ControlRef* outControl)
{
	MAKE_CONTROL(kClassChasingArrows);
	c->animating = true;
	return finishControl(window, c, boundsRect, outControl);
}

OSStatus CreatePlacardControl(WindowRef window, const Rect* boundsRect, ControlRef* outControl)
{
	MAKE_CONTROL(kClassPlacard);
	return finishControl(window, c, boundsRect, outControl);
}

OSStatus CreateWindowHeaderControl(WindowRef window, const Rect* boundsRect, Boolean isListHeader, ControlRef* outControl)
{
	MAKE_CONTROL(kClassWindowHeader);
	c->listHeader = isListHeader != 0;
	return finishControl(window, c, boundsRect, outControl);
}

static LongDateTime currentLocalTime(void)
{
	unsigned long seconds = 0;

	GetDateTime(&seconds);
	return (LongDateTime) seconds;
}

OSStatus CreateClockControl(WindowRef window, const Rect* boundsRect, ControlClockType clockType, ControlClockFlags clockFlags, ControlRef* outControl)
{
	if (clockType > kControlClockTypeMonthYear)
		return paramErr;
	MAKE_CONTROL(kClassClock);
	c->clockType = clockType;
	c->clockFlags = clockFlags;
	c->clockTime = currentLocalTime();
	return finishControl(window, c, boundsRect, outControl);
}

OSStatus CreateImageWellControl(WindowRef window, const Rect* boundsRect, const ControlButtonContentInfo* info, ControlRef* outControl)
{
	return createContentControl(kClassImageWell, window, boundsRect, info, outControl);
}

OSStatus CreateRoundButtonControl(WindowRef window, const Rect* boundsRect, ControlRoundButtonSize size, ControlButtonContentInfo* content, ControlRef* outControl)
{
	MAKE_CONTROL(kClassRoundButton);
	c->size = (ControlSize) size;
	if (content)
		c->content = *content;
	return finishControl(window, c, boundsRect, outControl);
}

OSStatus CreateEditUnicodeTextControl(WindowRef window, const Rect* boundsRect, CFStringRef text, Boolean isPassword, const ControlFontStyleRec* style, ControlRef* outControl)
{
	OSStatus status = CreateEditTextControl(window, boundsRect, text, isPassword, true, style, outControl);

	if (status == noErr)
		(*outControl)->unicodeText = true;
	return status;
}

OSStatus CreateListBoxControl(WindowRef window, const Rect* boundsRect, Boolean autoSize, SInt16 numRows, SInt16 numColumns, Boolean horizScroll, Boolean vertScroll, SInt16 cellHeight, SInt16 cellWidth, Boolean hasGrowSpace, const ListDefSpec* listDef, ControlRef* outControl)
{
	enum { kBar = 15 };

	// The list of the List Manager needs a window to be made in
	if (!window || numRows < 0 || numColumns < 0)
		return paramErr;
	MAKE_CONTROL(kClassListBox);
	status = finishControl(window, c, boundsRect, outControl);
	if (status != noErr)
		return status;

	// The bounds hold the frame, the cells and the scroll bars
	Rect view = *boundsRect;
	ListBounds cells = { 0, 0, numRows, numColumns };
	Point cell = { cellHeight, cellWidth };
	ListHandle list = NULL;

	view.top += 1;
	view.left += 1;
	view.right -= vertScroll ? kBar + 1 : 1;
	view.bottom -= horizScroll ? kBar + 1 : 1;
	if (listDef)
		status = CreateCustomList(&view, &cells, cell, listDef, window, true, hasGrowSpace, horizScroll, vertScroll, &list);
	else
	{
		list = LNew(&view, &cells, cell, 0, window, true, hasGrowSpace, horizScroll, vertScroll);
		status = list ? noErr : memFullErr;
	}
	if (status != noErr)
	{
		disposeOne(c);
		*outControl = NULL;
		return status;
	}
	c->list = list;

	ControlRef bars[2] = { GetListVerticalScrollBar(list), GetListHorizontalScrollBar(list) };

	for (int i = 0; i < 2; i++)
	{
		if (!isControl(bars[i]))
			continue;

		CGRect was = windowFrame(bars[i]), box = windowFrame(c);

		HIViewAddSubview(c, bars[i]);
		bars[i]->frame.origin = CGPointMake(was.origin.x - box.origin.x, was.origin.y - box.origin.y);
	}
	if (autoSize)
	{
		// the view is made as high as a whole number of cells
		Point size;

		GetListCellSize(list, &size);
		if (size.v > 0 && view.bottom - view.top >= size.v)
		{
			SInt16 height = (SInt16) ((view.bottom - view.top) / size.v * size.v);

			c->frame.size.height -= view.bottom - view.top - height;
			LSize(view.right - view.left, height, list);
		}
	}
	changed(c);
	return noErr;
}
#undef MAKE_CONTROL
#endif

#ifndef __LP64__
// The pop-up menu control of NewControl and 'CNTL' resources (procID 1008, popupMenuProc, or 400,
// kControlPopupButtonProc, plus the variant bits): the minimum is the menu's ID, the maximum the title's width, the
// value the title's style. The menu is taken from the menu list, or read with GetMenu and put in the hierarchical
// part of the list, as the pop-up CDEF does. The control's value is then the chosen item and its maximum the number
// of items. (Macintosh Toolbox Essentials, 5-28.) The AddResMenu variant is not available (no AppendResMenu here).
enum { kPopupMenuProc = 1008 };

static ControlRef newPopupControl(WindowRef owningWindow, const Rect* boundsRect, CFStringRef title, Boolean initiallyVisible, SInt16 titleStyle, SInt16 menuID, SInt16 titleWidth, SInt16 procID, SInt32 controlReference)
{
	ControlRef c = NULL;

	if (menuID != 0 && !GetMenuHandle(menuID))
	{
		MenuRef menu = GetMenu(menuID);

		if (menu)
			InsertMenu(menu, kInsertHierarchicalMenu);
	}
	if (createPopupButton(owningWindow, boundsRect, title, menuID, (procID & kControlPopupVariableWidthVariant) != 0, titleWidth, (SInt8) (titleStyle & 0xFF), (UInt8) (titleStyle >> 8), &c) != noErr || !c)
		return NULL;
	c->refCon = controlReference;
	if (!initiallyVisible)
		HIViewSetVisible(c, false);
	syncRecord(c);
	return c;
}

// Whether the classic program's resources have the definition function of the definition ID (a 'CDEF' resource), which is then
// registered. The Resource Manager's error is left as it was: the program asked for a control, not for a resource.
static Boolean programDefinition(SInt16 definition)
{
	if (!g_classicControlLoader)
		return false;

	SInt16 resErr = LMGetResErr();
	Boolean found = g_classicControlLoader(definition) != 0;

	LMSetResErr(resErr);
	return found;
}

// The classic control definition IDs (Macintosh Toolbox Essentials, Control Manager: pushButProc 0, checkBoxProc 1, radioButProc 2 and
// scrollBarProc 16, each with 8 added for "use the window's font") name the buttons and the scroll bar; with the Appearance Manager
// present they are the Appearance ones, which every other ID here is. The window's font is what the Appearance controls use anyway.
static SInt16 appearanceProcID(SInt16 procID)
{
	switch (procID & ~kControlUsesOwningWindowsFontVariant)
	{
		case 0: return kControlPushButtonProc;
		case 1: return kControlCheckBoxProc;
		case 2: return kControlRadioButtonProc;
		case 16: return kControlScrollBarProc;
	}
	return procID;
}

// A control whose definition function is the environment's ('CDEF' code): the record is made and filled, the definition function

// A 'tab#' resource: a version word (0), the number of tabs, and for each tab the ID of its icon suite, its name (a Pascal
// string) and six reserved bytes (Control Manager, tab controls)
static void loadTabResource(ControlRef c, SInt16 resourceID)
{
	Size size = 0;
	unsigned char* checked = _HICopyClassicResource('tab#', resourceID, &size);
	Handle h = checked ? NULL : GetResource('tab#', resourceID);

	if (!checked && (!h || !*h))
		return;
	if (!checked)
		size = GetHandleSize(h);

	const UInt8* p = checked ? checked : (const UInt8*) *h;

	if (size >= 4 && p[0] == 0 && p[1] == 0)
	{
		SInt32 count = (SInt16) (p[2] << 8 | p[3]);
		Size at = 4;

		// only the tabs that are whole in the resource
		for (SInt32 i = 0; i < count && at + 3 <= size && at + 3 + p[at + 2] + 6 <= size; i++)
		{
			resizeTabs(c, (UInt16) (i + 1));
			if (c->tabCount != i + 1)
				break;
			c->tabs[i].iconSuiteID = (SInt16) (p[at] << 8 | p[at + 1]);
			if (c->tabs[i].name)
				CFRelease(c->tabs[i].name);
			c->tabs[i].name = CFStringCreateWithPascalString(NULL, p + at + 2, kCFStringEncodingMacRoman);
			c->tabs[i].enabled = true;
			at += 3 + p[at + 2] + 6;
		}
	}
	free(checked);
}

static OSStatus makeDefinitionControl(WindowRef owningWindow, const Rect* boundsRect, ControlDefProcPtr proc, SInt16 variation, CFStringRef title,
	Boolean visible, SInt16 value, SInt16 minimum, SInt16 maximum, SInt32 refCon, ControlRef* out);

// gets initCntl, and a visible control in a shown window is drawn (Macintosh Toolbox Essentials, Control Manager, NewControl)
static ControlRef newCustomControl(WindowRef owningWindow, const Rect* boundsRect, CFStringRef title, Boolean visible, SInt16 value,
	SInt16 minimum, SInt16 maximum, SInt16 procID, SInt32 refCon)
{
	SInt16 definition = (SInt16) (procID >> 4);
	ControlDefProcPtr proc = findDefinition(definition);

	// a 'CDEF' resource of the classic environment registers itself
	if (!proc && g_classicControlLoader && g_classicControlLoader(definition))
		proc = findDefinition(definition);
	if (!proc)
		return NULL;

	ControlRef c;

	return makeDefinitionControl(owningWindow, boundsRect, proc, (SInt16) (procID & 15), title, visible, value, minimum, maximum, refCon, &c) == noErr
		? c : NULL;
}

// A control of a definition function
static OSStatus makeDefinitionControl(WindowRef owningWindow, const Rect* boundsRect, ControlDefProcPtr proc, SInt16 variation, CFStringRef title,
	Boolean visible, SInt16 value, SInt16 minimum, SInt16 maximum, SInt32 refCon, ControlRef* out)
{
	ControlRef c = NULL, placed = NULL;
	OSStatus status = makeControl(owningWindow, boundsRect, kClassCustom, &placed, &c);

	if (status != noErr)
		return status;
	if (!attachRecord(c))
	{
		disposeTree(c);
		return memFullErr;
	}
	c->varCode = variation;
	c->refCon = refCon;
	c->value = value;
	c->min = minimum;
	c->max = maximum;
	c->visible = visible != 0;
	setTitle(c, title);
	if ((status = finishControl(owningWindow, c, boundsRect, &placed)) != noErr)
		return status;
	c->defProc = proc;
	callDefinition(c, initCntl, 0);
	drawCustom(c);
	*out = c;
	return noErr;
}

// A control of an object class: the handlers of the class get the control's events, kEventControlInitialize first. An error
// other than eventNotHandledErr from that is the error of the call, and there is no control.
static OSStatus makeObjectControl(WindowRef owningWindow, const Rect* boundsRect, struct OpaqueToolboxObjectClassRef* cls, struct OpaqueCollection* initData,
	ControlRef* out)
{
	ControlRef c = NULL, placed = NULL;
	OSStatus status = makeControl(owningWindow, boundsRect, kClassUserPane, &placed, &c);

	if (status != noErr)
		return status;
	c->objectClass = true;
	if ((status = _HIToolboxObjectClassAttach(cls, c->target)) == noErr)
	{
		EventRef event = createNotification(c, kEventControlInitialize);

		if (event)
		{
			UInt32 features = 0;

			if (initData)
				SetEventParameter(event, kEventParamInitCollection, typeCollection, sizeof(initData), &initData);
			status = SendEventToEventTarget(event, c->target);
			if (status == eventNotHandledErr)
				status = noErr;
			if (status == noErr && GetEventParameter(event, kEventParamControlFeatures, typeUInt32, NULL, sizeof(features), NULL, &features) == noErr)
				c->features = features;
			ReleaseEvent(event);
		}
		else
			status = memFullErr;
	}
	if (status != noErr)
	{
		disposeTree(c);
		return status;
	}
	if ((status = finishControl(owningWindow, c, boundsRect, &placed)) != noErr)
		return status;
	*out = c;
	return noErr;
}

// Control Manager Reference, CreateCustomControl. A definition that is neither a function nor a class, or that has no function
// or class, is paramErr (Mojave 10.14.4 i386).
OSStatus CreateCustomControl(WindowRef owningWindow, const Rect* contRect, const ControlDefSpec* def, struct OpaqueCollection* initData, ControlRef* outControl)
{
	if (!outControl)
		return paramErr;
	*outControl = NULL;
	if (!contRect || !def)
		return paramErr;
	switch (def->defType)
	{
		case kControlDefProcPtr:
			if (!def->u.defProc)
				return paramErr;
			return makeDefinitionControl(owningWindow, contRect, def->u.defProc, 0, NULL, true, 0, 0, 0, 0, outControl);
		case kControlDefObjectClass:
			return makeObjectControl(owningWindow, contRect, def->u.classRef, initData, outControl);
	}
	return paramErr;
}

ControlRef NewControl(WindowRef owningWindow, const Rect* boundsRect, ConstStr255Param controlTitle, Boolean initiallyVisible, SInt16 initialValue, SInt16 minimumValue, SInt16 maximumValue, SInt16 procID, SInt32 controlReference)
{
	ControlRef c = NULL;
	CFStringRef title = controlTitle ? CFStringCreateWithPascalString(NULL, controlTitle, kCFStringEncodingMacRoman) : NULL;
	OSStatus status = paramErr;
	SInt16 requestedProcID = procID;

	procID = appearanceProcID(procID);
	if (!boundsRect)
		return NULL;
	// A window gets its root control with its first control: the classic calls do not ask for one
	// (Control Manager Reference: "a root control is created for the window if one does not already exist")
	if (owningWindow && IsValidWindowPtr(owningWindow) && !embeddingRoot(owningWindow))
	{
		ControlRef root;

		CreateRootControl(owningWindow, &root);
	}
	// A 'CDEF' resource of the classic program's own files with the definition ID of procID comes before the System's definition
	// of that ID: the Control Manager loads the definition function with GetResource, which searches the program's resource files
	// before the System file (Control Manager, "Control Definition IDs"; Resource Manager, "Search Path for Resources")
	if (programDefinition((SInt16) (requestedProcID >> 4)))
	{
		c = newCustomControl(owningWindow, boundsRect, title, initiallyVisible, initialValue, minimumValue, maximumValue, requestedProcID,
			controlReference);
		if (title)
			CFRelease(title);
		return c;
	}
	if ((procID & ~15) == kControlPopupButtonProc || (procID & ~15) == kPopupMenuProc)
		return newPopupControl(owningWindow, boundsRect, title, initiallyVisible, initialValue, minimumValue, maximumValue, procID, controlReference);
	if (procID >= kControlBevelButtonSmallBevelProc && procID < kControlBevelButtonSmallBevelProc + 8 && (procID & ~3) == 32)
	{
		// The content of the button: the low byte of the minimum is the content type and the maximum the resource ID of the
		// content (an icon suite, a color icon, a picture or an ICON). Other types name a handle or a reference that a
		// resource cannot hold: the button has no content then.
		ControlButtonContentInfo content = { minimumValue & 0xFF, { maximumValue } };
		Boolean fromResource = content.contentType >= kControlContentIconSuiteRes && content.contentType <= kControlContentICONRes;

		status = createBevelButton(owningWindow, boundsRect, title, procID & 3, 0, fromResource ? &content : NULL, 0, 0, 0, &c);
	}
	else if (procID >= kControlSliderProc && procID < kControlSliderProc + 16)
		// the four flag bits (live feedback, tick marks, reverse direction, non-directional) are added to the ID
		status = createSlider(owningWindow, boundsRect, initialValue, minimumValue, maximumValue, kControlSliderDoesNotPoint, 0, (procID & 1) != 0, NULL, &c);
	else if (procID >= kControlScrollBarProc && procID < kControlScrollBarProc + 8)
		status = createScrollBar(owningWindow, boundsRect, initialValue, minimumValue, maximumValue, 0, (procID & 2) != 0, NULL, &c);
	else if (procID >= kControlStaticTextProc && procID < kControlStaticTextProc + 8)
		status = CreateStaticTextControl(owningWindow, boundsRect, title, NULL, &c);
	else if (procID == kControlPushButtonProc)
		status = CreatePushButtonControl(owningWindow, boundsRect, title, &c);
	else if (procID == kControlCheckBoxProc)
		status = CreateCheckBoxControl(owningWindow, boundsRect, title, initialValue, true, &c);
	else if (procID >= kControlTriangleProc && procID <= kControlTriangleLeftFacingAutoToggleProc)
		// the left-facing ones are the odd ids, the auto-tracking ones have the 2 bit
		status = CreateDisclosureTriangleControl(owningWindow, boundsRect, (procID & 1) ? kControlDisclosureTrianglePointLeft : kControlDisclosureTrianglePointRight,
			title, initialValue, title && CFStringGetLength(title) > 0, (procID & 2) != 0, &c);
	else if (procID == kControlRadioButtonProc)
		status = createRadioButton(owningWindow, boundsRect, title, initialValue, true, &c);
	else if (procID >= kControlUserPaneProc && procID < kControlUserPaneProc + 8)
		status = createUserPane(owningWindow, boundsRect, kControlSupportsEmbedding, &c);
	else if (procID == kControlEditTextProc || procID == kControlEditTextPasswordProc || procID == kControlEditTextInlineInputProc)
		status = CreateEditTextControl(owningWindow, boundsRect, title, procID == kControlEditTextPasswordProc, procID == kControlEditTextInlineInputProc, NULL, &c);
	else if (procID == kControlPictureProc || procID == kControlPictureNoTrackProc)
	{
		// the value is the ID of the 'PICT' resource
		ControlButtonContentInfo content = { kControlContentPictRes, { initialValue } };

		status = CreatePictureControl(owningWindow, boundsRect, &content, procID == kControlPictureNoTrackProc, &c);
	}
	else if (procID >= kControlIconProc && procID <= kControlIconSuiteNoTrackProc)
	{
		// the value is the ID of the 'cicn' resource, or of the icon suite
		ControlButtonContentInfo content = { procID >= kControlIconSuiteProc ? kControlContentIconSuiteRes : kControlContentCIconRes, { initialValue } };

		status = CreateIconControl(owningWindow, boundsRect, &content, (procID & 1) != 0, &c);
	}
	else if (procID == kControlSeparatorLineProc)
		status = createSeparator(owningWindow, boundsRect, &c);
	else if (procID >= kControlGroupBoxTextTitleProc && procID < kControlGroupBoxTextTitleProc + 8)
		status = createGroupBox(owningWindow, boundsRect, title, true, &c);
	else if (procID == kControlProgressBarProc)
		status = createProgressBar(owningWindow, boundsRect, initialValue, minimumValue, maximumValue, false, &c);
	else if ((procID & ~7) == kControlTabLargeProc)
		// bit 0: small tabs; bits 1 and 2: the side of the pane they are on. The tabs are as many as the maximum, set below
		status = CreateTabsControl(owningWindow, boundsRect, (procID & 1) ? kControlTabSizeSmall : kControlTabSizeLarge, (procID >> 1) & 3, 0, NULL, &c);
	else if ((procID & ~kControlUsesOwningWindowsFontVariant) == kControlLittleArrowsProc)
		status = CreateLittleArrowsControl(owningWindow, boundsRect, initialValue, minimumValue, maximumValue, 1, &c);
	else if (procID == kControlChasingArrowsProc)
		status = CreateChasingArrowsControl(owningWindow, boundsRect, &c);
	else if (procID == kControlPlacardProc)
		status = CreatePlacardControl(owningWindow, boundsRect, &c);
	else if ((procID & ~kControlUsesOwningWindowsFontVariant) == kControlWindowHeaderProc ||
		(procID & ~kControlUsesOwningWindowsFontVariant) == kControlWindowListViewHeaderProc)
		status = CreateWindowHeaderControl(owningWindow, boundsRect, (procID & 1) != 0, &c);
	else if ((procID & ~(kControlUsesOwningWindowsFontVariant | 3)) == kControlClockTimeProc)
		// the value holds the clock's flags
		status = CreateClockControl(owningWindow, boundsRect, procID & 3, (UInt16) initialValue, &c);
	else if (procID == kControlImageWellProc)
		status = CreateImageWellControl(owningWindow, boundsRect, NULL, &c);
	else if (procID == kControlEditUnicodeTextProc || procID == kControlEditUnicodeTextPasswordProc)
		status = CreateEditUnicodeTextControl(owningWindow, boundsRect, title, procID == kControlEditUnicodeTextPasswordProc, NULL, &c);
	else if ((procID & ~(kControlUsesOwningWindowsFontVariant | 1)) == kControlListBoxProc)
		status = CreateListBoxControl(owningWindow, boundsRect, (procID & 1) != 0, 0, 1, false, true, 0, 0, false, NULL, &c);
	else
	{
		// a definition function of the classic environment ('CDEF' resource procID / 16)
		c = newCustomControl(owningWindow, boundsRect, title, initiallyVisible, initialValue, minimumValue, maximumValue, procID, controlReference);
		if (title)
			CFRelease(title);
		return c;
	}
	if (title)
		CFRelease(title);
	if (status != noErr || !c)
		return NULL;
	c->refCon = controlReference;
	// the variation code is the low four bits of the definition ID (Control Manager, "Control Definition IDs"), for the
	// System's controls as for those of a program's definition function
	c->varCode = requestedProcID & 15;
	if (c->cls == kClassTabs)
	{
		// the initial value of a tab control made this way is the ID of the 'tab#' resource that names its tabs
		loadTabResource(c, initialValue);
		// the tabs of the resource are the values the control can take. A maximum given with them names the number of tabs
		// (Appearance 1.0.1); 0, which Appearance 1.0 ignored, leaves the count of the resource. (Mac OS 8 Control Manager
		// Reference, control definition IDs: tab control.)
		c->max = c->tabCount;
		if (maximumValue > 0 || c->tabCount == 0)
			HIViewSetMaximum(c, maximumValue);
	}
	else if (c->cls != kClassPushButton && c->cls != kClassChasingArrows && c->cls != kClassClock && c->cls != kClassImageWell &&
		c->cls != kClassListBox)
	{
		c->min = minimumValue;
		c->max = maximumValue;
		c->value = initialValue;
	}
	if (!initiallyVisible)
		HIViewSetVisible(c, false);
	syncRecord(c);
	return c;
}

// A control from a 'CNTL' resource: bounds, value, visibility, maximum, minimum, procID, reference constant and
// title, made with NewControl. (Macintosh Toolbox Essentials, 5-115.)
ControlRef GetNewControl(SInt16 resourceID, WindowRef owningWindow)
{
	// a classic program that keeps its resources packed has them unpacked (_HISetClassicResourceLoader)
	Size size;
	unsigned char* checked = _HICopyClassicResource('CNTL', resourceID, &size);
	Handle h = checked ? NULL : GetResource('CNTL', resourceID);

	if (!checked)
	{
		if (!h || !*h)
			return NULL;
		size = GetHandleSize(h);
	}

	const UInt8* p = checked ? checked : (const UInt8*) *h;

	if (size < 23 || p[22] > size - 23)
	{
		free(checked);
		return NULL;
	}

	Rect bounds = { (SInt16) (p[0] << 8 | p[1]), (SInt16) (p[2] << 8 | p[3]), (SInt16) (p[4] << 8 | p[5]), (SInt16) (p[6] << 8 | p[7]) };
	Str255 title;
	memcpy(title, p + 22, (size_t) p[22] + 1);
	SInt16 value = (SInt16) (p[8] << 8 | p[9]);
	Boolean visible = p[10] != 0;
	SInt16 max = (SInt16) (p[12] << 8 | p[13]), min = (SInt16) (p[14] << 8 | p[15]), procID = (SInt16) (p[16] << 8 | p[17]);
	SInt32 refCon = (SInt32) ((UInt32) p[18] << 24 | (UInt32) p[19] << 16 | (UInt32) p[20] << 8 | p[21]);

	free(checked);
	return NewControl(owningWindow, &bounds, title, visible, value, min, max, procID, refCon);
}
#endif

// Bevel button menu accessors

#ifndef __LP64__
SInt16 GetBevelButtonMenuValue(ControlRef inButton, MenuItemIndex* outValue)
{
	if (!isControl(inButton) || inButton->cls != kClassBevelButton || !outValue)
		return paramErr;
	*outValue = (MenuItemIndex) inButton->menuValue;
	return noErr;
}
#endif

#ifndef __LP64__
OSStatus SetBevelButtonMenuValue(ControlRef inButton, MenuItemIndex inValue)
{
	if (!isControl(inButton) || inButton->cls != kClassBevelButton)
		return paramErr;
	inButton->menuValue = (SInt16) inValue;
	changed(inButton);
	return noErr;
}
#endif

// The image well accessors: the content and the transform of an image well are its control data (Control Manager Reference:
// SetImageWellContentInfo, GetImageWellContentInfo, SetImageWellTransform). The calls are SetControlData and GetControlData with the
// image well tags, which also give the errors for a control that is not an image well.
#ifndef __LP64__
OSErr GetBevelButtonContentInfo(ControlRef inButton, ControlButtonContentInfoPtr outContent)
{
	if (isControl(inButton) && !outContent)
		return paramErr;
	return (OSErr) GetControlData(inButton, kControlEntireControl, kControlBevelButtonContentTag, sizeof(*outContent), outContent, NULL);
}

OSErr SetBevelButtonContentInfo(ControlRef inButton, ControlButtonContentInfoPtr inContent)
{
	if (isControl(inButton) && !inContent)
		return paramErr;
	return (OSErr) SetControlData(inButton, kControlEntireControl, kControlBevelButtonContentTag, sizeof(*inContent), inContent);
}

OSErr GetImageWellContentInfo(ControlRef inButton, ControlButtonContentInfoPtr outContent)
{
	if (!outContent)
		return paramErr;
	return (OSErr) GetControlData(inButton, kControlEntireControl, kControlImageWellContentTag, sizeof(*outContent), outContent, NULL);
}

OSErr SetImageWellContentInfo(ControlRef inButton, ControlButtonContentInfoPtr inContent)
{
	if (!inContent)
		return paramErr;
	return (OSErr) SetControlData(inButton, kControlEntireControl, kControlImageWellContentTag, sizeof(*inContent), inContent);
}

OSErr SetImageWellTransform(ControlRef inButton, IconTransformType inTransform)
{
	return (OSErr) SetControlData(inButton, kControlEntireControl, kControlImageWellTransformTag, sizeof(inTransform), &inTransform);
}

// SetControlSupervisor names the control that is to have the clicks of an embedded control (Control Manager Reference). A control
// definition function that handles the clicks of its subcontrols itself (a group of radio buttons) asks for it. The supervisor is recorded;
// no control class of this Control Manager handles the clicks of its subcontrols, so a click still goes to the control that was hit.
OSErr SetControlSupervisor(ControlRef inControl, ControlRef inBoss)
{
	if (!isControl(inControl) || (inBoss && !isControl(inBoss)))
		return paramErr;
	inControl->supervisor = inBoss;
	return noErr;
}
#endif

// ------------------------------------------------------------------------------------------------
// Controls from nibs
// ------------------------------------------------------------------------------------------------

static SInt64 nibNumber(CFDictionaryRef d, CFStringRef key, SInt64 fallback)
{
	CFTypeRef value = CFDictionaryGetValue(d, key);
	SInt64 n;

	if (value && CFGetTypeID(value) == CFNumberGetTypeID() && CFNumberGetValue(value, kCFNumberSInt64Type, &n))
		return n;
	return fallback;
}

static bool nibBool(CFDictionaryRef d, CFStringRef key)
{
	CFTypeRef value = CFDictionaryGetValue(d, key);

	return value && CFGetTypeID(value) == CFBooleanGetTypeID() && CFBooleanGetValue(value);
}

static bool nibBounds(CFDictionaryRef d, Rect* out)
{
	CFStringRef string = CFDictionaryGetValue(d, CFSTR("bounds"));
	char text[128];
	int top, left, bottom, right;

	if (!string || CFGetTypeID(string) != CFStringGetTypeID() || !CFStringGetCString(string, text, sizeof(text), kCFStringEncodingUTF8) ||
		sscanf(text, "%d %d %d %d", &top, &left, &bottom, &right) != 4)
		return false;
	*out = (Rect) { (short) top, (short) left, (short) bottom, (short) right };
	return true;
}

static bool classIs(CFDictionaryRef d, CFStringRef name)
{
	CFStringRef cls = CFDictionaryGetValue(d, CFSTR("class"));

	return cls && CFGetTypeID(cls) == CFStringGetTypeID() && CFStringCompare(cls, name, 0) == kCFCompareEqualTo;
}

static OSStatus makeFromNib(CFDictionaryRef d, WindowRef window, ControlRef container)
{
	Rect bounds;
	ControlRef c = NULL;
	CFStringRef title = CFDictionaryGetValue(d, CFSTR("title"));
	SInt64 size = nibNumber(d, CFSTR("controlSize"), 0);

	if (title && CFGetTypeID(title) != CFStringGetTypeID())
		title = NULL;
	if (!nibBounds(d, &bounds))
		return paramErr;

	if (classIs(d, CFSTR("IBCarbonBevelButton")))
	{
		ControlButtonContentInfo content = { 0 };
		MenuRef menu = NULL;
		CFDictionaryRef menuDescription = CFDictionaryGetValue(d, CFSTR("menu"));
		UInt16 behavior = (UInt16) nibNumber(d, CFSTR("behavior"), 0);

		content.contentType = (ControlContentType) nibNumber(d, CFSTR("contentType"), 0);
		content.u.resID = (SInt16) nibNumber(d, CFSTR("contentResID"), 0);
		if (content.contentType == kControlContentTextOnly)
			memset(&content.u, 0, sizeof(content.u));
		if (createBevelButton(NULL, &bounds, title, (UInt16) nibNumber(d, CFSTR("bevelThickness"), 1), behavior, &content, 0,
			(UInt16) nibNumber(d, CFSTR("menuBehavior"), 0), (UInt16) nibNumber(d, CFSTR("menuPlacement"), 0), &c) != noErr)
			return memFullErr;
		if (menuDescription && CFGetTypeID(menuDescription) == CFDictionaryGetTypeID() && _HICreateMenuFromNibDescription(menuDescription, &menu) == noErr)
		{
			c->menu = menu;
			c->menuOwned = true;
			c->menuValue = (SInt16) nibNumber(d, CFSTR("selectedItem"), 1);
		}
		c->rounded = nibBool(d, CFSTR("rounded"));
	}
	else if (classIs(d, CFSTR("IBCarbonSlider")))
	{
		SInt32 value = (SInt32) nibNumber(d, CFSTR("initialValue"), 50);

		if (createSlider(NULL, &bounds, value, (SInt32) nibNumber(d, CFSTR("minimum"), 0), (SInt32) nibNumber(d, CFSTR("maximum"), 100),
			kControlSliderPointsDownOrRight, (UInt16) nibNumber(d, CFSTR("numTickMarks"), 0), nibBool(d, CFSTR("isLive")), NULL, &c) != noErr)
			return memFullErr;
	}
	else if (classIs(d, CFSTR("IBCarbonScrollBar")))
	{
		if (createScrollBar(NULL, &bounds, (SInt32) nibNumber(d, CFSTR("initialValue"), 0), (SInt32) nibNumber(d, CFSTR("minimum"), 0),
			(SInt32) nibNumber(d, CFSTR("maximum"), 100), (SInt32) nibNumber(d, CFSTR("viewSize"), 0), nibBool(d, CFSTR("isLive")), NULL, &c) != noErr)
			return memFullErr;
	}
	else if (classIs(d, CFSTR("IBCarbonStaticText")))
	{
		if (CreateStaticTextControl(NULL, &bounds, title, NULL, &c) != noErr)
			return memFullErr;
	}
	else if (classIs(d, CFSTR("IBCarbonPushButton")) || classIs(d, CFSTR("IBCarbonButton")))
	{
		if (CreatePushButtonControl(NULL, &bounds, title, &c) != noErr)
			return memFullErr;
	}
	else if (classIs(d, CFSTR("IBCarbonPopupButton")))
	{
		MenuRef menu = NULL;
		CFDictionaryRef menuDescription = CFDictionaryGetValue(d, CFSTR("menu"));

		if (createPopupButton(NULL, &bounds, title, 0, true, (SInt16) nibNumber(d, CFSTR("titleWidth"), 0), 0, 0, &c) != noErr)
			return memFullErr;
		if (menuDescription && CFGetTypeID(menuDescription) == CFDictionaryGetTypeID() && _HICreateMenuFromNibDescription(menuDescription, &menu) == noErr)
		{
			c->menu = menu;
			c->menuOwned = true;
			c->min = 0;
			c->max = CountMenuItems(menu);
			c->value = c->max > 0 ? (SInt32) nibNumber(d, CFSTR("selectedItem"), 1) : 0;
		}
	}
	else if (classIs(d, CFSTR("IBCarbonCheckBox")) || classIs(d, CFSTR("IBCarbonRadioButton")))
	{
		bool radio = classIs(d, CFSTR("IBCarbonRadioButton"));
		SInt32 value = (SInt32) nibNumber(d, CFSTR("initialValue"), 0);
		OSStatus status = radio ? createRadioButton(NULL, &bounds, title, value, true, &c) : CreateCheckBoxControl(NULL, &bounds, title, value, true, &c);

		if (status != noErr)
			return memFullErr;
	}
	else if (classIs(d, CFSTR("IBCarbonGroupBox")))
	{
		if (createGroupBox(NULL, &bounds, title, !nibBool(d, CFSTR("secondary")), &c) != noErr)
			return memFullErr;
	}
	else if (classIs(d, CFSTR("IBCarbonSeparator")))
	{
		if (createSeparator(NULL, &bounds, &c) != noErr)
			return memFullErr;
	}
	else if (classIs(d, CFSTR("IBCarbonProgressBar")))
	{
		if (createProgressBar(NULL, &bounds, (SInt32) nibNumber(d, CFSTR("initialValue"), 0), (SInt32) nibNumber(d, CFSTR("minimum"), 0),
			(SInt32) nibNumber(d, CFSTR("maximum"), 100), nibBool(d, CFSTR("indeterminate")), &c) != noErr)
			return memFullErr;
	}
	else if (classIs(d, CFSTR("IBCarbonUserPane")) || classIs(d, CFSTR("IBCarbonView")))
	{
		if (createUserPane(NULL, &bounds, kControlSupportsEmbedding, &c) != noErr)
			return memFullErr;
	}
	else
		return noErr; // a control the Control Manager does not make: left out

	// The nib records the size as the Control Manager's enumeration; a "small" flag asks for the small size
	if (size >= kControlSizeNormal && size <= kControlSizeMini)
		c->size = (ControlSize) size;
	if (nibBool(d, CFSTR("small")))
		c->size = kControlSizeSmall;
	c->id.signature = (OSType) nibNumber(d, CFSTR("controlSignature"), 0);
	c->id.id = (SInt32) nibNumber(d, CFSTR("controlID"), 0);
	c->command = (UInt32) nibNumber(d, CFSTR("command"), 0);
	if (nibNumber(d, CFSTR("initialValue"), -1) >= 0 && (c->cls == kClassBevelButton))
		c->value = (SInt32) nibNumber(d, CFSTR("initialValue"), 0);
	if (nibBool(d, CFSTR("invisible")))
		c->visible = false;
	if (nibBool(d, CFSTR("disabled")))
		c->enabled = false;

	// The rectangle of a nib control is in its container's coordinates
	if (container)
		HIViewAddSubview(container, c);

	CFArrayRef subviews = CFDictionaryGetValue(d, CFSTR("subviews"));

	if (subviews && CFGetTypeID(subviews) == CFArrayGetTypeID())
	{
		for (CFIndex i = 0; i < CFArrayGetCount(subviews); i++)
		{
			CFDictionaryRef sub = CFArrayGetValueAtIndex(subviews, i);

			if (CFGetTypeID(sub) == CFDictionaryGetTypeID())
				makeFromNib(sub, window, c);
		}
	}
	return noErr;
}

OSStatus _HICreateControlsFromNibDescription(CFDictionaryRef rootDescription, WindowRef window)
{
	CFArrayRef subviews = CFDictionaryGetValue(rootDescription, CFSTR("subviews"));
	ControlRef root = _HIWindowGetRootControl(window);
	ControlRef container;

	if (!root)
	{
		OSStatus status = CreateRootControl(window, &root);

		if (status != noErr)
			return status;
	}
	container = embeddingRoot(window);
	if (!subviews || CFGetTypeID(subviews) != CFArrayGetTypeID())
		return noErr;
	for (CFIndex i = 0; i < CFArrayGetCount(subviews); i++)
	{
		CFDictionaryRef sub = CFArrayGetValueAtIndex(subviews, i);

		if (CFGetTypeID(sub) == CFDictionaryGetTypeID())
		{
			OSStatus status = makeFromNib(sub, window, container);

			if (status != noErr)
				return status;
		}
	}
	return noErr;
}

#ifndef __LP64__
// ------------------------------------------------------------------------------------------------
// Classic Control Manager calls
// ------------------------------------------------------------------------------------------------

// Draws one control into the current port. The controls of a window all draw into the window's own port, which is the
// port the program has current when it calls this, so this is Draw1Control().
void DrawControlInCurrentPort(ControlRef inControl)
{
	Draw1Control(inControl);
}

// Shows or hides a control, drawing the change or not as asked
OSErr SetControlVisibility(ControlRef inControl, Boolean inIsVisible, Boolean inDoDraw)
{
	if (!isControl(inControl))
		return controlHandleInvalidErr;
	if (inIsVisible == (inControl->visible != 0))
		return noErr;
	inControl->visible = inIsVisible != 0;
	if (inDoDraw && inControl->window)
		_HIWindowRenderNow(inControl->window);
	return noErr;
}

// The menu of a pop-up menu button, or NULL for any other control
MenuHandle GetControlPopupMenuHandle(ControlRef inControl)
{
	if (!isControl(inControl) || inControl->cls != kClassPopupButton)
		return NULL;
	return inControl->menu;
}

short GetControlPopupMenuID(ControlRef control)
{
	if (!isControl(control) || control->cls != kClassPopupButton)
		return 0;
	return control->menu ? GetMenuID(control->menu) : control->menuID;
}

void SetControlPopupMenuID(ControlRef control, short menuID)
{
	if (!isControl(control) || control->cls != kClassPopupButton)
		return;
	MenuRef menu = GetMenuHandle(menuID);

	if (menu != control->menu)
		SetControlPopupMenuHandle(control, menu);
	control->menuID = menuID;
}
#endif

#ifndef __LP64__
// ------------------------------------------------------------------------------------------------
// Best size, idling, backgrounds, font styles
// ------------------------------------------------------------------------------------------------

// The rectangle that suits the control's content, at the control's top left corner; a control with no size of its own keeps
// its bounds. The baseline offset is that of the text from the bottom (negative), 0 without text.
OSErr GetBestControlRect(ControlRef inControl, Rect* outRect, SInt16* outBaseLineOffset)
{
	if (!isControl(inControl) || !outRect)
		return paramErr;

	ControlRef c = inControl;
	CGRect frame = windowFrame(c);
	CGFloat width = frame.size.width, height = frame.size.height;
	bool small = c->size == kControlSizeSmall || c->size == kControlSizeMini;
	bool text = false;
	CFStringRef title = c->title ? c->title : CFSTR("");

	switch (c->cls)
	{
		case kClassPushButton:
			width = textWidth(c, title) + 32;
			if (width < 58)
				width = 58;
			height = small ? 17 : 20;
			text = true;
			break;
		case kClassCheckBox:
		case kClassRadioButton:
			width = textWidth(c, title) + 22;
			height = small ? 16 : 18;
			text = true;
			break;
		case kClassStaticText:
		{
			CFStringRef shown = copyText(c);

			width = textWidth(c, shown);
			CFRelease(shown);
			height = small ? 14 : 17;
			text = true;
			break;
		}
		case kClassLittleArrows:
			width = 13;
			height = 22;
			break;
		case kClassChasingArrows:
			width = height = 16;
			break;
		case kClassRoundButton:
			width = height = c->size == kControlSizeLarge ? 25 : 20;
			break;
		case kClassClock:
		{
			CFStringRef shown = copyClockText(c);

			width = textWidth(c, shown) + 8;
			if (shown)
				CFRelease(shown);
			height = small ? 18 : 22;
			text = true;
			break;
		}
		default:
			break;
	}
	rectToQD(CGRectMake(frame.origin.x, frame.origin.y, width, height), outRect);
	if (outBaseLineOffset)
	{
		*outBaseLineOffset = 0;
		if (text)
		{
			CTFontRef font = copyFont(c, NULL);
			CGFloat ascent = CTFontGetAscent(font), descent = CTFontGetDescent(font);

			*outBaseLineOffset = (SInt16) -floor((height - ascent - descent) / 2 + descent + 0.5);
			CFRelease(font);
		}
	}
	return noErr;
}

static void idleTree(ControlRef c, UInt32 ticks, LongDateTime now)
{
	if (!c->visible)
		return;
#ifndef __LP64__
	// a user pane that wants idle time gets it from its idle function
	if (c->cls == kClassUserPane && c->paneIdle && (c->features & kControlWantsIdle))
		c->paneIdle(c);
#endif
	// a chasing arrows step every 6 ticks
	if (c->cls == kClassChasingArrows && c->animating && c->enabled && ticks - c->animationTick >= 6)
	{
		c->animationTick = ticks;
		c->animationIndex++;
		changed(c);
	}
	else if (c->cls == kClassClock && (c->clockFlags & kControlClockIsLive) && c->clockTime != now)
	{
		c->clockTime = now;
		changed(c);
	}
	for (ControlRef child = c->firstChild; child; child = child->next)
		idleTree(child, ticks, now);
}

void IdleControls(WindowRef inWindow)
{
	ControlRef root = IsValidWindowPtr(inWindow) ? _HIWindowGetRootControl(inWindow) : NULL;

	if (root)
		idleTree(root, TickCount(), currentLocalTime());
}

// The background of the port is that of what the control is embedded in, for a control that erases itself
OSErr SetUpControlBackground(ControlRef inControl, SInt16 inDepth, Boolean inIsColorDevice)
{
	if (!isControl(inControl))
		return paramErr;
	for (ControlRef p = inControl->parent; p; p = p->parent)
	{
		ThemeBrush brush;

		if (p->cls == kClassTabs)
			brush = kThemeBrushModelessDialogBackgroundActive;
		else if (p->cls == kClassPlacard || p->cls == kClassWindowHeader)
			brush = kThemeBrushListViewBackground;
		else
			continue;
		return (OSErr) SetThemeBackground(brush, inDepth, inIsColorDevice);
	}
	// nothing around it paints a background of its own: the port keeps the window's
	return noErr;
}

OSStatus SetControlColorProc(ControlRef inControl, ControlColorUPP inProc)
{
	if (!IsValidControlHandle(inControl))
		return controlHandleInvalidErr;
	inControl->colorProc = inProc;
	changed(inControl);
	return noErr;
}

OSErr SetUpControlTextColor(ControlRef inControl, SInt16 inDepth, Boolean inIsColorDevice)
{
	if (!IsValidControlHandle(inControl))
		return controlHandleInvalidErr;
	if (inControl->colorProc)
	{
		// The color callback works in the current port.
		return (OSErr) InvokeControlColorUPP(inControl, kControlMsgApplyTextColor, inDepth, inIsColorDevice, inControl->colorProc);
	}
	ThemeTextColor color = IsControlActive(inControl) && IsControlEnabled(inControl) ?
		kThemeTextColorDialogActive : kThemeTextColorDialogInactive;

	return (OSErr) SetThemeTextColor(color, inDepth, inIsColorDevice);
}

OSErr SetControlFontStyle(ControlRef inControl, const ControlFontStyleRec* inStyle)
{
	if (!inStyle)
		return paramErr;
	return (OSErr) SetControlData(inControl, kControlEntireControl, kControlFontStyleTag, sizeof(*inStyle), inStyle);
}
#endif

#if !__LP64__
HILayoutInfo* _HIViewLayoutInfo(HIViewRef view, bool allocate)
{
	if (!isLiveView(view))
		return NULL;
	if (!view->layout && allocate)
		view->layout = calloc(1, sizeof(*view->layout));
	return view->layout;
}

unsigned* _HIViewLayoutSuspension(HIViewRef view)
{
	return isLiveView(view) ? &view->layoutSuspended : NULL;
}

CFIndex HIViewCountSubviews(HIViewRef inView)
{
	CFIndex count = 0;

	if (!isLiveView(inView))
		return 0;
	for (ControlRef subview = HIViewGetFirstSubview(inView); subview; subview = HIViewGetNextView(subview))
		count++;
	return count;
}

OSStatus HIViewGetIndexedSubview(HIViewRef inView, CFIndex inSubviewIndex, HIViewRef* outSubview)
{
	if (!outSubview)
		return paramErr;
	*outSubview = NULL;
	if (!isLiveView(inView) || inSubviewIndex < 1)
		return paramErr;
	// counted from 1, from the back (10.14)
	ControlRef subview = inView->firstChild;
	while (subview && --inSubviewIndex > 0)
		subview = subview->next;

	*outSubview = subview;
	return subview ? noErr : paramErr;
}

Boolean HIViewIsLatentlyVisible(HIViewRef inView)
{
	return isLiveView(inView) && IsControlVisible(inView);
}

Boolean HIViewIsCompositingEnabled(HIViewRef inView)
{
	WindowRef window = isLiveView(inView) ? HIViewGetWindow(inView) : NULL;

	return window && _HIWindowIsCompositing(window);
}

OSStatus HIViewSetText(HIViewRef inView, CFStringRef inText)
{
	if (!isLiveView(inView) || (inText && CFGetTypeID(inText) != CFStringGetTypeID()))
		return paramErr;
	return SetControlTitleWithCFString(inView, inText);
}

CFStringRef HIViewCopyText(HIViewRef inView)
{
	CFStringRef text = NULL;

	if (isLiveView(inView))
		CopyControlTitleAsCFString(inView, &text);
	return text;
}

SInt32 HIViewGetViewSize(HIViewRef inView)
{
	return isLiveView(inView) ? GetControlViewSize(inView) : 0;
}

OSStatus HIViewSetViewSize(HIViewRef inView, SInt32 inViewSize)
{
	if (!isLiveView(inView))
		return paramErr;
	SetControlViewSize(inView, inViewSize);
	return noErr;
}

Boolean HIViewIsValid(HIViewRef inView)
{
	return isLiveView(inView);
}

OSStatus HIViewSetID(HIViewRef inView, HIViewID inID)
{
	return isLiveView(inView) ? SetControlID(inView, &inID) : paramErr;
}

OSStatus HIViewGetID(HIViewRef inView, HIViewID* outID)
{
	return isLiveView(inView) ? GetControlID(inView, outID) : paramErr;
}

OSStatus HIViewGetKind(HIViewRef inView, HIViewKind* outViewKind)
{
	if (!isLiveView(inView) || !outViewKind)
		return paramErr;
	ControlKind kind;
	OSStatus status = GetControlKind(inView, &kind);
	if (status == noErr)
		*outViewKind = (HIViewKind) { kind.signature, kind.kind };
	return status;
}

OSStatus HIViewPlaceInSuperviewAt(HIViewRef inView, float inX, float inY)
{
	if (!isLiveView(inView) || !inView->parent)
		return paramErr;
	HIRect frame = inView->frame;
	frame.origin = CGPointMake(inX, inY);
	return HIViewSetFrame(inView, &frame);
}

OSStatus HIViewGetPartHit(HIViewRef inView, const HIPoint* inPoint, HIViewPartCode* outPart)
{
	if (!isLiveView(inView) || !inPoint || !outPart)
		return paramErr;
	CGRect frame = windowFrame(inView);
	CGPoint windowPoint = CGPointMake(inPoint->x + frame.origin.x - inView->boundsOrigin.x,
		inPoint->y + frame.origin.y - inView->boundsOrigin.y);
	return hitTestControl(inView, windowPoint, outPart);
}

OSStatus HIViewGetOptimalBounds(HIViewRef inView, HIRect* outBounds, float* outBaseLineOffset)
{
	if (!isLiveView(inView) || !outBounds)
		return paramErr;
	EventRef event = createNotification(inView, kEventControlGetOptimalBounds);
	if (!event)
		return memFullErr;

	OSStatus status = SendEventToEventTargetWithOptions(event, inView->target, kEventTargetDontPropagate);
	if (status == noErr)
	{
		status = GetEventParameter(event, kEventParamControlOptimalBounds, typeHIRect, NULL,
			sizeof(*outBounds), NULL, outBounds);
		if (outBaseLineOffset)
		{
			*outBaseLineOffset = 0;
			GetEventParameter(event, kEventParamControlOptimalBaselineOffset, typeIEEE32BitFloatingPoint,
				NULL, sizeof(*outBaseLineOffset), NULL, outBaseLineOffset);
		}
	}
	ReleaseEvent(event);
	if (status != eventNotHandledErr)
		return status;

	Rect bounds;
	SInt16 baseline;
	status = GetBestControlRect(inView, &bounds, &baseline);
	if (status == noErr)
	{
		*outBounds = CGRectMake(inView->boundsOrigin.x, inView->boundsOrigin.y,
			bounds.right - bounds.left, bounds.bottom - bounds.top);
		if (outBaseLineOffset)
			*outBaseLineOffset = baseline;
	}
	return status;
}

OSStatus HIViewConvertRegion(RgnHandle ioRgn, HIViewRef inSourceView, HIViewRef inDestView)
{
	if (!ioRgn)
		return paramErr;
	HIPoint offset = CGPointZero;
	OSStatus status = HIViewConvertPoint(&offset, inSourceView, inDestView);
	if (status == noErr)
	{
		if (!isfinite(offset.x) || !isfinite(offset.y) || offset.x < INT16_MIN || offset.x > INT16_MAX ||
			offset.y < INT16_MIN || offset.y > INT16_MAX)
			return paramErr;
		OffsetRgn(ioRgn, lround(offset.x), lround(offset.y));
	}
	return status;
}

OSStatus HIViewGetFocusPart(HIViewRef inView, HIViewPartCode* outFocusPart)
{
	if (!isLiveView(inView) || !outFocusPart)
		return paramErr;
	ControlRef root = focusRootOf(inView->window);

	*outFocusPart = root && root->focusControl == inView ? root->focusPart : kHIViewNoPart;
	return noErr;
}

OSStatus HIViewAdvanceFocus(HIViewRef inRootForFocus, EventModifiers inModifiers)
{
	if (!isLiveView(inRootForFocus))
		return paramErr;
	return moveFocusIn(inRootForFocus, inRootForFocus->window,
		(inModifiers & shiftKey) ? kControlFocusPrevPart : kControlFocusNextPart);
}

OSStatus HIViewSetNextFocus(HIViewRef inView, HIViewRef inNextFocus)
{
	if (!isLiveView(inView) || (inNextFocus && (!isLiveView(inNextFocus) ||
		inView == inNextFocus || inView->window != inNextFocus->window)))
		return paramErr;
	inView->nextFocus = inNextFocus;
	return noErr;
}

OSStatus HIViewSetFirstSubViewFocus(HIViewRef inParent, HIViewRef inSubView)
{
	if (!isLiveView(inParent) || (inSubView && (!isLiveView(inSubView) || inSubView->parent != inParent)))
		return paramErr;
	inParent->firstSubviewFocus = inSubView;
	return noErr;
}

Boolean HIViewSubtreeContainsFocus(HIViewRef inSubtreeStart)
{
	if (!isLiveView(inSubtreeStart))
		return false;
	ControlRef root = focusRootOf(inSubtreeStart->window);

	return root && isAncestor(inSubtreeStart, root->focusControl);
}

OSStatus HIViewGetAttributes(HIViewRef inView, OptionBits* outAttrs)
{
	if (!isLiveView(inView) || !outAttrs)
		return paramErr;
	*outAttrs = inView->viewAttributes;
	return noErr;
}

OSStatus HIViewChangeAttributes(HIViewRef inView, OptionBits inAttrsToSet, OptionBits inAttrsToClear)
{
	if (!isLiveView(inView))
		return paramErr;
	const OptionBits known = kHIViewAttributeSendCommandToUserFocus | kHIViewAttributeIsFieldEditor;
	if ((inAttrsToSet | inAttrsToClear) & ~known)
		return paramErr;
	if (inAttrsToSet & kHIViewAttributeIsFieldEditor)
		return unimpErr; // The Control Manager has no shared field editor.
	inView->viewAttributes = (inView->viewAttributes & ~inAttrsToClear) | inAttrsToSet;
	return noErr;
}

OSStatus HIViewGetFeatures(HIViewRef inView, HIViewFeatures* outFeatures)
{
	if (!isLiveView(inView) || !outFeatures)
		return paramErr;
	*outFeatures = (featuresOf(inView) | inView->viewFeaturesSet) & ~inView->viewFeaturesCleared;
	return noErr;
}

OSStatus HIViewChangeFeatures(HIViewRef inView, HIViewFeatures inFeaturesToSet, HIViewFeatures inFeaturesToClear)
{
	if (!isLiveView(inView))
		return paramErr;
	// Bits above 31 are dropped and some of the lower ones are refused (measured on 10.14). Of the accepted ones only
	// DoesNotDraw and IgnoresClicks change what a view does.
	const HIViewFeatures accepted = 0xFB834D03;

	inFeaturesToSet &= 0xFFFFFFFF;
	inFeaturesToClear &= 0xFFFFFFFF;
	if ((inFeaturesToSet | inFeaturesToClear) & ~accepted)
		return paramErr;
	inView->viewFeaturesSet = (inView->viewFeaturesSet & ~inFeaturesToClear) | inFeaturesToSet;
	inView->viewFeaturesCleared = (inView->viewFeaturesCleared | inFeaturesToClear) & ~inFeaturesToSet;
	changed(inView);
	return noErr;
}

EventTargetRef HIViewGetEventTarget(HIViewRef inView)
{
	return isLiveView(inView) ? inView->target : NULL;
}

OSStatus HIViewDrawCGImage(CGContextRef inContext, const HIRect* inBounds, CGImageRef inImage)
{
	if (!inContext || !inBounds || !inImage)
		return paramErr;
	CGContextSaveGState(inContext);
	CGContextTranslateCTM(inContext, inBounds->origin.x, inBounds->origin.y + inBounds->size.height);
	CGContextScaleCTM(inContext, 1, -1);
	CGContextDrawImage(inContext, CGRectMake(0, 0, inBounds->size.width, inBounds->size.height), inImage);
	CGContextRestoreGState(inContext);
	return noErr;
}
struct DirtyFlash {
	WindowRef window;
	CGRect bounds;
};

static void restoreDirtyFlash(EventLoopTimerRef timer, void* data)
{
	struct DirtyFlash* flash = data;
	RemoveEventLoopTimer(timer);
	_HIWindowInvalidateRect(flash->window, flash->bounds);
	ReleaseWindow(flash->window);
	free(flash);
}

OSStatus HIViewFlashDirtyArea(WindowRef window)
{
	if (!IsValidWindowPtr(window))
		return errInvalidWindowPtr;
	CGRect dirty = CGRectNull;
	for (ControlRef view = liveControls; view; view = view->nextLive)
	{
		if (view->window == window && view->displayDamage && !HIShapeIsEmpty(view->displayDamage))
		{
			CGRect bounds;
			HIShapeGetBounds(view->displayDamage, &bounds);
			CGRect frame = windowFrame(view);
			bounds.origin.x += frame.origin.x - view->boundsOrigin.x;
			bounds.origin.y += frame.origin.y - view->boundsOrigin.y;
			dirty = CGRectUnion(dirty, CGRectIntersection(bounds, frame));
		}
	}
	if (CGRectIsNull(dirty) || CGRectIsEmpty(dirty))
		return noErr;
	struct DirtyFlash* flash = malloc(sizeof(*flash));
	if (!flash)
		return memFullErr;
	*flash = (struct DirtyFlash) { window, dirty };
	RetainWindow(window);
	EventLoopTimerRef timer;
	OSStatus status = InstallEventLoopTimer(GetCurrentEventLoop(), 0.1, 0, restoreDirtyFlash, flash, &timer);
	if (status != noErr)
	{
		ReleaseWindow(window);
		free(flash);
		return status;
	}
	CGContextRef context = _HIWindowBeginDrawing(window);
	if (!context)
	{
		RemoveEventLoopTimer(timer);
		ReleaseWindow(window);
		free(flash);
		return windowWrongStateErr;
	}
	CGContextSetRGBFillColor(context, 1, 0.45, 0, 0.6);
	CGContextFillRect(context, dirty);
	_HIWindowEndDrawing(window, context, dirty);
	return noErr;
}

Boolean HIViewGetNeedsDisplay(HIViewRef inView)
{
	return isLiveView(inView) && inView->displayDamage && !HIShapeIsEmpty(inView->displayDamage);
}

struct ShapeDamage {
	HIViewRef view;
	Boolean needsDisplay;
};

static OSStatus addShapeDamage(int message, HIShapeRef shape, const CGRect* rect, void* context)
{
	struct ShapeDamage* damage = context;
	if (message != kHIShapeEnumerateRect)
		return noErr;
	return HIViewSetNeedsDisplayInRect(damage->view, rect, damage->needsDisplay);
}

OSStatus HIViewSetNeedsDisplayInShape(HIViewRef inView, HIShapeRef inArea, Boolean inNeedsDisplay)
{
	if (!isLiveView(inView) || !inArea || CFGetTypeID(inArea) != HIShapeGetTypeID())
		return paramErr;
	struct ShapeDamage damage = { inView, inNeedsDisplay };
	return HIShapeEnumerate(inArea, kHIShapeParseFromTopLeft, addShapeDamage, &damage);
}

OSStatus HIViewSetNeedsDisplayInRegion(HIViewRef inView, RgnHandle inRgn, Boolean inNeedsDisplay)
{
	if (!isLiveView(inView) || !inRgn)
		return paramErr;
	if (EmptyRgn(inRgn))
		return noErr;
	// QuickDraw has no region rectangle iterator available to this manager.
	if (!IsRegionRectangular(inRgn))
		return unimpErr;
	Rect bounds;
	GetRegionBounds(inRgn, &bounds);
	HIRect rect = rectFromQD(&bounds);
	return HIViewSetNeedsDisplayInRect(inView, &rect, inNeedsDisplay);
}

OSStatus HIViewReshapeStructure(HIViewRef inView)
{
	// Custom shapes are queried from the view's handlers when used.
	return isLiveView(inView) ? HIViewSetNeedsDisplay(inView, true) : paramErr;
}

OSStatus HIViewRegionChanged(HIViewRef inView, HIViewPartCode inRegionCode)
{
	return HIViewReshapeStructure(inView);
}

OSStatus HIViewGetSizeConstraints(HIViewRef inView, HISize* outMinSize, HISize* outMaxSize)
{
	if (!isLiveView(inView) || (!outMinSize && !outMaxSize))
		return paramErr;

	EventRef event = createNotification(inView, kEventControlGetSizeConstraints);
	if (!event)
		return memFullErr;
	// a view without a sizing handler has no constraints to report: eventNotHandledErr (10.14)
	HISize minimum = CGSizeZero, maximum = CGSizeMake(FLT_MAX, FLT_MAX);
	SetEventParameter(event, kEventParamMinimumSize, typeHISize, sizeof(minimum), &minimum);
	SetEventParameter(event, kEventParamMaximumSize, typeHISize, sizeof(maximum), &maximum);
	OSStatus status = SendEventToEventTargetWithOptions(event, inView->target, kEventTargetDontPropagate);
	if (status == noErr)
	{
		GetEventParameter(event, kEventParamMinimumSize, typeHISize, NULL, sizeof(minimum), NULL, &minimum);
		GetEventParameter(event, kEventParamMaximumSize, typeHISize, NULL, sizeof(maximum), NULL, &maximum);
	}
	ReleaseEvent(event);
	if (status != noErr)
		return status;
	if (outMinSize)
		*outMinSize = minimum;
	if (outMaxSize)
		*outMaxSize = maximum;
	return noErr;
}

OSStatus HIViewScrollRect(HIViewRef inView, const HIRect* inRect, float inDX, float inDY)
{
	if (!isLiveView(inView) || !isfinite(inDX) || !isfinite(inDY) ||
		inDX < INT16_MIN || inDX > INT16_MAX || inDY < INT16_MIN || inDY > INT16_MAX)
		return paramErr;
	if (!inView->window)
		return paramErr;

	CGRect frame = windowFrame(inView);
	CGRect scroll = inRect ? CGRectOffset(*inRect, frame.origin.x - inView->boundsOrigin.x,
		frame.origin.y - inView->boundsOrigin.y) : frame;
	scroll = CGRectIntersection(scroll, frame);
	if (CGRectIsNull(scroll) || CGRectIsEmpty(scroll))
		return noErr;
	Rect qdRect;
	rectToQD(scroll, &qdRect);
	return ScrollWindowRect(inView->window, &qdRect, lroundf(inDX), lroundf(inDY), kScrollWindowInvalidate, NULL);
}

OSStatus HIViewCreateOffscreenImage(HIViewRef inView, OptionBits inOptions, HIRect* outFrame, CGImageRef* outImage)
{
	if (!isLiveView(inView) || !outImage)
		return paramErr;
	*outImage = NULL;
	if (inOptions)
		return paramErr;
	CGRect frame = windowFrame(inView);
	double width = ceil(frame.size.width), height = ceil(frame.size.height);

	if (!isfinite(width) || !isfinite(height) || width <= 0 || height <= 0 || width > INT32_MAX / 4 ||
		height > INT32_MAX / (4 * width))
		return paramErr;
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	if (!space)
		return memFullErr;
	CGContextRef context = CGBitmapContextCreate(NULL, width, height, 8, 0, space, (CGBitmapInfo) kCGImageAlphaPremultipliedLast);
	CGColorSpaceRelease(space);
	if (!context)
		return memFullErr;
	CGContextTranslateCTM(context, -frame.origin.x, height + frame.origin.y);
	CGContextScaleCTM(context, 1, -1);
	drawView(inView, context, frame, frame, false, true);
	*outImage = CGBitmapContextCreateImage(context);
	CGContextRelease(context);
	if (!*outImage)
		return memFullErr;
	if (outFrame)
		*outFrame = inView->frame;
	return noErr;
}

OSStatus HIViewCopyShape(HIViewRef inView, HIViewPartCode inPart, HIShapeRef* outShape)
{
	if (!isLiveView(inView) || !outShape)
		return paramErr;
	*outShape = NULL;

	EventRef event = createNotification(inView, kEventControlGetPartRegion);
	if (!event)
		return memFullErr;
	Boolean prefersShape = true;
	OSStatus status = SetEventParameter(event, kEventParamControlPart, typeControlPartCode, sizeof(inPart), &inPart);
	if (status == noErr)
		status = SetEventParameter(event, kEventParamControlPrefersShape, typeBoolean, sizeof(prefersShape), &prefersShape);
	if (status == noErr)
		status = SendEventToEventTargetWithOptions(event, inView->target, kEventTargetDontPropagate);
	if (status == noErr)
		status = GetEventParameter(event, kEventParamShape, typeHIShapeRef, NULL, sizeof(*outShape), NULL, outShape);
	ReleaseEvent(event);
	if (status != eventNotHandledErr)
		return status;

	HIRect bounds;
	HIViewGetBounds(inView, &bounds);
	switch (inPart)
	{
		case kHIViewEntireView:
		case kHIViewStructureMetaPart:
		case kHIViewContentMetaPart:
		case kHIViewClickableMetaPart:
			*outShape = HIShapeCreateWithRect(&bounds);
			break;
		case kHIViewOpaqueMetaPart:
			*outShape = HIShapeCreateEmpty();
			break;
		default:
			return eventNotHandledErr;
	}
	return *outShape ? noErr : memFullErr;
}

#endif
