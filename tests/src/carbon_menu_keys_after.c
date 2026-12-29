// Copyright (C) 2026 Lubos Dolezel
//
// Keys that are typed right after a menu closed reach the program, however the menu was closed: an item chosen, Escape,
// a click outside every window of the program, an item of a submenu, and when the covers of the display that menus are shown in go in another order than the reverse one or are released while shown; with no window, where the menu bar is all the
// program has, with a document window, and after the document window was closed. The pointer is over none of the
// program's windows when the keys are typed.
//
// Needs a window system (X11 or Wayland) and a host GL driver. The input is posted with CGEventPost() from a
// thread of the program.
#include <Carbon/Carbon.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

// Every 64-bit window is a compositing window
#ifdef __LP64__
#define COMP kWindowCompositingAttribute
#else
#define COMP 0
#endif

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { kNothing, kOpenWindow, kPopUp, kCloseWindow, kShowCovers, kHideFirstCover, kHideSecondCover, kReleaseCover, kQuit };

static CGSWindowID g_covers[2];     // the covers of a display that menus are shown in, as CoreGraphics gives them
static volatile int g_haveCovers = 1;   // cleared where there are no such windows

static volatile int g_request;          // what the injector asks of the main thread
static volatile int g_keys;             // key presses that reached the program
static volatile int g_commands;         // menu bar commands that were processed
static volatile int g_popUps;           // pop-up menus that returned
static volatile UInt32 g_choice;        // what the last of them returned

static MenuRef g_popUp;
static WindowRef g_window;

static void post(CGEventType type, double x, double y)
{
	CGEventRef event = CGEventCreateMouseEvent(NULL, type, CGPointMake(x, y), kCGMouseButtonLeft);

	CGEventPost(kCGSessionEventTap, event);
	CFRelease(event);
}

static void key(CGKeyCode code)
{
	for (int down = 1; down >= 0; down--)
	{
		CGEventRef event = CGEventCreateKeyboardEvent(NULL, code, down);

		CGEventPost(kCGSessionEventTap, event);
		CFRelease(event);
		usleep(50000);
	}
}

static void click(double x, double y)
{
	post(kCGEventMouseMoved, x, y);
	usleep(100000);
	post(kCGEventLeftMouseDown, x, y);
	usleep(120000);
	post(kCGEventLeftMouseUp, x, y);
}

// Types a key with the pointer over the desktop and says whether it arrived
static void typeAndExpect(const char* after)
{
	int before;

	usleep(150000);
	post(kCGEventMouseMoved, 1000, 700);
	usleep(100000);
	before = g_keys;
	key(0x00);
	for (int i = 0; i < 40 && g_keys == before; i++)
		usleep(50000);
	printf("%s: key after %s\n", g_keys > before ? "ok" : "FAIL", after);
	if (g_keys == before)
		g_failures++;
}

static void ask(int request)
{
	g_request = request;
	while (g_request != kNothing)
		usleep(20000);
	usleep(700000);
}

// Opens the pop-up menu (at 300, 300), runs the gesture that closes it and waits for it to return
static void popUp(void (*gesture)(void))
{
	int before = g_popUps;

	g_choice = 0;
	ask(kPopUp);
	gesture();
	for (int i = 0; i < 100 && g_popUps == before; i++)
		usleep(50000);
	CHECK(g_popUps == before + 1);
}

static void escape(void) { key(0x35); }
static void clickOutside(void) { click(900, 600); }
static void chooseInSubmenu(void)
{
	key(125);       // down: the first item
	key(125);       // down: the item with the submenu
	key(124);       // right: into the submenu
	key(36);        // return
}

static void* injector(void* arg)
{
	int before;

	usleep(1500000);

	// No window: the menu bar along the top of the screen. The titles from the left: Edit, File.
	before = g_commands;
	post(kCGEventMouseMoved, 70, 11);
	usleep(100000);
	post(kCGEventLeftMouseDown, 70, 11);
	usleep(300000);
	post(kCGEventLeftMouseDragged, 70, 30);
	usleep(200000);
	post(kCGEventLeftMouseDragged, 75, 50);
	usleep(300000);
	post(kCGEventLeftMouseUp, 75, 50);
	typeAndExpect("an item of the menu bar was chosen");
	CHECK(g_commands == before + 1);

	click(70, 11);
	usleep(500000);
	escape();
	typeAndExpect("Escape closed a menu of the menu bar");

	click(70, 11);
	usleep(500000);
	clickOutside();
	typeAndExpect("a click outside closed a menu of the menu bar");

	// With a document window
	ask(kOpenWindow);
	popUp(chooseInSubmenu);
	CHECK(g_choice >> 16 == 402);
	typeAndExpect("an item of a submenu was chosen");

	popUp(escape);
	CHECK(g_choice == 0);
	typeAndExpect("Escape closed a pop-up menu");

	popUp(clickOutside);
	CHECK(g_choice == 0);
	typeAndExpect("a click outside closed a pop-up menu");

	// The command of the item closes the window
	popUp(chooseInSubmenu);
	ask(kCloseWindow);
	typeAndExpect("a menu item closed the window");

	// Two covers, the first of which goes before the second, which had the focus from it
	ask(kShowCovers);
	if (g_haveCovers)
	{
		ask(kHideFirstCover);
		ask(kHideSecondCover);
		typeAndExpect("two covers went in the order they came");

		// Released without being ordered out
		ask(kShowCovers);
		ask(kReleaseCover);
		typeAndExpect("covers were released while shown");
	}

	g_request = kQuit;
	return NULL;
}

