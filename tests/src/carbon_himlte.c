/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "carbon_hiview_check.h"
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

static OSStatus find(const TXNMatchTextRecord* match, TXNDataType type, TXNMatchOptions options, const void* text,
	TextEncoding encoding, TXNOffset start, ByteCount length, TXNOffset* foundStart, TXNOffset* foundEnd,
	Boolean* found, UInt32 data)
{
	*found = length > 0;
	*foundStart = start;
	*foundEnd = start + length;
	return noErr;
}

static CFStringRef nameMapper(CFStringRef name, UInt32 command, void* data)
{
	return data;
}

static CFStringRef keyMapper(TXNActionKey key, UInt32 command)
{
	return CFSTR("Mapped action key");
}

static void menuSetup(MenuRef menu, TXNObject object, void* data)
{
	(*(unsigned*) data)++;
}

static unsigned scrollCalls;

static void scrollInfo(SInt32 value, SInt32 max, TXNScrollBarOrientation orientation, SInt32 data)
{
	scrollCalls += data;
}

static int testTextView(void)
{
	HIRect frame = CGRectMake(0, 0, 120, 45);
	HIViewRef view = NULL;
	CHECK(HITextViewCreate(&frame, 0, 0, &view) == noErr && view);
	TXNObject object = HITextViewGetTXNObject(view);
	CHECK(object);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	const CGFloat components[] = { 0.1, 0.3, 0.5, 1 };
	CGColorRef background = CGColorCreate(space, components), copy = NULL;
	CGColorSpaceRelease(space);
	CHECK(background && HITextViewSetBackgroundColor(view, background) == noErr);
	CHECK(HITextViewCopyBackgroundColor(view, &copy) == noErr && CGColorEqualToColor(background, copy));
	CGColorRelease(copy);
	CGColorRelease(background);

	const TXNCommandEventSupportOptions edit = kTXNSupportEditCommandProcessing | kTXNSupportEditCommandUpdating;
	TXNCommandEventSupportOptions options = 0;
	CHECK(TXNSetCommandEventSupport(object, edit) == noErr);
	CHECK(TXNGetCommandEventSupport(object, &options) == noErr && (options & edit) == edit);
	CHECK(TXNGetCommandEventSupport(object, NULL) == paramErr);
	CHECK(TXNSetEventTarget(object, (HIObjectRef) view) == noErr);
	HIObjectRef target = NULL;
	CHECK(TXNGetEventTarget(object, &target) == noErr && target == (HIObjectRef) view);
	HIObjectRef accessible = NULL;
	CHECK(TXNGetAccessibilityHIObject(object, &accessible) == noErr && accessible);
	CHECK(TXNGetAccessibilityHIObject(object, NULL) == paramErr);
	CHECK(TXNSetSpellCheckAsYouType(object, false) == noErr && !TXNGetSpellCheckAsYouType(object));
	unsigned calls = 0;
	TXNContextualMenuSetupUPP menu = NewTXNContextualMenuSetupUPP(menuSetup);
	CHECK(TXNSetContextualMenuSetup(object, menu, &calls) == noErr);
	CHECK(TXNSetContextualMenuSetup(object, NULL, NULL) == noErr);
	DisposeTXNContextualMenuSetupUPP(menu);

	const UniChar text[] = { 't', 'e', 'x', 't' };
	CHECK(TXNSetData(object, kTXNUnicodeTextData, text, sizeof(text), 0, 0) == noErr);
	EventRef event;
	CHECK(CreateEvent(NULL, kEventClassCommand, kEventCommandProcess, 0, 0, &event) == noErr);
	HICommand select = { .commandID = kHICommandSelectAll };
	CHECK(SetEventParameter(event, kEventParamDirectObject, typeHICommand, sizeof(select), &select) == noErr);
	CHECK(SendEventToEventTarget(event, HIObjectGetEventTarget(target)) == noErr);
	ReleaseEvent(event);
	TXNOffset start = 1, end = 0;
	TXNGetSelection(object, &start, &end);
	CHECK(start == 0 && end == 4);
#if defined(DARLING)
	AXUIElementRef element = AXUIElementCreateWithHIObjectAndIdentifier(accessible, 0);
	CHECK(element);
	CFTypeRef value = NULL;
	CHECK(AXUIElementCopyAttributeValue(element, CFSTR("AXValue"), &value) == kAXErrorSuccess &&
		value && CFEqual(value, CFSTR("text")));
	CFRelease(value);
	CFRelease(element);
#endif

	CHECK(TXNClearActionChangeCount(object, kTXNAllCountMask) == noErr);
	CHECK(TXNClearCountForActionType(object, CFSTR("Tracked action")) == noErr);
	CHECK(TXNBeginActionGroup(object, CFSTR("Tracked action")) == noErr);
	CHECK(TXNClear(object) == noErr);
	CHECK(TXNEndActionGroup(object) == noErr);
	ItemCount count = 0;
	CHECK(TXNGetActionChangeCount(object, kTXNTextInputCountMask, &count) == noErr && count > 0);
#if defined(DARLING)
	CHECK(TXNGetCountForActionType(object, CFSTR("Tracked action"), &count) == noErr && count == 1);
#endif
	CHECK(TXNClearCountForActionType(object, CFSTR("Tracked action")) == noErr);
	CHECK(TXNGetCountForActionType(object, CFSTR("Tracked action"), &count) == noErr && count == 0);
	CHECK(TXNClearActionChangeCount(object, kTXNAllCountMask) == noErr);
	CHECK(TXNGetActionChangeCount(object, kTXNAllCountMask, &count) == noErr && count == 0);
	CHECK(TXNSetEventTarget(object, NULL) == noErr);
	CHECK(TXNGetEventTarget(object, &target) == noErr && !target);
	CFRelease(view);
	return 0;
}

