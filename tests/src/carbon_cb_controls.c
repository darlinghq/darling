// Copyright (C) 2026 Lubos Dolezel

#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures;
#define CHECK(test) do { if (!(test)) { printf("FAIL line %d: %s\n", __LINE__, #test); failures++; } } while (0)

static SInt32 definition(SInt16 variant, ControlRef control, ControlDefProcMessage message, SInt32 param)
{
	return message == 31000 ? (SInt32) *(const short*) (uintptr_t) (UInt32) param : 0;
}

static OSStatus eventHandler(EventHandlerCallRef handler, EventRef event, void* context)
{
	ClickActivationResult activation = kActivateAndHandleClick;

	if (GetEventKind(event) == kEventControlGetClickActivation)
		return SetEventParameter(event, kEventParamClickActivation, typeUInt32, sizeof(activation), &activation);
	return noErr;
}

static ControlPartCode keyHandler(ControlRef control, SInt16 keyCode, SInt16 charCode, SInt16 modifiers)
{
	CHECK(keyCode == 0 && charCode == 'a' && modifiers == shiftKey);
	return 2;
}

static OSStatus colorHandler(ControlRef control, SInt16 message, SInt16 depth, Boolean isColor)
{
	CHECK(control != NULL && depth == 32 && isColor);
	return noErr;
}

static OSStatus acceptDrag(EventHandlerCallRef call, EventRef event, void* context)
{
	unsigned* count = context;
	DragRef drag = NULL;
	Boolean accepts = true;
	OSStatus status = GetEventParameter(event, kEventParamDragRef, typeDragRef, NULL, sizeof(drag), NULL, &drag);

	if (status != noErr || !drag)
		return paramErr;
	(*count)++;
	if (GetEventKind(event) == kEventControlDragEnter)
		return SetEventParameter(event, kEventParamControlWouldAcceptDrop, typeBoolean, sizeof(accepts), &accepts);
	return noErr;
}

static void test_control_drag(WindowRef window, ControlRef pane)
{
	Boolean tracks = false, likes = false;
	DragRef drag = NULL;
	unsigned count = 0;
	EventHandlerRef handler = NULL;
	const EventTypeSpec events[] = {
		{ kEventClassControl, kEventControlDragEnter },
		{ kEventClassControl, kEventControlDragReceive }
	};

	CHECK(IsControlDragTrackingEnabled(pane, NULL) != noErr);
	CHECK(SetControlDragTrackingEnabled(pane, true) == noErr);
	CHECK(IsControlDragTrackingEnabled(pane, &tracks) == noErr && tracks);
	CHECK(SetAutomaticControlDragTrackingEnabledForWindow(window, true) == noErr);
	CHECK(IsAutomaticControlDragTrackingEnabledForWindow(window, &tracks) == noErr && tracks);
	CHECK(InstallEventHandler(GetControlEventTarget(pane), acceptDrag, 2, events, &count, &handler) == noErr);
	CHECK(NewDrag(&drag) == noErr);
	if (handler && drag)
	{
		CHECK(HandleControlDragTracking(pane, kDragTrackingEnterControl, drag, &likes) == noErr && likes);
		CHECK(HandleControlDragReceive(pane, drag) == noErr && count == 2);
	}
	if (drag)
		DisposeDrag(drag);
	if (handler)
		RemoveEventHandler(handler);
	CHECK(SetAutomaticControlDragTrackingEnabledForWindow(window, false) == noErr);
	CHECK(IsAutomaticControlDragTrackingEnabledForWindow(window, &tracks) == noErr && !tracks);
	CHECK(DumpControlHierarchy(window, NULL) == paramErr);
}

// The QUIRK of GetControlRegion: the indicator of a scroll bar has a region, the other parts have none
static void test_scroll_bar_region(WindowRef window)
{
	static const ControlPartCode without[] = { kControlUpButtonPart, kControlDownButtonPart, kControlPageUpPart, kControlPageDownPart };
	RgnHandle region = NewRgn();

	for (int across = 0; across < 2; across++)
	{
		Rect bar = { 10, 20, 150, 36 }, thumb = { 0, 0, 0, 0 };
		if (across)
			SetRect(&bar, 10, 20, 150, 36);
		ControlRef control = NewControl(window, &bar, "\p", true, 50, 0, 100, 16 /* scrollBarProc */, 0);

		CHECK(control != NULL);
		if (!control)
			continue;
		SetControlViewSize(control, 20);
		CHECK(GetControlRegion(control, kControlIndicatorPart, region) == noErr);
		GetRegionBounds(region, &thumb);
		// the middle of the bar is in it: the value is half the maximum
		CHECK(across ? thumb.top == bar.top && thumb.bottom == bar.bottom && thumb.left > bar.left && thumb.right < bar.right :
			thumb.left == bar.left && thumb.right == bar.right && thumb.top > bar.top && thumb.bottom < bar.bottom);
		CHECK(PtInRect((Point) { (short) ((bar.top + bar.bottom) / 2), (short) ((bar.left + bar.right) / 2) }, &thumb));
		for (size_t i = 0; i < sizeof(without) / sizeof(without[0]); i++)
			CHECK(GetControlRegion(control, without[i], region) == errInvalidPartCode);
		DisposeControl(control);
	}
	DisposeRgn(region);
}

