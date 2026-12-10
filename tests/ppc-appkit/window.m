// Copyright (C) 2026 Lubos Dolezel
//
// An AppKit program for 32-bit PowerPC (Mac OS X 10.5), in the style of that SDK: no Blocks, no Objective-C literals,
// explicit message sends. It opens a window of 400 x 300 points with a text field at the top and a view that draws and
// counts the mouse events it gets, gives the application a menu with an item that has a key equivalent (Command-J), and
// waits for the input of a test driver (tests/ppc-appkit/gui.sh: xdotool on X11, wtype and a virtual pointer on Wayland):
//
//   ppc_appkit_window [<seconds to wait for the input>]
//
// It prints a line for each check and PASS. The checks are:
// - the window appears, visible and key, and the view is drawn (the first, which needs no input, is also run with
//   `ppc_appkit_window 0`: it ends once the window is up);
// - the text typed into the text field arrives as the field's string ("ppc", then a Return which the field's action sees);
// - a click in the view arrives as a mouseDown and a mouseUp with a window location inside the view;
// - the key equivalent of the menu item calls its action, and the menu is the application's main menu;
// - the display backend the program got is the one the driver asked for (DARLING_APPKIT_BACKEND, "x11" or "wayland").
// The program prints READY when it is waiting for the input.
#import <AppKit/AppKit.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(c, ...) do { int ok_ = !!(c); printf("%s: ", ok_ ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
	if (!ok_) failures++; } while (0)

@interface DrawView : NSView {
@public
	int draws, downs, ups, dragged;
	NSPoint downPoint;
}
@end

@implementation DrawView
- (BOOL)acceptsFirstResponder
{
	return NO;
}

- (BOOL)acceptsFirstMouse:(NSEvent*)event
{
	return YES;
}

- (void)drawRect:(NSRect)rect
{
	draws++;
	[[NSColor colorWithCalibratedRed:0.2 green:0.4 blue:0.8 alpha:1.0] set];
	NSRectFill([self bounds]);
	[[NSColor whiteColor] set];
	NSRectFill(NSMakeRect(20, 20, 100, 50));
}

- (void)mouseDown:(NSEvent*)event
{
	downs++;
	downPoint = [self convertPoint:[event locationInWindow] fromView:nil];
}

- (void)mouseDragged:(NSEvent*)event
{
	dragged++;
}

- (void)mouseUp:(NSEvent*)event
{
	ups++;
}
@end

@interface Driver : NSObject {
@public
	NSWindow* window;
	NSTextField* field;
	DrawView* view;
	int menuActions, fieldActions;
	double deadline;
	BOOL ready;
	int wait;
}
- (void)menuAction:(id)sender;
- (void)fieldAction:(id)sender;
- (void)tick:(NSTimer*)timer;
@end

static const char* backendClass(void)
{
	// the class of the display, which AppKit's headers do not declare
	id display = [NSClassFromString(@"NSDisplay") performSelector:@selector(currentDisplay)];
	return [NSStringFromClass([display class]) UTF8String];
}

@implementation Driver
- (void)menuAction:(id)sender
{
	menuActions++;
}

- (void)fieldAction:(id)sender
{
	fieldActions++;
}

- (void)finish
{
	const char* expected = getenv("DARLING_APPKIT_BACKEND");
	CHECK(window != nil && [window isVisible], "the window is visible");
	CHECK(view->draws >= 1, "the view was drawn (%d times)", view->draws);
	if (expected != NULL)
		CHECK(strstr(backendClass(), strcmp(expected, "wayland") == 0 ? "Wayland" : "X11") != NULL,
			"the display backend is %s (%s)", expected, backendClass());
	if (wait > 0) {
		CHECK([window isKeyWindow], "the window is the key window");
		CHECK([[field stringValue] isEqualToString:[NSString stringWithUTF8String:"ppc\xc3\xa9"]],
			"the text field has what was typed (%s)",
			[[field stringValue] UTF8String]);
		CHECK(fieldActions >= 1, "the Return key reached the field's action (%d)", fieldActions);
		CHECK(view->downs == 1 && view->ups == 1, "a click is one mouseDown (%d) and one mouseUp (%d)", view->downs, view->ups);
		NSRect bounds = [view bounds];
		CHECK(view->downs == 1 && NSPointInRect(view->downPoint, bounds), "the mouseDown was at %.0f,%.0f of the view",
			view->downPoint.x, view->downPoint.y);
		CHECK(menuActions == 1, "the key equivalent called the menu item's action (%d)", menuActions);
	}
	NSMenu* main = [NSApp mainMenu];
	CHECK(main != nil && [main numberOfItems] >= 2 && [[main itemAtIndex:1] submenu] != nil, "the application has its main menu");
	printf("%s\n", failures ? "FAIL" : "PASS");
	exit(failures ? 1 : 0);
}

