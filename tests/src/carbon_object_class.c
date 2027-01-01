// Copyright (C) 2026 Lubos Dolezel
//
// Controls that an application defines: RegisterToolboxObjectClass and UnregisterToolboxObjectClass (Carbon Event Manager), CreateCustomControl
// with a class and with a definition function (Control Manager Reference), and the calls SetBevelButtonContentInfo and NewFeaturesDialog.
// The error codes, the order of the handlers and the messages of the definition function were observed black-box on Mojave
// 10.14.4 i386; the drawing and the hit testing follow the documentation of the control events.
//
// Build for i386 and run with `darling shell`. Needs a display.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASSED (these calls are 32-bit only)\n");
	return 0;
}
#else
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static struct { UInt32 kind; int cls; } calls[64];
static int callCount;
static Collection givenData;
static OSStatus initResult = eventNotHandledErr;
static Boolean drawnInPort;

static int count(UInt32 kind, int cls)
{
	int n = 0;

	for (int i = 0; i < callCount; i++)
		n += calls[i].kind == kind && calls[i].cls == cls;
	return n;
}

static OSStatus handler(EventHandlerCallRef call, EventRef event, void* data)
{
	UInt32 kind = GetEventKind(event);
	ControlRef control = NULL;

	if (callCount < 64)
	{
		calls[callCount].kind = kind;
		calls[callCount++].cls = (int) (intptr_t) data;
	}
	CHECK(GetEventParameter(event, kEventParamDirectObject, typeControlRef, NULL, sizeof(control), NULL, &control) == noErr && control);
	if (kind == kEventControlInitialize)
	{
		GetEventParameter(event, kEventParamInitCollection, typeCollection, NULL, sizeof(givenData), NULL, &givenData);
		return initResult;
	}
	if (kind == kEventControlDraw)
	{
		GrafPtr port;
		Rect r;

		GetPort(&port);
		drawnInPort = port == (GrafPtr) GetWindowPort(GetControlOwner(control));
		GetControlBounds(control, &r);
		PaintRect(&r);
		return noErr;
	}
	if (kind == kEventControlHitTest && data == (void*) 2)
	{
		ControlPartCode part = 42;

		SetEventParameter(event, kEventParamControlPart, typeControlPartCode, sizeof(part), &part);
		return noErr;
	}
	return eventNotHandledErr;
}

static SInt16 messages[16];
static int messageCount;
static SInt32 definition(SInt16 variation, ControlRef control, ControlDefProcMessage message, SInt32 param)
{
	CHECK(variation == 0 && control);
	if (messageCount < 16)
		messages[messageCount++] = message;
	return 0;
}

