/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "carbon_hiview_check.h"

struct ScrollState {
	HIPoint origin;
	unsigned moves;
};

static OSStatus scrollEvents(EventHandlerCallRef next, EventRef event, void* data)
{
	struct ScrollState* scroll = data;
	if (GetEventKind(event) == kEventScrollableScrollTo)
	{
		OSStatus status = GetEventParameter(event, kEventParamOrigin, typeHIPoint, NULL,
			sizeof(scroll->origin), NULL, &scroll->origin);
		if (status == noErr)
			scroll->moves++;
		return status;
	}
	HISize image = { 280, 320 }, visible = { 100, 80 }, line = { 10, 8 };
	SetEventParameter(event, kEventParamImageSize, typeHISize, sizeof(image), &image);
	SetEventParameter(event, kEventParamViewSize, typeHISize, sizeof(visible), &visible);
	SetEventParameter(event, kEventParamLineSize, typeHISize, sizeof(line), &line);
	SetEventParameter(event, kEventParamOrigin, typeHIPoint, sizeof(scroll->origin), &scroll->origin);
	return noErr;
}

static int testScrolling(WindowRef window, HIViewRef parent)
{
	HIViewRef scroll = NULL, document = NULL;
	CHECK(HIScrollViewCreate(kHIScrollViewOptionsVertScroll | kHIScrollViewOptionsHorizScroll |
		kHIScrollViewOptionsAllowGrow, &scroll) == noErr && scroll);
	HIRect frame = CGRectMake(0, 0, 120, 100);
	CHECK(HIViewSetFrame(scroll, &frame) == noErr);
	CHECK(HIViewAddSubview(parent, scroll) == noErr);
	CHECK(HIScrollViewSetScrollBarAutoHide(scroll, true) == noErr && HIScrollViewGetScrollBarAutoHide(scroll));
	CHECK(HIScrollViewSetScrollBarAutoHide(scroll, false) == noErr && !HIScrollViewGetScrollBarAutoHide(scroll));

	Rect bounds = { 0, 0, 100, 120 };
	CHECK(CreateUserPaneControl(window, &bounds, kControlSupportsEmbedding, &document) == noErr);
	struct ScrollState state = { { 0, 0 }, 0 };
	const EventTypeSpec events[] = {
		{ kEventClassScrollable, kEventScrollableGetInfo }, { kEventClassScrollable, kEventScrollableScrollTo },
	};
	EventHandlerRef handler = NULL;
	CHECK(InstallControlEventHandler(document, scrollEvents, GetEventTypeCount(events), events, &state, &handler) == noErr);
	CHECK(HIViewAddSubview(scroll, document) == noErr);
	CHECK(HIScrollViewCanNavigate(scroll, kHIScrollViewScrollToBottom));
	CHECK(HIScrollViewNavigate(scroll, kHIScrollViewScrollToBottom) == noErr);
	CHECK(state.origin.y == 240 && state.moves != 0 && !HIScrollViewCanNavigate(scroll, kHIScrollViewScrollToBottom));
	CHECK(HIScrollViewNavigate(scroll, kHIScrollViewPageUp) == noErr && state.origin.y == 160);

	HIViewRef grow = NULL;
	for (HIViewRef view = HIViewGetFirstSubview(scroll); view; view = HIViewGetNextView(view))
	{
		HIViewKind kind;
		if (HIViewGetKind(view, &kind) == noErr && kind.kind == kControlKindHIGrowBoxView)
			grow = view;
	}
	CHECK(grow);
	CHECK(HIGrowBoxViewSetTransparent(grow, true) == noErr && HIGrowBoxViewIsTransparent(grow));
	CHECK(HIGrowBoxViewSetTransparent(grow, false) == noErr && !HIGrowBoxViewIsTransparent(grow));
	RemoveEventHandler(handler);
	CFRelease(scroll);
	return 0;
}

