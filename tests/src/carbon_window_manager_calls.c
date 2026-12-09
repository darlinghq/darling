// Copyright (C) 2026 Lubos Dolezel
//
// Window Manager and Control Manager calls of 32-bit Carbon: the window list (GetWindowList, GetNextWindowOfClass), GetWTitle,
// application modality (BeginAppModalStateForWindow and friends), keyboard focus (SetKeyboardFocus and friends), the default
// and cancel buttons of a window (also by their keys), SetControlPopupMenuHandle, and the push button and pop-up button
// objects of a nib. The expected values are what Mac OS X 10.14.4 (i386) gives for the same calls (marked "observed").
// Needs a window system (X11 or Wayland).
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)
#define CHECK_EQ(a, b) do { long long _a = (long long) (a), _b = (long long) (b); if (_a != _b) { printf("FAIL line %d: %s = %lld, expected %lld\n", __LINE__, #a, _a, _b); g_failures++; } } while (0)

#ifndef __LP64__

static void quitTimer(EventLoopTimerRef t, void* u) { QuitApplicationEventLoop(); }

static void spin(int ms)
{
	EventLoopTimerRef timer;

	InstallEventLoopTimer(GetMainEventLoop(), ms / 1000.0, 0, NewEventLoopTimerUPP(quitTimer), NULL, &timer);
	RunApplicationEventLoop();
	RemoveEventLoopTimer(timer);
}

static WindowRef makeWindow(WindowClass cls, WindowAttributes attributes, short top)
{
	Rect bounds = { top, 100, (short) (top + 100), 300 };
	WindowRef window = NULL;

	CHECK_EQ(CreateNewWindow(cls, attributes | kWindowStandardHandlerAttribute, &bounds, &window), noErr);
	return window;
}

static void test_window_list(void)
{
	CHECK(GetWindowList() == NULL || IsValidWindowPtr(GetWindowList()));

	WindowRef w1 = makeWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes, 100);
	WindowRef w2 = makeWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes, 150);
	WindowRef w3 = makeWindow(kFloatingWindowClass, kWindowStandardFloatingAttributes, 50);

	// The list has the hidden windows too, and the floating window is first (observed). Which of the other windows is in front of
	// which depends on how the window system activated them, so the order is read from the list itself.
	ShowWindow(w1);
	ShowWindow(w3);
	CHECK(GetWindowList() == w3);

	WindowRef order[3] = { GetWindowList(), NULL, NULL };

	order[1] = GetNextWindowOfClass(order[0], kAllWindowClasses, false);
	order[2] = GetNextWindowOfClass(order[1], kAllWindowClasses, false);
	CHECK(order[1] && order[2] && order[1] != order[2] && order[1] != w3 && order[2] != w3);
	CHECK(GetNextWindowOfClass(order[2], kAllWindowClasses, false) == NULL);

	// The next window behind the window, of the class (kAllWindowClasses: of any class), and a visible one if asked for (observed)
	for (int from = 0; from < 3; from++)
	{
		WindowRef expectAll = NULL, expectVisibleAll = NULL, expectDoc = NULL, expectVisibleDoc = NULL, expectFloating = NULL;

		for (int to = from + 1; to < 3; to++)
		{
			WindowRef w = order[to];
			Boolean visible = IsWindowVisible(w);
			Boolean doc = w != w3;

			if (!expectAll) expectAll = w;
			if (!expectVisibleAll && visible) expectVisibleAll = w;
			if (!expectDoc && doc) expectDoc = w;
			if (!expectVisibleDoc && doc && visible) expectVisibleDoc = w;
			if (!expectFloating && !doc) expectFloating = w;
		}
		CHECK(GetNextWindowOfClass(order[from], kAllWindowClasses, false) == expectAll);
		CHECK(GetNextWindowOfClass(order[from], kAllWindowClasses, true) == expectVisibleAll);
		CHECK(GetNextWindowOfClass(order[from], kDocumentWindowClass, false) == expectDoc);
		CHECK(GetNextWindowOfClass(order[from], kDocumentWindowClass, true) == expectVisibleDoc);
		CHECK(GetNextWindowOfClass(order[from], kFloatingWindowClass, false) == expectFloating);
	}
	// The last window has none behind it, and a window that is not one has none
	CHECK(GetNextWindowOfClass(order[2], kAllWindowClasses, false) == NULL);
	CHECK(GetNextWindowOfClass((WindowRef) 0x1000, kAllWindowClasses, false) == NULL);

	// The title as a Pascal string (observed)
	Str255 title;

	memset(title, 0x55, sizeof(title));
	GetWTitle(w1, title);
	CHECK_EQ(title[0], 0);
	SetWindowTitleWithCFString(w1, CFSTR("Hello Title"));
	GetWTitle(w1, title);
	CHECK(title[0] == 11 && memcmp(title + 1, "Hello Title", 11) == 0);

	DisposeWindow(w1);
	DisposeWindow(w2);
	DisposeWindow(w3);
}