int main(void)
{
	const Rect bounds = { 40, 40, 210, 280 }, box = { 5, 5, 25, 100 };
	const OSType creator = 'test', tag = 'size';
	const UInt32 payload = 0x12345678;
	UInt32 size = 0, attributes = 0, read = 0;
	ByteCount actualSize = 0;
	ControlRef pane = NULL, popup = NULL, custom = NULL, root = NULL;
	WindowRef window = NULL;

	CHECK(!IsValidControlHandle(NULL));
	CHECK(CreateNewWindow(kDocumentWindowClass, 0, &bounds, &window) == noErr);
	if (!window)
		return 1;
	CreateRootControl(window, &root);
	CHECK(CreateUserPaneControl(window, &box, kControlSupportsFocus, &pane) == noErr);
	if (!pane)
	{
		DisposeWindow(window);
		return 1;
	}

	CHECK(IsValidControlHandle(pane));
	CHECK(SetControlProperty(pane, creator, tag, sizeof(payload), &payload) == noErr);
	CHECK(GetControlPropertySize(pane, creator, tag, &size) == noErr && size == sizeof(payload));
	CHECK(GetControlProperty(pane, creator, tag, 1, &actualSize, &read) != noErr && actualSize == sizeof(payload));
	CHECK(ChangeControlPropertyAttributes(pane, creator, tag, 1, 0) == noErr);
	CHECK(GetControlPropertyAttributes(pane, creator, tag, &attributes) == noErr && (attributes & 1));

	RgnHandle region = NewRgn();
	Rect regionBounds;

	CHECK(region && GetControlRegion(pane, kControlStructureMetaPart, region) == noErr);
	if (region)
	{
		CHECK(EqualRect(GetRegionBounds(region, &regionBounds), &box));
		DisposeRgn(region);
	}
	CHECK(GetControlRegion(pane, kControlStructureMetaPart, NULL) != noErr);
	test_scroll_bar_region(window);
	DragControl(NULL, (Point) { 0, 0 }, NULL, NULL, noConstraint);
	HiliteControl(pane, kControlButtonPart);
	CHECK(IsControlHilited(pane));
	HiliteControl(pane, kControlNoPart);
	CHECK(!IsControlHilited(pane));

	Handle data = NewHandle(1);

	CHECK(data != NULL);
	SetControlDataHandle(pane, data);
	CHECK(GetControlDataHandle(pane) == data);
	SetControlDataHandle(pane, NULL);
	if (data)
		DisposeHandle(data);

	const EventTypeSpec events[] = {
		{ kEventClassControl, kEventControlSetCursor },
		{ kEventClassControl, kEventControlContextualMenuClick },
		{ kEventClassControl, kEventControlGetClickActivation },
	};
	EventHandlerRef handler = NULL;
	Boolean handled = false;
	Point point = { 8, 8 };
	ClickActivationResult activation;

	CHECK(InstallEventHandler(GetControlEventTarget(pane), eventHandler, 3, events, NULL, &handler) == noErr);
	CHECK(HandleControlSetCursor(pane, point, 0, &handled) == noErr && handled);
	handled = false;
	CHECK(HandleControlContextualMenuClick(pane, point, &handled) == noErr && handled);
	CHECK(GetControlClickActivation(pane, point, 0, &activation) == noErr && activation == kActivateAndHandleClick);
	if (handler)
		RemoveEventHandler(handler);

	ControlUserPaneKeyDownUPP key = NewControlUserPaneKeyDownUPP(keyHandler);

	CHECK(SetControlData(pane, kControlEntireControl, kControlUserPaneKeyDownProcTag, sizeof(key), &key) == noErr);
	CHECK(HandleControlKey(pane, 0, 'a', shiftKey) == 0);
	ShowWindow(window);
	CHECK(HandleControlKey(pane, 0, 'a', shiftKey) == 2);
	DisposeControlUserPaneKeyDownUPP(key);

	ControlColorUPP color = NewControlColorUPP(colorHandler);

	CHECK(SetControlColorProc(pane, color) == noErr);
	CHECK(SetUpControlTextColor(pane, 32, true) == noErr);
	CHECK(SetControlColorProc(pane, NULL) == noErr);
	DisposeControlColorUPP(color);

	ControlDefUPP def = NewControlDefUPP(definition);
	ControlDefSpec spec = { kControlDefProcPtr, { def } };
	short value = 111;

	CHECK(CreateCustomControl(window, &box, &spec, NULL, &custom) == noErr);
	if (custom)
		CHECK(SendControlMessage(custom, 31000, &value) == value);

	MenuRef menu = NULL;

	CHECK(CreateNewMenu(320, 0, &menu) == noErr);
	if (menu)
	{
		InsertMenu(menu, -1);
		CHECK(CreatePopupButtonControl(window, &box, CFSTR("Popup"), 320, false, 0, 0, 0, &popup) == noErr);
		if (popup)
		{
			CHECK(GetControlPopupMenuID(popup) == 320);
			SetControlPopupMenuID(popup, 320);
			CHECK(GetControlPopupMenuHandle(popup) == menu);
		}
		DeleteMenu(320);
	}
	test_control_drag(window, pane);
	DisposeWindow(window);
	CHECK(!IsValidControlHandle(pane));
	DisposeControlDefUPP(def);
	if (menu)
		ReleaseMenu(menu);

	if (!failures)
		puts("PASS carbon_cb_controls");
	return failures != 0;
}