static int testFields(HIViewRef parent)
{
	HIRect bounds = CGRectMake(2, 102, 110, 22);
	HIViewRef combo = NULL, search = NULL;
	const void* strings[] = { CFSTR("Beta"), CFSTR("Delta") };
	CFArrayRef items = CFArrayCreate(NULL, strings, 2, &kCFTypeArrayCallBacks);
	CHECK(items);
	CHECK(HIComboBoxCreate(&bounds, CFSTR("Text"), NULL, items, kHIComboBoxNoAttributes, &combo) == noErr && combo);
	CFRelease(items);
	CHECK(HIViewAddSubview(parent, combo) == noErr && HIComboBoxGetItemCount(combo) == 2);
	CHECK(HIComboBoxInsertTextItemAtIndex(combo, 0, CFSTR("Alpha")) == noErr);
	CFIndex index = -1;
	CHECK(HIComboBoxAppendTextItem(combo, CFSTR("Gamma"), &index) == noErr && index == 3);
	CFStringRef label = NULL;
	CHECK(HIComboBoxCopyTextItemAtIndex(combo, 0, &label) == noErr && CFEqual(label, CFSTR("Alpha")));
	CFRelease(label);
	CHECK(HIComboBoxCopyTextItemAtIndex(combo, 4, &label) != noErr);
	CHECK(HIComboBoxRemoveItemAtIndex(combo, 0) == noErr && HIComboBoxGetItemCount(combo) == 3);
	CHECK(HIComboBoxRemoveItemAtIndex(combo, 3) != noErr);
	OptionBits attributes = 0;
	CHECK(HIComboBoxChangeAttributes(combo, kHIComboBoxAutoCompletionAttribute, 0) == noErr);
	CHECK(HIComboBoxGetAttributes(combo, &attributes) == noErr && (attributes & kHIComboBoxAutoCompletionAttribute));
	CHECK(HIComboBoxSetListVisible(combo, false) == noErr && !HIComboBoxIsListVisible(combo));

	MenuRef menu = NULL, returned = NULL;
	CHECK(CreateNewMenu(199, 0, &menu) == noErr);
	bounds.origin.y += 24;
	CHECK(HISearchFieldCreate(&bounds, kHISearchFieldAttributesSearchIcon, NULL, CFSTR("Search text"), &search) == noErr);
	CHECK(HIViewAddSubview(parent, search) == noErr);
	CHECK(HISearchFieldSetSearchMenu(search, menu) == noErr);
	CHECK(HISearchFieldGetSearchMenu(search, &returned) == noErr && returned == menu);
	CHECK(HISearchFieldChangeAttributes(search, kHISearchFieldAttributesCancel, kHISearchFieldAttributesSearchIcon) == noErr);
	CHECK(HISearchFieldGetAttributes(search, &attributes) == noErr &&
		(attributes & kHISearchFieldAttributesCancel) && !(attributes & kHISearchFieldAttributesSearchIcon));
	CHECK(HISearchFieldCopyDescriptiveText(search, &label) == noErr && CFEqual(label, CFSTR("Search text")));
	CFRelease(label);
	CHECK(HISearchFieldSetDescriptiveText(search, CFSTR("Type here")) == noErr);
	CHECK(HISearchFieldCopyDescriptiveText(search, &label) == noErr && CFEqual(label, CFSTR("Type here")));
	CFRelease(label);

	CHECK(!HIMenuViewGetMenu(search));
#if defined(DARLING)
	HIViewRef menuView = NULL;
	CHECK(HIMenuGetContentView(menu, kMenuTypePopUp, &menuView) == noErr && menuView);
	CHECK(HIMenuViewGetMenu(menuView) == menu);
#endif
	ReleaseMenu(menu);
	CFRelease(search);
	CFRelease(combo);
	return 0;
}