static void quitModal(EventLoopTimerRef t, void* u)
{
	CHECK_EQ(QuitAppModalLoopForWindow((WindowRef) u), noErr);
}

static void test_app_modal(void)
{
	WindowRef modal = makeWindow(kMovableModalWindowClass, 0, 100);
	WindowRef other = makeWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes, 300);

	ShowWindow(other);

	// An invisible window cannot be application modal (observed)
	CHECK_EQ(BeginAppModalStateForWindow(modal), windowWrongStateErr);
	// Ending and quitting what is not there is not an error (observed)
	CHECK_EQ(EndAppModalStateForWindow(modal), noErr);
	CHECK_EQ(QuitAppModalLoopForWindow(modal), noErr);

	ShowWindow(modal);
	CHECK_EQ(BeginAppModalStateForWindow(modal), noErr);
	CHECK_EQ(BeginAppModalStateForWindow(modal), windowAppModalStateAlreadyExistsErr);
	CHECK_EQ(EndAppModalStateForWindow(modal), noErr);
	CHECK_EQ(EndAppModalStateForWindow(modal), noErr);

	// The loop runs until it is quit, and the state ends with it (observed: Run, End and Begin all give noErr)
	EventLoopTimerRef timer;

	InstallEventLoopTimer(GetMainEventLoop(), 0.3, 0, NewEventLoopTimerUPP(quitModal), modal, &timer);
	CHECK_EQ(RunAppModalLoopForWindow(modal), noErr);
	CHECK_EQ(EndAppModalStateForWindow(modal), noErr);
	CHECK_EQ(BeginAppModalStateForWindow(modal), noErr);
	CHECK_EQ(EndAppModalStateForWindow(modal), noErr);

	DisposeWindow(modal);
	DisposeWindow(other);
}

static ControlRef g_panes[4];
static int g_askedParts[16], g_asked;
static int g_acceptFocus = 1;

static int g_paneFocused[4];

// A control with one part: it takes the focus when asked for it and, when it has it, gives it up when asked for the next or
// previous part
static OSStatus focusHandler(EventHandlerCallRef call, EventRef event, void* userData)
{
	ControlPartCode part = -99;
	long index = (long) userData;

	GetEventParameter(event, kEventParamControlPart, typeControlPartCode, NULL, sizeof(part), NULL, &part);
	if (g_asked < 16)
		g_askedParts[g_asked++] = part;
	if (!g_acceptFocus)
		return eventNotHandledErr;

	ControlPartCode taken;

	if (part == kControlFocusNoPart || ((part == kControlFocusNextPart || part == kControlFocusPrevPart) && g_paneFocused[index]))
	{
		taken = kControlFocusNoPart;
		g_paneFocused[index] = 0;
	}
	else
	{
		taken = part > 0 ? part : 1;
		g_paneFocused[index] = 1;
	}
	SetEventParameter(event, kEventParamControlPart, typeControlPartCode, sizeof(taken), &taken);
	return noErr;
}

static ControlRef makePane(WindowRef window, short top, UInt32 features, long handles)
{
	Rect bounds = { top, 10, (short) (top + 20), 100 };
	ControlRef pane = NULL;
	static const EventTypeSpec spec = { kEventClassControl, kEventControlSetFocusPart };

	CHECK_EQ(CreateUserPaneControl(window, &bounds, features, &pane), noErr);
	if (handles >= 0)
		InstallControlEventHandler(pane, NewEventHandlerUPP(focusHandler), 1, &spec, (void*) handles, NULL);
	return pane;
}

