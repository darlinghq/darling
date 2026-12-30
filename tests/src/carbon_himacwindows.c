/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "carbon_hiview_check.h"
#include <CarbonCore/Collections.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static long windowDef(short variation, WindowRef window, short message, long param)
{
	return variation + message + param;
}

static OSStatus paint(GDHandle device, GrafPtr port, WindowRef window, RgnHandle client, RgnHandle system, void* data)
{
	(*(unsigned*) data)++;
	return noErr;
}

static int testResourceWindow(void)
{
	char path[] = "/tmp/carbon-window-XXXXXX";
	CHECK(mkdtemp(path));
	FSRef directory, file;
	CHECK(FSPathMakeRef((const UInt8*) path, &directory, NULL) == noErr);
	const UniChar filename[] = { 'w' };
	CHECK(FSCreateResourceFile(&directory, 1, filename, kFSCatInfoNone, NULL, 0, NULL, &file, NULL) == noErr);
	ResFileRefNum previous = CurResFile(), ref;
	CHECK(FSOpenResourceFile(&file, 0, NULL, fsRdWrPerm, &ref) == noErr);
	UseResFile(ref);
	const unsigned char bytes[] = { 0, 40, 0, 40, 0, 94, 0, 144, 0, 0, 0, 0, 1, 0,
		0, 0, 0, 42, 4, 'T', 'e', 's', 't', 0 };
	const unsigned char empty[] = { 0 };
	Handle resource = NewHandle(sizeof(bytes));
	CHECK(resource);
	memcpy(*resource, bytes, sizeof(bytes));
	AddResource(resource, 'WIND', 190, empty);
	CHECK(ResError() == noErr);

	WindowRef window = NULL;
	CHECK(CreateWindowFromResource(191, &window) != noErr && !window);
#if defined(DARLING)
	CHECK(CreateWindowFromResource(190, &window) == noErr && window);
	CFStringRef title = NULL;
	CHECK(CopyWindowTitleAsCFString(window, &title) == noErr && CFEqual(title, CFSTR("Test")));
	CFRelease(title);
	CHECK(GetWRefCon(window) == 42);
	DisposeWindow(window);
#endif
	CloseResFile(ref);
	UseResFile(previous);
	CHECK(FSDeleteObject(&file) == noErr && rmdir(path) == 0);
	WindowDefSpec definition = { .defType = kWindowDefProcID, .u.procID = 0 };
	CHECK(RegisterWindowDefinition(190, &definition) == noErr);
	CHECK(RegisterWindowDefinition(190, NULL) == noErr);
	return 0;
}