static int testSegments(WindowRef window, HIViewRef parent)
{
	HIRect bounds = CGRectMake(0, 152, 100, 24);
	HIViewRef view = NULL;
	CHECK(HISegmentedViewCreate(&bounds, &view) == noErr && view);
	CHECK(HIViewAddSubview(parent, view) == noErr);
	CHECK(HISegmentedViewSetSegmentCount(view, 2) == noErr && HISegmentedViewGetSegmentCount(view) == 2);
	CHECK(HISegmentedViewSetSegmentBehavior(view, 2, kHISegmentBehaviorSticky) == noErr);
	CHECK(HISegmentedViewGetSegmentBehavior(view, 2) == kHISegmentBehaviorSticky);
	CHECK(HISegmentedViewSetSegmentBehavior(view, 0, kHISegmentBehaviorSticky) != noErr);
	CHECK(HISegmentedViewChangeSegmentAttributes(view, 2, kHISegmentSendCmdToUserFocus, 0) == noErr);
	CHECK(HISegmentedViewGetSegmentAttributes(view, 2) & kHISegmentSendCmdToUserFocus);
	CHECK(HISegmentedViewSetSegmentValue(view, 2, 1) == noErr && HISegmentedViewGetSegmentValue(view, 2) == 1);
	CHECK(HISegmentedViewSetSegmentEnabled(view, 2, false) == noErr && !HISegmentedViewIsSegmentEnabled(view, 2));
	CHECK(HISegmentedViewSetSegmentEnabled(view, 2, true) == noErr && HISegmentedViewIsSegmentEnabled(view, 2));
	CHECK(HISegmentedViewSetSegmentCommand(view, 2, 'test') == noErr && HISegmentedViewGetSegmentCommand(view, 2) == 'test');
	CFStringRef label;
	CHECK(HISegmentedViewSetSegmentLabel(view, 2, CFSTR("Choice")) == noErr);
	CHECK(HISegmentedViewCopySegmentLabel(view, 2, &label) == noErr && CFEqual(label, CFSTR("Choice")));
	CFRelease(label);
	Boolean fixed = false;
	CHECK(HISegmentedViewSetSegmentContentWidth(view, 2, true, 44) == noErr);
	CHECK(HISegmentedViewGetSegmentContentWidth(view, 2, &fixed) == 44 && fixed);

	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, 4, 4, 8, 16, space, (CGBitmapInfo) kCGImageAlphaPremultipliedLast);
	CGColorSpaceRelease(space);
	CHECK(context);
	CGContextSetRGBFillColor(context, 1, 0, 0, 1);
	CGContextFillRect(context, CGRectMake(0, 0, 4, 4));
	CGImageRef source = CGBitmapContextCreateImage(context), image = NULL;
	CHECK(source && HICreateTransformedCGImage(source, kHITransformDisabled, &image) == noErr && image);
	CHECK(CGImageGetWidth(image) == 4 && CGImageGetHeight(image) == 4);
	HIViewImageContentInfo content = { kHIViewContentCGImageRef, { .imageRef = image } }, returned;
	CHECK(HISegmentedViewSetSegmentImage(view, 2, &content) == noErr);
	CHECK(HISegmentedViewGetSegmentImageContentType(view, 2) == kHIViewContentCGImageRef);
	CHECK(HISegmentedViewCopySegmentImage(view, 2, &returned) == noErr && returned.u.imageRef);
	CGImageRelease(returned.u.imageRef);
	CGImageRelease(image);
	CGImageRelease(source);
	CGContextRelease(context);

	HIRect hitBounds = CGRectMake(0, 0, 12, 12);
	HIShapeRef shape = HIShapeCreateWithRect(&hitBounds);
	HIViewTrackingAreaRef area = NULL;
	HIViewTrackingAreaID id = UINT64_C(0x8765432112345678), actual = 0;
	CHECK(shape && HIViewNewTrackingArea(view, shape, id, &area) == noErr && area);
	CHECK(HIViewGetTrackingAreaID(area, &actual) == noErr && actual == id);
	CHECK(HIViewChangeTrackingArea(area, shape) == noErr);
	CHECK(HIViewDisposeTrackingArea(area) == noErr);
	CFRelease(shape);
	CHECK(HIViewSetNeedsDisplay(view, true) == noErr && HIViewFlashDirtyArea(window) == noErr);
	CHECK(HISegmentedViewSetSegmentCount(view, 1) == noErr && HISegmentedViewGetSegmentCount(view) == 1);
	CHECK(HISegmentedViewSetSegmentLabel(view, 2, CFSTR("No segment")) != noErr);
	CFRelease(view);
	return 0;
}

int main(void)
{
	Rect bounds = { 30, 30, 240, 260 };
	WindowRef window = NULL;
	CHECK(CreateNewWindow(kDocumentWindowClass, kWindowCompositingAttribute, &bounds, &window) == noErr);
	HIViewRef content = NULL;
	CHECK(HIViewFindByID(HIViewGetRoot(window), kHIViewWindowContentID, &content) == noErr && content);
	ShowWindow(window);
	CHECK(testScrolling(window, content) == 0);
	CHECK(testFields(content) == 0);
	CHECK(testSegments(window, content) == 0);
	DisposeWindow(window);
	return 0;
}