static ControlRef focusOf(WindowRef window)
{
	ControlRef got = (ControlRef) 1;

	CHECK_EQ(GetKeyboardFocus(window, &got), noErr);
	return got;
}

static void test_keyboard_focus(void)
{
	WindowRef window = makeWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes, 100);
	ControlRef root;

	CHECK_EQ(CreateRootControl(window, &root), noErr);
	g_panes[0] = makePane(window, 10, kControlSupportsFocus, 0);
	g_panes[1] = makePane(window, 40, kControlSupportsFocus, 1);
	g_panes[2] = makePane(window, 70, kControlSupportsFocus, 2);
	g_panes[3] = makePane(window, 100, 0, -1);    // takes no focus, and has no handler
	ShowWindow(window);

	// Nothing has the focus at first, and a control that has it is asked for the part (kEventControlSetFocusPart)
	CHECK(focusOf(window) == NULL);
	g_asked = 0;
	CHECK_EQ(SetKeyboardFocus(window, g_panes[1], 7), noErr);
	CHECK(focusOf(window) == g_panes[1]);
	CHECK(g_asked == 1 && g_askedParts[0] == 7);

	// The control that had it is asked to let go of it
	g_asked = 0;
	CHECK_EQ(SetKeyboardFocus(window, g_panes[2], 5), noErr);
	CHECK(focusOf(window) == g_panes[2]);
	CHECK(g_asked == 2);
	CHECK((g_askedParts[0] == kControlFocusNoPart && g_askedParts[1] == 5) || (g_askedParts[0] == 5 && g_askedParts[1] == kControlFocusNoPart));

	// A control that does not support focus cannot take it
	CHECK_EQ(SetKeyboardFocus(window, g_panes[3], 1), errCouldntSetFocus);
	CHECK(focusOf(window) == g_panes[2]);
	CHECK_EQ(SetKeyboardFocus(window, g_panes[0], kControlFocusNoPart), noErr);   // the focus is not on that control
	CHECK(focusOf(window) == g_panes[2]);
	CHECK_EQ(SetKeyboardFocus(window, g_panes[2], kControlFocusNoPart), noErr);
	CHECK(focusOf(window) == NULL);

	// Advance and Reverse move through the controls that take the focus, in the order they were added, and round
	CHECK_EQ(AdvanceKeyboardFocus(window), noErr);
	CHECK(focusOf(window) == g_panes[0]);
	CHECK_EQ(AdvanceKeyboardFocus(window), noErr);
	CHECK(focusOf(window) == g_panes[1]);
	CHECK_EQ(AdvanceKeyboardFocus(window), noErr);
	CHECK(focusOf(window) == g_panes[2]);
	CHECK_EQ(AdvanceKeyboardFocus(window), noErr);
	CHECK(focusOf(window) == g_panes[0]);
	CHECK_EQ(ReverseKeyboardFocus(window), noErr);
	CHECK(focusOf(window) == g_panes[2]);
	CHECK_EQ(ReverseKeyboardFocus(window), noErr);
	CHECK(focusOf(window) == g_panes[1]);

	// Hidden and deactivated controls are skipped, and a control keeps the focus while it is hidden
	HideControl(g_panes[2]);
	CHECK(focusOf(window) == g_panes[1]);
	CHECK_EQ(AdvanceKeyboardFocus(window), noErr);
	CHECK(focusOf(window) == g_panes[0]);
	ShowControl(g_panes[2]);
	DisableControl(g_panes[1]);
	CHECK_EQ(AdvanceKeyboardFocus(window), noErr);
	CHECK(focusOf(window) == g_panes[2]);
	EnableControl(g_panes[1]);

	CHECK_EQ(ClearKeyboardFocus(window), noErr);
	CHECK(focusOf(window) == NULL);
	CHECK_EQ(ClearKeyboardFocus(window), noErr);

	// A focusable control that does not handle the event takes the whole control
	g_acceptFocus = 0;
	CHECK_EQ(SetKeyboardFocus(window, g_panes[0], 3), noErr);
	CHECK(focusOf(window) == g_panes[0]);
	g_acceptFocus = 1;

	CHECK_EQ(SetKeyboardFocus(window, NULL, 1), paramErr);
	CHECK_EQ(SetKeyboardFocus(NULL, g_panes[0], 1), paramErr);
	CHECK_EQ(GetKeyboardFocus(window, NULL), paramErr);

	// A disposed control no longer has the focus
	DisposeControl(g_panes[0]);
	CHECK(focusOf(window) == NULL);
	DisposeWindow(window);
}