int main(void)
{
	HIRect frame = CGRectMake(0, 0, 80, 36);
	TXNObject object = NULL;
	CHECK(TXNInitTextension(NULL, 0, 0) == noErr);
	CHECK(TXNCreateObject(&frame, 0, &object) == noErr && object);
	const UniChar text[] = { 'a', 'b', 'c', '\r', 'd', 'e', 'f' };
	CHECK(TXNSetData(object, kTXNUnicodeTextData, text, sizeof(text), 0, 0) == noErr);
	ItemCount runs = 0;
	CHECK(TXNCountRunsInRange(object, 0, 7, &runs) == noErr && runs == 1);
	TXNOffset start = 0, end = 0;
	TXNDataType type = 0;
#if defined(DARLING)
	CHECK(TXNGetIndexedRunInfoFromRange(object, 0, 0, 7, &start, &end, &type, 0, NULL) == noErr);
	CHECK(start == 0 && end == 7 && type == kTXNUnicodeTextData);
	CHECK(TXNGetIndexedRunInfoFromRange(object, 1, 0, 7, &start, &end, &type, 0, NULL) != noErr);
#endif
	CFDataRef flat = NULL;
	CHECK(TXNFlattenObjectToCFDataRef(object, kTXNTextData, &flat) == noErr && CFDataGetLength(flat) == 7);
	CHECK(memcmp(CFDataGetBytePtr(flat), "abc", 3) == 0);
	CFRelease(flat);

	TXNFindUPP finder = NewTXNFindUPP(find);
	Boolean found = false;
	CHECK(InvokeTXNFindUPP(NULL, kTXNUnicodeTextData, 0, text, 0, 2, 4,
		&start, &end, &found, 0, finder) == noErr && found && start == 2 && end == 6);
	DisposeTXNFindUPP(finder);
	TXNContextualMenuSetupUPP menu = NewTXNContextualMenuSetupUPP(menuSetup);
	unsigned calls = 0;
	InvokeTXNContextualMenuSetupUPP(NULL, object, &calls, menu);
	CHECK(calls == 1);
	DisposeTXNContextualMenuSetupUPP(menu);
	TXNActionKeyMapperUPP key = NewTXNActionKeyMapperUPP(keyMapper);
	CHECK(CFEqual(InvokeTXNActionKeyMapperUPP(kTXNTypingAction, 'undo', key), CFSTR("Mapped action key")));
	DisposeTXNActionKeyMapperUPP(key);
	TXNActionNameMapperUPP mapper = NewTXNActionNameMapperUPP(nameMapper);
	CHECK(CFEqual(InvokeTXNActionNameMapperUPP(CFSTR("Original"), 'undo', (void*) CFSTR("Mapped"), mapper), CFSTR("Mapped")));
	CHECK(TXNSetActionNameMapper(object, mapper, CFSTR("Mapped")) == noErr);
	CHECK(TXNSetSelection(object, 0, 0) == noErr);
	CHECK(TXNBeginActionGroup(object, CFSTR("Edit")) == noErr);
	EventRecord input = { 0 };
	input.what = keyDown;
	input.message = 'x';
	TXNKeyDown(object, &input);
	input.message = 'y';
	TXNKeyDown(object, &input);
	CHECK(TXNEndActionGroup(object) == noErr);
	CFStringRef action = NULL;
	CHECK(TXNCanUndoAction(object, &action) && action);
	CFRelease(action);
	TXNUndo(object);
	CHECK(TXNCanRedoAction(object, &action) && action);
	CFRelease(action);
	CHECK(TXNSetActionNameMapper(object, NULL, NULL) == noErr);
	DisposeTXNActionNameMapperUPP(mapper);

	HIRect view = CGRectMake(0, 0, 70, 24), destination = CGRectMake(0, 0, 70, 120), returned;
	TXNSetHIRectBounds(object, &view, &destination, false);
	TXNRecalcTextLayout(object);
	CHECK(TXNGetHIRect(object, kTXNViewRectKey, &returned) == noErr && returned.size.width == 70);
	Rect qdView;
	TXNLongRect qdDest, qdText;
	CHECK(TXNGetRectBounds(object, &qdView, &qdDest, &qdText) == noErr && qdView.right == 70);
	HIPoint location;
	TXNOffset offset;
	CHECK(TXNOffsetToHIPoint(object, 0, &location) == noErr);
	CHECK(TXNHIPointToOffset(object, &location, &offset) == noErr && offset == 0);
	TXNScrollInfoUPP scroll = NewTXNScrollInfoUPP(scrollInfo);
	InvokeTXNScrollInfoUPP(0, 0, kTXNVertical, 1, scroll);
	CHECK(scrollCalls == 1);
	TXNRegisterScrollInfoProc(object, scroll, 1);
	SInt32 dx = 0, dy = 20;
	CHECK(TXNScroll(object, kTXNScrollUnitsInPixels, kTXNScrollUnitsInPixels, &dy, &dx) == noErr);
	CHECK(TXNSetScrollbarState(object, kScrollBarsAlwaysActive) == noErr);
	TXNRegisterScrollInfoProc(object, NULL, 0);
	DisposeTXNScrollInfoUPP(scroll);

	Rect box = { 0, 0, 36, 80 };
	WindowRef window = NULL;
	CHECK(CreateNewWindow(kDocumentWindowClass, 0, &box, &window) == noErr);
	Boolean attached = true;
	CHECK(TXNIsObjectAttachedToSpecificWindow(object, window, &attached) == noErr && !attached);
	CHECK(TXNAttachObjectToWindowRef(object, window) == noErr);
	CHECK(TXNIsObjectAttachedToSpecificWindow(object, window, &attached) == noErr && attached);
	SetPortWindowPort(window);
	CHECK(TXNDrawObject(object, &frame, kTXNDrawItemTextMask) == noErr);
	TXNTextBoxOptionsData options = { 0 };
	options.optionTags = kTXNDontDrawTextMask;
	CHECK(TXNDrawUnicodeTextBox(text, 3, &box, NULL, &options) == noErr);
	CFArrayRef types = NULL;
	CHECK(TXNCopyTypeIdentifiersForRange(object, 0, 3, &types) == noErr && CFArrayGetCount(types) > 0);
	CFRelease(types);

	char path[] = "/tmp/carbon-mlte-XXXXXX";
	int fd = mkstemp(path);
	CHECK(fd >= 0);
	close(fd);
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*) path, strlen(path), false);
	CHECK(url);
	CHECK(TXNWriteRangeToCFURL(object, 0, 3, NULL, NULL, url) == noErr);
	CHECK(TXNReadFromCFURL(object, 0, 3, NULL, url, NULL) == noErr);
	CHECK(TXNSetDataFromCFURLRef(object, url, 0, 3) == noErr);
	CFRelease(url);
	unlink(path);

	TXNMacOSPreferredFontDescription font = { .fontID = 1, .pointSize = 12 << 16 };
	TXNMacOSPreferredFontDescription defaultFont;
	ItemCount count = 1;
	CHECK(TXNSetFontDefaults(object, 1, &font) == noErr);
	CHECK(TXNGetFontDefaults(object, &count, &defaultFont) == noErr && count == 1);
	CHECK(defaultFont.fontID == font.fontID && defaultFont.pointSize == font.pointSize);
	MenuRef fontMenu = NULL, gotMenu = NULL;
	TXNFontMenuObject fontMenuObject;
	CHECK(CreateNewMenu(128, 0, &fontMenu) == noErr);
	CHECK(TXNNewFontMenuObject(fontMenu, 128, 512, &fontMenuObject) == noErr);
	CHECK(TXNGetFontMenuHandle(fontMenuObject, &gotMenu) == noErr && gotMenu == fontMenu);
	CHECK(TXNPrepareFontMenu(object, fontMenuObject) == noErr);
	if (CountMenuItems(fontMenu))
		TXNDoFontMenuSelection(object, fontMenuObject, 128, 1);
	CHECK(TXNDisposeFontMenuObject(fontMenuObject) == noErr);
	ReleaseMenu(fontMenu);
	CHECK(TXNPageSetup(NULL) != noErr && TXNPrint(NULL) != noErr);
	CHECK(TXNDragTracker(object, 1, kDragTrackingEnterWindow, window, NULL, false) != noErr);
	CHECK(TXNDragReceiver(object, 1, window, NULL, false) != noErr);
	CHECK(testTextView() == 0);
	TXNDeleteObject(object);
	DisposeWindow(window);
	TXNTerminateTextension();
	return 0;
}