static void serve(EventLoopTimerRef timer, void* data)
{
	int request = g_request;

	if (request == kOpenWindow)
	{
		Rect bounds = { 130, 200, 260, 460 };

		CHECK(CreateNewWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes | COMP, &bounds, &g_window) == noErr);
		ShowWindow(g_window);
		SelectWindow(g_window);
	}
	else if (request == kPopUp)
	{
		g_request = kNothing;
		g_choice = PopUpMenuSelect(g_popUp, 300, 300, 0);
		g_popUps++;
		return;
	}
	else if (request == kCloseWindow && g_window)
	{
		DisposeWindow(g_window);
		g_window = NULL;
	}
	else if (request == kShowCovers)
	{
		CGSConnectionID connection = _CGSDefaultConnection();

		for (int i = 0; i < 2; i++)
		{
			void* drawable;

			if (_CGSCreateDisplayOverlayWindow(connection, CGRectMake(600 + 60 * i, 100, 50, 50), &g_covers[i], &drawable)
				!= kCGErrorSuccess)
			{
				g_haveCovers = 0;
				break;
			}
			CGSOrderWindow(connection, g_covers[i], kCGSOrderAbove, 0);
		}
	}
	else if (request == kHideFirstCover || request == kHideSecondCover)
		CGSOrderWindow(_CGSDefaultConnection(), g_covers[request == kHideSecondCover], kCGSOrderOut, 0);
	else if (request == kReleaseCover)
	{
		CGSReleaseWindow(_CGSDefaultConnection(), g_covers[0]);
		CGSReleaseWindow(_CGSDefaultConnection(), g_covers[1]);
	}
	else if (request == kQuit)
		QuitApplicationEventLoop();
	g_request = kNothing;
}

static OSStatus handler(EventHandlerCallRef call, EventRef event, void* data)
{
	if (GetEventClass(event) == kEventClassKeyboard)
		g_keys++;
	else
		g_commands++;
	return noErr;
}

static void onAlarm(int sig)
{
	printf("FAIL: timed out\n");
	fflush(stdout);
	_exit(1);
}

static MenuRef menuWith(MenuID id, CFStringRef title, CFStringRef first, CFStringRef second)
{
	MenuRef menu;

	CreateNewMenu(id, 0, &menu);
	SetMenuTitleWithCFString(menu, title);
	AppendMenuItemTextWithCFString(menu, first, 0, 'frst', NULL);
	AppendMenuItemTextWithCFString(menu, second, 0, 'scnd', NULL);
	return menu;
}

int main(void)
{
	ProcessSerialNumber self = { 0, kCurrentProcess };
	EventTypeSpec types[2] = { { kEventClassKeyboard, kEventRawKeyDown }, { kEventClassCommand, kEventCommandProcess } };
	EventLoopTimerRef timer;
	pthread_t thread;

	setvbuf(stdout, NULL, _IONBF, 0);
	signal(SIGALRM, onAlarm);
	alarm(90);
	TransformProcessType(&self, kProcessTransformToForegroundApplication);

	InsertMenu(menuWith(201, CFSTR("Edit"), CFSTR("Cut"), CFSTR("Copy")), 0);
	InsertMenu(menuWith(202, CFSTR("File"), CFSTR("New"), CFSTR("Open")), 0);
	g_popUp = menuWith(401, CFSTR("Pop"), CFSTR("Plain"), CFSTR("More"));
	SetMenuItemHierarchicalMenu(g_popUp, 2, menuWith(402, CFSTR("Sub"), CFSTR("Deep"), CFSTR("Deeper")));

	InstallEventHandler(GetApplicationEventTarget(), handler, 2, types, NULL, NULL);
	DrawMenuBar();
	InstallEventLoopTimer(GetMainEventLoop(), 0.05, 0.05, serve, NULL, &timer);
	pthread_create(&thread, NULL, injector, NULL);
	RunApplicationEventLoop();
	pthread_join(thread, NULL);

	printf(g_failures ? "FAILED: %d\n" : "PASS carbon_menu_keys_after\n", g_failures);
	return g_failures != 0;
}