static int g_hits[2];

static OSStatus hitHandler(EventHandlerCallRef call, EventRef event, void* userData)
{
	g_hits[(long) userData]++;
	return noErr;
}

static void sendKey(char character, UInt32 modifiers)
{
	EventRef event;
	UInt32 keyCode = 0;

	CHECK_EQ(CreateEvent(NULL, kEventClassKeyboard, kEventRawKeyDown, 0, kEventAttributeNone, &event), noErr);
	SetEventParameter(event, kEventParamKeyMacCharCodes, typeChar, sizeof(character), &character);
	SetEventParameter(event, kEventParamKeyModifiers, typeUInt32, sizeof(modifiers), &modifiers);
	SetEventParameter(event, kEventParamKeyCode, typeUInt32, sizeof(keyCode), &keyCode);
	SendEventToEventTarget(event, GetEventDispatcherTarget());
	ReleaseEvent(event);
}

static void test_window_buttons(void)
{
	WindowRef window = makeWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes, 100);
	WindowRef other = makeWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes, 250);
	ControlRef root, ok = NULL, cancel = NULL, foreign = NULL, got = (ControlRef) 1;
	Rect r1 = { 10, 10, 30, 90 }, r2 = { 40, 10, 60, 90 };

	CHECK_EQ(CreateRootControl(window, &root), noErr);
	CHECK_EQ(CreatePushButtonControl(window, &r1, CFSTR("OK"), &ok), noErr);
	CHECK_EQ(CreatePushButtonControl(window, &r2, CFSTR("Cancel"), &cancel), noErr);
	CHECK_EQ(CreateRootControl(other, &root), noErr);
	CHECK_EQ(CreatePushButtonControl(other, &r1, CFSTR("Foreign"), &foreign), noErr);

	// A window starts without them: noErr and no control (observed)
	CHECK_EQ(GetWindowDefaultButton(window, &got), noErr);
	CHECK(got == NULL);
	got = (ControlRef) 1;
	CHECK_EQ(GetWindowCancelButton(window, &got), noErr);
	CHECK(got == NULL);

	CHECK_EQ(SetWindowDefaultButton(window, ok), noErr);
	CHECK_EQ(GetWindowDefaultButton(window, &got), noErr);
	CHECK(got == ok);
	CHECK_EQ(SetWindowCancelButton(window, cancel), noErr);
	CHECK_EQ(GetWindowCancelButton(window, &got), noErr);
	CHECK(got == cancel);
	CHECK_EQ(SetWindowDefaultButton(window, NULL), noErr);
	CHECK_EQ(GetWindowDefaultButton(window, &got), noErr);
	CHECK(got == NULL);
	// The call does not check that the control is of the window (observed)
	CHECK_EQ(SetWindowDefaultButton(window, foreign), noErr);
	CHECK_EQ(SetWindowDefaultButton(window, ok), noErr);

	// Return and Enter click the default button, Escape and Command-period the cancel button
	static const EventTypeSpec hit = { kEventClassControl, kEventControlHit };

	InstallControlEventHandler(ok, NewEventHandlerUPP(hitHandler), 1, &hit, (void*) 0, NULL);
	InstallControlEventHandler(cancel, NewEventHandlerUPP(hitHandler), 1, &hit, (void*) 1, NULL);
	ShowWindow(window);
	SelectWindow(window);
	spin(300);
	sendKey('\r', 0);
	CHECK(g_hits[0] == 1 && g_hits[1] == 0);
	sendKey(3, 0);
	CHECK(g_hits[0] == 2);
	sendKey(27, 0);
	CHECK(g_hits[0] == 2 && g_hits[1] == 1);
	sendKey('.', cmdKey);
	CHECK(g_hits[1] == 2);
	sendKey('a', 0);
	CHECK(g_hits[0] == 2 && g_hits[1] == 2);

	// A disabled button is not clicked
	DisableControl(ok);
	sendKey('\r', 0);
	CHECK(g_hits[0] == 2);

	DisposeWindow(window);
	DisposeWindow(other);
}