int main(void)
{
	static const EventTypeSpec events[] = { { kEventClassControl, kEventControlInitialize }, { kEventClassControl, kEventControlDispose },
		{ kEventClassControl, kEventControlDraw }, { kEventClassControl, kEventControlHitTest } };
	EventHandlerUPP upp = NewEventHandlerUPP(handler);
	ToolboxObjectClassRef base = NULL, derived = NULL, other = (ToolboxObjectClassRef) 1;

	CHECK(RegisterToolboxObjectClass(CFSTR("org.darlinghq.test.base"), NULL, 4, events, upp, (void*) 1, &base) == noErr && base);
	CHECK(RegisterToolboxObjectClass(CFSTR("org.darlinghq.test.base"), NULL, 4, events, upp, (void*) 1, &other) == hiObjectClassExistsErr && !other);
	CHECK(RegisterToolboxObjectClass(NULL, NULL, 4, events, upp, NULL, &other) == paramErr);
	CHECK(RegisterToolboxObjectClass(CFSTR("org.darlinghq.test.other"), NULL, 4, events, upp, NULL, NULL) == paramErr);
	CHECK(RegisterToolboxObjectClass(CFSTR("org.darlinghq.test.derived"), base, 4, events, upp, (void*) 2, &derived) == noErr && derived);

	Rect bounds = { 100, 100, 300, 400 }, r = { 10, 20, 50, 90 }, got;
	ControlDefSpec spec = { kControlDefObjectClass };
	ControlRef control = NULL;

	// without a window
	spec.u.classRef = base;
	CHECK(CreateCustomControl(NULL, &r, &spec, NULL, &control) == noErr && control);
	CHECK(callCount == 1 && count(kEventControlInitialize, 1) == 1);
	CHECK(GetControlBounds(control, &got) && EqualRect(&got, &r));

	// test_quirk_object_class_kind
	ControlKind kind;
	CHECK(GetControlKind(control, &kind) == noErr && kind.signature == 'appl' && kind.kind == 'base');
	callCount = 0;
	DisposeControl(control);
	CHECK(callCount == 1 && count(kEventControlDispose, 1) == 1);

	spec.u.classRef = NULL;
	CHECK(CreateCustomControl(NULL, &r, &spec, NULL, &control) == paramErr && !control);
	spec.defType = 9;
	CHECK(CreateCustomControl(NULL, &r, &spec, NULL, &control) == paramErr);
	spec.defType = kControlDefProcPtr;
	spec.u.defProc = NULL;
	CHECK(CreateCustomControl(NULL, &r, &spec, NULL, &control) == paramErr);

	// the handler of the class comes before the one of its base class, and gets the caller's collection
	WindowRef window = NULL;
	ControlRef root;
	Collection data = NewCollection();
	CHECK(CreateNewWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes, &bounds, &window) == noErr);
	CreateRootControl(window, &root);
	ShowWindow(window);
	callCount = 0;
	spec.defType = kControlDefObjectClass;
	spec.u.classRef = derived;
	CHECK(CreateCustomControl(window, &r, &spec, data, &control) == noErr && control);
	CHECK(callCount >= 2 && calls[0].kind == kEventControlInitialize && calls[0].cls == 2 && calls[1].kind == kEventControlInitialize && calls[1].cls == 1);
	CHECK(givenData == data);

	ShowControl(control);
	callCount = 0;
	Draw1Control(control);
	CHECK(count(kEventControlDraw, 2) == 1 && count(kEventControlDraw, 1) == 0 && drawnInPort);
	SetPortWindowPort(window);
	RGBColor color;
	GetCPixel(30, 20, &color);
	CHECK(color.red == 0 && color.green == 0 && color.blue == 0);
	CHECK(TestControl(control, (Point) { 20, 30 }) == 42);

	// the control outlives the registration
	CHECK(UnregisterToolboxObjectClass(derived) == noErr);
	CHECK(UnregisterToolboxObjectClass(base) == noErr);
	CHECK(UnregisterToolboxObjectClass(NULL) == paramErr);
	callCount = 0;
	DisposeControl(control);
	CHECK(callCount == 2 && calls[0].cls == 2 && calls[1].cls == 1);

	// an error from the initialization is the caller's
	CHECK(RegisterToolboxObjectClass(CFSTR("org.darlinghq.test.base"), NULL, 4, events, upp, (void*) 1, &base) == noErr);
	initResult = memFullErr;
	spec.u.classRef = base;
	CHECK(CreateCustomControl(window, &r, &spec, NULL, &control) == memFullErr && !control);

	// a definition function
	spec.defType = kControlDefProcPtr;
	spec.u.defProc = definition;
	CHECK(CreateCustomControl(window, &r, &spec, NULL, &control) == noErr && control);
	CHECK(messageCount >= 1 && messages[0] == initCntl);
	messageCount = 0;
	DisposeControl(control);
	CHECK(messageCount >= 1 && messages[messageCount - 1] == dispCntl);

	ControlButtonContentInfo info = { kControlContentCIconRes, { 128 } }, now;
	CHECK(CreateBevelButtonControl(window, &r, NULL, kControlBevelButtonNormalBevel, 0, NULL, 0, 0, 0, &control) == noErr);
	CHECK(SetBevelButtonContentInfo(control, &info) == noErr);
	CHECK(GetBevelButtonContentInfo(control, &now) == noErr && now.contentType == kControlContentCIconRes && now.u.resID == 128);
	CHECK(SetBevelButtonContentInfo(control, NULL) == paramErr);

	Handle items = NewHandleClear(2);
	(*items)[0] = (*items)[1] = (char) 0xFF;   // no items: the count is stored less one
	DialogRef dialog = NewFeaturesDialog(NULL, &bounds, (const unsigned char*) "\x04Test", false, dBoxProc, (WindowRef) -1, false, 77, items,
		kDialogFlagsUseThemeBackground | kDialogFlagsUseControlHierarchy | kDialogFlagsUseThemeControls);
	CHECK(dialog && CountDITL(dialog) == 0 && GetWRefCon(GetDialogWindow(dialog)) == 77);
	CHECK(dialog && GetRootControl(GetDialogWindow(dialog), &root) == noErr);
	if (dialog)
		DisposeDialog(dialog);

	printf(failures ? "FAILED: %d\n" : "PASSED\n", failures);
	return failures != 0;
}
#endif