static int testWindowFeatures(WindowRef window, WindowRef other, WindowRef drawer)
{
	WindowDefPartCode part;
	CHECK(GetWindowWidgetHilite(window, &part) == noErr && part == wNoHit);
	WindowActivationScope scope;
	CHECK(GetWindowActivationScope(window, &scope) == noErr);
	CHECK(SetWindowActivationScope(window, kWindowActivationScopeNone) == noErr);
	CHECK(GetWindowActivationScope(window, &scope) == noErr && scope == kWindowActivationScopeNone);
	CHECK(SetWindowActivationScope(window, kWindowActivationScopeIndependent) == noErr);
	UInt32 features = 0;
	CHECK(GetWindowFeatures(window, &features) == noErr && (features & kWindowCanCollapse));
	CHECK(HIWindowChangeFeatures(window, 0, 0) == noErr);
	CHECK(GetWindowFeatures(window, &features) == noErr && (features & kWindowCanCollapse));
	HIWindowAvailability availability;
	CHECK(HIWindowChangeAvailability(window, kHIWindowExposeHidden, 0) == noErr);
	CHECK(HIWindowGetAvailability(window, &availability) == noErr && (availability & kHIWindowExposeHidden));
	CHECK(HIWindowChangeAvailability(window, 0, kHIWindowExposeHidden) == noErr);
	CHECK(HIWindowGetAvailability(window, &availability) == noErr && !(availability & kHIWindowExposeHidden));

	CGrafPtr saved;
	GetPort(&saved);
	SetPortWindowPort(window);
	CHECK(SetThemeTextColorForWindow(window, true, 32, true) == noErr);
	PixPatHandle pattern = NewPixPat(), copied = NewPixPat();
	CHECK(pattern && copied);
	RGBColor color = { 0x3210, 0x7654, 0xfedc };
	MakeRGBPat(pattern, &color);
	CHECK(SetWindowContentPattern(window, pattern) == noErr && GetWindowContentPattern(window, copied) == noErr);
	DisposePixPat(copied);
	DisposePixPat(pattern);
	SetPort(saved);
	WindowPaintUPP painter = NewWindowPaintUPP(paint);
	unsigned paintCalls = 0;
	CHECK(InstallWindowContentPaintProc(window, painter, kWindowPaintProcOptionsNone, &paintCalls) == noErr);
	CHECK(InstallWindowContentPaintProc(window, NULL, kWindowPaintProcOptionsNone, NULL) == noErr);
	DisposeWindowPaintUPP(painter);

	HISize minimum = { 20, 25 }, maximum = { 180, 160 }, actualMin, actualMax;
	CHECK(SetWindowResizeLimits(window, &minimum, &maximum) == noErr);
	CHECK(GetWindowResizeLimits(window, &actualMin, &actualMax) == noErr);
	CHECK(CGSizeEqualToSize(actualMin, minimum) && CGSizeEqualToSize(actualMax, maximum));
	CHECK(SetWindowResizeLimits(window, &maximum, &minimum) != noErr);
	Rect changed;
	CHECK(!ResizeWindow(NULL, (Point) { 0, 0 }, NULL, &changed));

	RgnHandle outline = NewRgn();
	DragReference drag = NULL;
	CHECK(outline && BeginWindowProxyDrag(window, &drag, outline) != noErr && !drag);
	CHECK(EndWindowProxyDrag(window, NULL) != noErr);
	CHECK(TrackWindowProxyFromExistingDrag(window, (Point) { 0, 0 }, NULL, outline) != noErr);
	DisposeRgn(outline);
	EventRef event;
	CHECK(CreateEvent(NULL, kEventClassKeyboard, kEventRawKeyDown, 0, 0, &event) == noErr);
	CHECK(!IsWindowPathSelectEvent(window, event));
	ReleaseEvent(event);
	CHECK(HiliteWindowFrameForDrag(window, true) == noErr);
	CHECK(HiliteWindowFrameForDrag(window, false) == noErr);
	CHECK(TransitionWindowAndParent(drawer, other, kWindowFadeTransitionEffect, kWindowHideTransitionAction, NULL) == noErr);
	CHECK(!IsWindowVisible(drawer));
#if defined(DARLING)
	CGrafPtr context = NULL;
	CHECK(CreateQDContextForCollapsedWindowDockTile(window, &context) == unimpErr && !context);
	CHECK(ReleaseQDContextForCollapsedWindowDockTile(window, context) == unimpErr);
	CHECK(UpdateCollapsedWindowDockTile(window) == unimpErr);
	CHECK(SetWindowDockTileMenu(window, NULL) == unimpErr && !GetWindowDockTileMenu(window));
	CHECK(HIWindowSetToolbarView(window, NULL) == noErr);
#else
	CHECK(CreateQDContextForCollapsedWindowDockTile(NULL, NULL) != noErr);
	CHECK(ReleaseQDContextForCollapsedWindowDockTile(NULL, NULL) != noErr);
	CHECK(UpdateCollapsedWindowDockTile(NULL) != noErr);
	CHECK(SetWindowDockTileMenu(NULL, NULL) != noErr);
#endif
	CHECK(HIWindowInvalidateShadow(window) == noErr);
	CHECK(!GetWindowStructurePort(NULL));
	return 0;
}

static int testGroupOptions(WindowGroupRef group, WindowGroupRef sibling)
{
	CHECK(ChangeWindowGroupAttributes(group, kWindowGroupAttrMoveTogether, 0) == noErr);
	WindowGroupAttributes attributes = 0;
	CHECK(GetWindowGroupAttributes(group, &attributes) == noErr && (attributes & kWindowGroupAttrMoveTogether));
	CHECK(ChangeWindowGroupAttributes(group, 0, kWindowGroupAttrMoveTogether) == noErr);
	CGWindowLevel level = 0;
	CHECK(SetWindowGroupLevelOfType(group, kWindowGroupLevelInactive, 4) == noErr);
	CHECK(GetWindowGroupLevelOfType(group, kWindowGroupLevelInactive, &level) == noErr && level == 4);
	CHECK(SetWindowGroupLevelOfType(group, kWindowGroupLevelPromoted, 6) == noErr);
	CHECK(GetWindowGroupLevelOfType(group, kWindowGroupLevelPromoted, &level) == noErr && level == 6);
	CHECK(SendWindowGroupBehind(group, sibling) == noErr);
	DebugPrintWindowGroup(group);
	DebugPrintAllWindowGroups();
	return 0;
}