- (void)tick:(NSTimer*)timer
{
	NSTimeInterval now = [NSDate timeIntervalSinceReferenceDate];
	if (!ready && [window isVisible] && view->draws >= 1) {
		ready = YES;
		deadline = now + wait;
		printf("READY\n");
		fflush(stdout);
		if (wait == 0) {
			[self finish];
			return;
		}
	}
	if (!ready)
		return;
	BOOL complete = [[field stringValue] isEqualToString:@"ppc"] && fieldActions >= 1 && view->ups >= 1 && menuActions >= 1;
	if (complete || now > deadline)
		[self finish];
}
@end

int main(int argc, char** argv)
{
	NSAutoreleasePool* pool = [[NSAutoreleasePool alloc] init];
	[NSApplication sharedApplication];
	Driver* driver = [[Driver alloc] init];
	driver->wait = argc > 1 ? atoi(argv[1]) : 0;

	NSMenu* mainMenu = [[NSMenu alloc] initWithTitle:@"Main"];
	NSMenuItem* appItem = [[NSMenuItem alloc] initWithTitle:@"App" action:NULL keyEquivalent:@""];
	NSMenu* appMenu = [[NSMenu alloc] initWithTitle:@"App"];
	[appMenu addItemWithTitle:@"Quit" action:@selector(terminate:) keyEquivalent:@"q"];
	[appItem setSubmenu:appMenu];
	[mainMenu addItem:appItem];
	NSMenuItem* testItem = [[NSMenuItem alloc] initWithTitle:@"Test" action:NULL keyEquivalent:@""];
	NSMenu* testMenu = [[NSMenu alloc] initWithTitle:@"Test"];
	NSMenuItem* hit = [testMenu addItemWithTitle:@"Hit" action:@selector(menuAction:) keyEquivalent:@"j"];
	[hit setTarget:driver];
	[testItem setSubmenu:testMenu];
	[mainMenu addItem:testItem];
	[NSApp setMainMenu:mainMenu];

	NSRect frame = NSMakeRect(200, 200, 400, 300);
	driver->window = [[NSWindow alloc] initWithContentRect:frame
		styleMask:NSTitledWindowMask | NSClosableWindowMask | NSResizableWindowMask backing:NSBackingStoreBuffered defer:NO];
	[driver->window setTitle:@"ppc AppKit"];
	NSView* content = [driver->window contentView];
	driver->view = [[DrawView alloc] initWithFrame:[content bounds]];
	[driver->view setAutoresizingMask:NSViewWidthSizable | NSViewHeightSizable];
	[content addSubview:driver->view];
	driver->field = [[NSTextField alloc] initWithFrame:NSMakeRect(10, [content bounds].size.height - 34, 200, 24)];
	[driver->field setTarget:driver];
	[driver->field setAction:@selector(fieldAction:)];
	[content addSubview:driver->field];
	[driver->window makeKeyAndOrderFront:nil];
	[driver->window makeFirstResponder:driver->field];
	[NSApp activateIgnoringOtherApps:YES];

	[NSTimer scheduledTimerWithTimeInterval:0.25 target:driver selector:@selector(tick:) userInfo:nil repeats:YES];
	[NSApp run];
	[pool release];
	return 0;
}