static void test_popup_menu_handle(void)
{
	WindowRef window = makeWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes, 100);
	ControlRef root, popup = NULL;
	Rect bounds = { 10, 10, 30, 200 };

	CHECK_EQ(CreateRootControl(window, &root), noErr);
	CHECK_EQ(CreatePopupButtonControl(window, &bounds, CFSTR("Pop"), 0, true, 0, 0, 0, &popup), noErr);
	CHECK_EQ(GetControl32BitMaximum(popup), 0);

	MenuRef menu = NULL;

	CHECK_EQ(CreateNewMenu(5000, 0, &menu), noErr);
	AppendMenuItemTextWithCFString(menu, CFSTR("One"), 0, 0, NULL);
	AppendMenuItemTextWithCFString(menu, CFSTR("Two"), 0, 0, NULL);
	AppendMenuItemTextWithCFString(menu, CFSTR("Three"), 0, 0, NULL);
	SetControlPopupMenuHandle(popup, menu);

	// The control takes the menu and shows the first item
	CHECK_EQ(GetControl32BitMaximum(popup), 3);
	CHECK_EQ(GetControl32BitValue(popup), 1);
	SetControl32BitValue(popup, 2);
	CHECK_EQ(GetControl32BitValue(popup), 2);

	DisposeWindow(window);
	DisposeMenu(menu);
}

// A nib written by the test, with a push button and a pop-up button the way Interface Builder writes them
static const char kObjects[] =
	"<?xml version=\"1.0\" standalone=\"yes\"?>\n"
	"<object class=\"NSIBObjectData\">\n"
	"  <string name=\"targetFramework\">IBCarbonFramework</string>\n"
	"  <object name=\"rootObject\" class=\"NSCustomObject\" id=\"1\"><string name=\"customClass\">NSApplication</string></object>\n"
	"  <array count=\"1\" name=\"allObjects\">\n"
	"    <object class=\"IBCarbonWindow\" id=\"100\">\n"
	"      <string name=\"windowRect\">100 100 300 400 </string>\n"
	"      <string name=\"title\">Nib</string>\n"
	"      <object name=\"rootControl\" class=\"IBCarbonRootControl\" id=\"101\">\n"
	"        <string name=\"bounds\">0 0 200 300 </string>\n"
	"        <array count=\"3\" name=\"subviews\">\n"
	"          <object class=\"IBCarbonButton\" id=\"110\">\n"
	"            <string name=\"bounds\">150 200 170 280 </string>\n"
	"            <ostype name=\"controlSignature\">test</ostype>\n"
	"            <int name=\"controlID\">1</int>\n"
	"            <string name=\"title\">Okay</string>\n"
	"            <ostype name=\"command\">ok  </ostype>\n"
	"          </object>\n"
	"          <object class=\"IBCarbonPushButton\" id=\"111\">\n"
	"            <string name=\"bounds\">150 100 170 180 </string>\n"
	"            <ostype name=\"controlSignature\">test</ostype>\n"
	"            <int name=\"controlID\">2</int>\n"
	"            <string name=\"title\">Quit</string>\n"
	"          </object>\n"
	"          <object class=\"IBCarbonPopupButton\" id=\"112\">\n"
	"            <string name=\"bounds\">20 20 40 250 </string>\n"
	"            <ostype name=\"controlSignature\">test</ostype>\n"
	"            <int name=\"controlID\">3</int>\n"
	"            <object name=\"menu\" class=\"IBCarbonMenu\" id=\"113\">\n"
	"              <string name=\"title\">Popup:</string>\n"
	"              <array count=\"3\" name=\"items\">\n"
	"                <object class=\"IBCarbonMenuItem\" id=\"114\"><string name=\"title\">Item 1</string></object>\n"
	"                <object class=\"IBCarbonMenuItem\" id=\"115\"><string name=\"title\">Item 2</string></object>\n"
	"                <object class=\"IBCarbonMenuItem\" id=\"116\"><string name=\"title\">Item 3</string></object>\n"
	"              </array>\n"
	"            </object>\n"
	"          </object>\n"
	"        </array>\n"
	"      </object>\n"
	"    </object>\n"
	"  </array>\n"
	"  <dictionary count=\"1\" name=\"nameTable\">\n"
	"    <string>MainWindow</string>\n"
	"    <reference idRef=\"100\"/>\n"
	"  </dictionary>\n"
	"  <unsigned_int name=\"nextObjectID\">200</unsigned_int>\n"
	"</object>\n";