int main(void)
{
	WindowDefUPP definition = NewWindowDefUPP(windowDef);
	CHECK(InvokeWindowDefUPP(2, NULL, 3, 5, definition) == 10);
	DisposeWindowDefUPP(definition);
	WindowPaintUPP painter = NewWindowPaintUPP(paint);
	unsigned paintCalls = 0;
	CHECK(InvokeWindowPaintUPP(NULL, NULL, NULL, NULL, NULL, &paintCalls, painter) == noErr && paintCalls == 1);
	DisposeWindowPaintUPP(painter);

	Rect rect = { 30, 40, 100, 160 };
	WindowRef back = NULL, front = NULL, drawer = NULL;
	CHECK(IsValidWindowClass(kDocumentWindowClass) && !IsValidWindowClass(kAllWindowClasses));
	WindowAttributes attrs = kWindowCompositingAttribute | kWindowCollapseBoxAttribute;
	CHECK((GetAvailableWindowAttributes(kDocumentWindowClass) & attrs) == attrs);
	CHECK(CreateNewWindow(kDocumentWindowClass, attrs, &rect, &back) == noErr);
	CHECK(CreateNewWindow(kDocumentWindowClass, attrs, &rect, &front) == noErr);
	CHECK(IsWindowCollapsable(front));
	ItemCount initial = GetWindowRetainCount(front);
	UInt32 owners = 0;
	CHECK(RetainWindow(front) == noErr && GetWindowRetainCount(front) == initial + 1);
	CHECK(CloneWindow(front) == noErr && GetWindowOwnerCount(front, &owners) == noErr && owners == initial + 2);
	CHECK(ReleaseWindow(front) == noErr && GetWindowRetainCount(front) == initial + 1);
	CHECK(ReleaseWindow(front) == noErr && GetWindowRetainCount(front) == initial);

	MacShowWindow(back);
	MacShowWindow(front);
	CHECK(MacIsWindowVisible(front));
	MacMoveWindow(front, 45, 50, true);
	WindowRef found = NULL;
	Point point = { 60, 55 };
	CHECK(MacFindWindow(point, &found) == inContent && found == front);
	CHECK(MacGetNextWindow(front) == back && GetPreviousWindow(back) == front);
	WindowLatentVisibility latent = 0;
	IsWindowLatentVisible(front, &latent);
	CHECK(latent == 0);

	CHECK(HIWindowChangeClass(back, kDocumentWindowClass) == noErr);
	WindowPartCode part = inDesk;
	CHECK(FindWindowOfClass(&point, kDocumentWindowClass, &found, &part) == noErr && found == front);
	WindowModality modality;
	CHECK(SetWindowModality(front, kWindowModalityAppModal, NULL) == noErr);
	CHECK(GetWindowModality(front, &modality, NULL) == noErr && modality == kWindowModalityAppModal);
	CHECK(SetWindowModality(front, kWindowModalityNone, NULL) == noErr);
	CHECK(!HIWindowIsDocumentModalTarget(front, NULL));

	RgnHandle exposed = NewRgn();
	Rect scroll = { 0, 0, 20, 20 };
	CHECK(exposed && ScrollWindowRect(front, &scroll, 4, 0, kScrollWindowNoOptions, exposed) == noErr);
	Rect exposedBounds;
	GetRegionBounds(exposed, &exposedBounds);
	CHECK(exposedBounds.left == 0 && exposedBounds.right == 4);
	RectRgn(exposed, &scroll);
	CHECK(ScrollWindowRegion(front, exposed, 0, 4, kScrollWindowNoOptions, exposed) == noErr);
	GetRegionBounds(exposed, &exposedBounds);
	CHECK(exposedBounds.top == 0 && exposedBounds.bottom == 4);
	DisposeRgn(exposed);
#if defined(DARLING)
	CHECK(ReshapeCustomWindow(front) == paramErr);
#endif

	WindowGroupRef group = NULL;
	CHECK(CreateWindowGroup(0, &group) == noErr);
	ItemCount groups = GetWindowGroupRetainCount(group);
	CHECK(SetWindowGroup(front, group) == noErr && GetWindowGroupRetainCount(group) == groups + 1);
	CHECK(IsWindowContainedInGroup(front, group));
	CHECK(SetWindowGroupName(group, CFSTR("Test group")) == noErr);
	CFStringRef label = NULL;
	CHECK(CopyWindowGroupName(group, &label) == noErr && CFEqual(label, CFSTR("Test group")));
	CFRelease(label);
	WindowGroupAttributes groupAttributes;
	CHECK(GetWindowGroupAttributes(group, &groupAttributes) == noErr && groupAttributes == 0);

	CHECK(SetWindowGroupOwner(group, front) == noErr && GetWindowGroupOwner(group) == front);
	WindowGroupRef sibling = NULL;
	CHECK(CreateWindowGroup(0, &sibling) == noErr);
	CHECK(GetWindowGroupSibling(group, kNextWindowGroup) == sibling ||
		GetWindowGroupSibling(group, kPreviousWindowGroup) == sibling);
	CHECK(testGroupOptions(group, sibling) == 0);
	ReleaseWindowGroup(sibling);
	void* items[1];
	ItemCount itemCount = 0;
	CHECK(CountWindowGroupContents(group, kWindowGroupContentsReturnWindows) == 1);
	CHECK(GetWindowGroupContents(group, kWindowGroupContentsReturnWindows, 1, &itemCount, items) == noErr);
	CHECK(itemCount == 1 && items[0] == front);
	UInt32 index = 0;
	CHECK(GetIndexedWindow(group, 1, kWindowGroupContentsReturnWindows, &found) == noErr && found == front);
	CHECK(GetWindowIndex(front, group, kWindowGroupContentsReturnWindows, &index) == noErr && index == 1);
	Collection collection = NewCollection();
	CHECK(collection);
	CHECK(SetWindowTitleWithCFString(front, CFSTR("Saved title")) == noErr);
	CHECK(StoreWindowIntoCollection(front, collection) == noErr);
	WindowRef restored = NULL;
	CHECK(CreateWindowFromCollection(collection, &restored) == noErr && restored);
	CHECK(CopyWindowTitleAsCFString(restored, &label) == noErr && CFEqual(label, CFSTR("Saved title")));
	CFRelease(label);
	DisposeWindow(restored);
	DisposeCollection(collection);

	CHECK(SetWindowAlternateTitle(front, CFSTR("Alternate title")) == noErr);
	CHECK(CopyWindowAlternateTitle(front, &label) == noErr && CFEqual(label, CFSTR("Alternate title")));
	CFRelease(label);
	Rect widths;
	CHECK(GetWindowStructureWidths(front, &widths) == noErr && widths.top > 0);
	Rect createdState;
	CHECK(SetWindowIdealUserState(front, &rect) == noErr);
	CHECK(GetWindowIdealUserState(front, &createdState) == noErr && EqualRect(&rect, &createdState));

	OSType creator = 'tstW', key = 'prop';
	CHECK(SetWindowProperty(front, creator, key, sizeof(owners), &owners) == noErr);
	CHECK(ChangeWindowPropertyAttributes(front, creator, key, kWindowPropertyPersistent, 0) == noErr);
	UInt32 attributes = 0;
	CHECK(GetWindowPropertyAttributes(front, creator, key, &attributes) == noErr && (attributes & kWindowPropertyPersistent));
	CHECK(GetWindowPropertyAttributes(front, creator, 'miss', &attributes) == errWindowPropertyNotFound);

	CHECK(CreateNewWindow(kDrawerWindowClass, kWindowCompositingAttribute, &rect, &drawer) == noErr);
	CHECK(SetDrawerOffsets(drawer, 3, 4) == noErr);
	float leading = 0, trailing = 0;
	CHECK(GetDrawerOffsets(drawer, &leading, &trailing) == noErr && leading == 3 && trailing == 4);
	HIWindowScaleMode mode;
	float scale = 0;
	CHECK(HIWindowGetScaleMode(front, &mode, &scale) == noErr && scale > 0);

	RgnHandle region = NewRgn();
	CHECK(region && GetAvailableWindowPositioningRegion(GetMainDevice(), region) == noErr && !EmptyRgn(region));
#if defined(DARLING)
	// Give the tracking loop a mouse-up so the test does not wait for live input.
	EventRef mouseUp;
	const HIPoint location = CGPointMake(point.h, point.v);
	CHECK(CreateEvent(NULL, kEventClassMouse, kEventMouseUp, 0, 0, &mouseUp) == noErr);
	CHECK(SetEventParameter(mouseUp, kEventParamMouseLocation, typeHIPoint, sizeof(location), &location) == noErr);
	CHECK(PostEventToQueue(GetCurrentEventQueue(), mouseUp, kEventPriorityHigh) == noErr);
	ReleaseEvent(mouseUp);
	CHECK(DragTheRgn(region, point, NULL, NULL, 0, NULL) == 0);
#endif
	DisposeRgn(region);
	CHECK(testResourceWindow() == 0);
	CHECK(testWindowFeatures(front, back, drawer) == 0);
	DisposeWindow(drawer);
	DisposeWindow(front);
	DisposeWindow(back);
	ReleaseWindowGroup(group);
	return 0;
}