static void writeFile(const char* path, const char* text)
{
	FILE* f = fopen(path, "w");

	if (f)
	{
		fputs(text, f);
		fclose(f);
	}
}

static CFBundleRef makeBundle(const char* root, const char* nibName, const char* objects)
{
	char path[1024];
	const char* dirs[] = { "", "/Contents", "/Contents/Resources", "/Contents/Resources/en.lproj" };

	for (int i = 0; i < 4; i++)
	{
		snprintf(path, sizeof(path), "%s/Fixture.app%s", root, dirs[i]);
		mkdir(path, 0755);
	}
	snprintf(path, sizeof(path), "%s/Fixture.app/Contents/Info.plist", root);
	writeFile(path, "<?xml version=\"1.0\"?><plist version=\"1.0\"><dict><key>CFBundleIdentifier</key><string>test.windowfixture</string>"
		"<key>CFBundleDevelopmentRegion</key><string>en</string><key>CFBundleName</key><string>Fixture</string></dict></plist>");
	snprintf(path, sizeof(path), "%s/Fixture.app/Contents/Resources/en.lproj/%s.nib", root, nibName);
	mkdir(path, 0755);
	snprintf(path, sizeof(path), "%s/Fixture.app/Contents/Resources/en.lproj/%s.nib/objects.xib", root, nibName);
	writeFile(path, objects);

	snprintf(path, sizeof(path), "%s/Fixture.app", root);
	CFStringRef string = CFStringCreateWithCString(NULL, path, kCFStringEncodingUTF8);
	CFURLRef url = CFURLCreateWithFileSystemPath(NULL, string, kCFURLPOSIXPathStyle, true);
	CFBundleRef bundle = CFBundleCreate(NULL, url);

	CFRelease(url);
	CFRelease(string);
	return bundle;
}

static void test_nib_buttons(void)
{
	char root[] = "/tmp/carbon_window_calls.XXXXXX";

	if (!mkdtemp(root))
	{
		CHECK(0);
		return;
	}

	CFBundleRef bundle = makeBundle(root, "Calls", kObjects);
	IBNibRef nib = NULL;
	WindowRef window = NULL;

	CHECK(bundle != NULL);
	CHECK_EQ(CreateNibReferenceWithCFBundle(bundle, CFSTR("Calls"), &nib), noErr);
	CHECK_EQ(CreateWindowFromNib(nib, CFSTR("MainWindow"), &window), noErr);
	if (!window)
		return;

	// The nib's buttons are push buttons, the pop-up has its menu, and the window gets them all
	ControlID id = { 'test', 1 };
	ControlRef okay = NULL, quit = NULL, popup = NULL;

	CHECK_EQ(GetControlByID(window, &id, &okay), noErr);
	id.id = 2;
	CHECK_EQ(GetControlByID(window, &id, &quit), noErr);
	id.id = 3;
	CHECK_EQ(GetControlByID(window, &id, &popup), noErr);
	CHECK(okay && quit && popup);

	ControlKind kind;

	CHECK_EQ(GetControlKind(okay, &kind), noErr);
	CHECK(kind.kind == (UInt32) 'push');
	CHECK_EQ(GetControlKind(quit, &kind), noErr);
	CHECK(kind.kind == (UInt32) 'push');
	CHECK_EQ(GetControlKind(popup, &kind), noErr);
	CHECK(kind.kind == (UInt32) 'popb');
	CHECK_EQ(GetControl32BitMaximum(popup), 3);
	CHECK_EQ(GetControl32BitValue(popup), 1);

	Str255 text;

	GetControlTitle(okay, text);
	CHECK(text[0] == 4 && memcmp(text + 1, "Okay", 4) == 0);
	DisposeWindow(window);
	DisposeNibReference(nib);
}

#endif

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
#ifndef __LP64__
	test_window_list();
	test_app_modal();
	test_keyboard_focus();
	test_window_buttons();
	test_popup_menu_handle();
	test_nib_buttons();
#endif
	printf(g_failures ? "FAILED: %d\n" : "PASSED\n", g_failures);
	return g_failures != 0;
}
