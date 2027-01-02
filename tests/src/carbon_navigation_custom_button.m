// Copyright (C) 2026 Lubos Dolezel
//
// Navigation Services: a push button of a Save dialog's custom area is seen at the size of its dialog item (20 points high),
// although the Cocoa button that draws it keeps room around its bezel inside its own frame.
//
// PASS carbon_navigation_custom_button / FAIL ...; 32-bit only; needs a window system.
#include <Carbon/Carbon.h>
#import <Cocoa/Cocoa.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS carbon_navigation_custom_button (no 64-bit API)\n");
	return 0;
}
#else

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static NavDialogRef g_dialog;
static BOOL g_seen;

static void on_alarm(int sig)
{
	printf("FAIL: timed out\n");
	fflush(stdout);
	_exit(1);
}

static void look(NSView* view)
{
	if ([view isKindOfClass: [NSButton class]] && [[(NSButton*) view title] isEqualToString: @"Choose"])
	{
		NSRect seen = [view alignmentRectForFrame: [view frame]];

		g_seen = YES;
		CHECK(seen.size.width == 90 && seen.size.height == 20);
		CHECK(seen.origin.x == 10);
	}
	for (NSView* child in [view subviews])
		look(child);
}

static void inspect(CFRunLoopTimerRef timer, void* info)
{
	for (NSWindow* window in [NSApp windows])
		if ([window isVisible])
			look([window contentView]);
	if (g_seen)
	{
		CFRunLoopTimerInvalidate(timer);
		[NSApp abortModal];
	}
}

static void navEvent(NavEventCallbackMessage message, NavCBRecPtr parameters, void* userData)
{
	if (message == kNavCBCustomize && parameters->customRect.right == 0)
	{
		parameters->customRect.right = 300;
		parameters->customRect.bottom = 60;
	}
	if (message == kNavCBStart)
	{
		// one push button, as a dialog item list in memory
		struct { short count; long handle; Rect box; UInt8 type, length; char text[6]; } __attribute__((packed)) list =
			{ 0, 0, { 20, 10, 40, 100 }, kButtonDialogItem, 6, { 'C', 'h', 'o', 'o', 's', 'e' } };
		Handle items = NewHandle(sizeof(list));

		memcpy(*items, &list, sizeof(list));
		CHECK(NavCustomControl(parameters->context, kNavCtlAddControlList, items) == noErr);
	}
}

int main(void)
{
	NavDialogCreationOptions options;
	CFRunLoopTimerRef timer;

	signal(SIGALRM, on_alarm);
	alarm(60);
	@autoreleasepool
	{
		NavGetDefaultDialogCreationOptions(&options);
		options.modality = kWindowModalityAppModal;
		options.saveFileName = CFSTR("Untitled");
		CHECK(NavCreatePutFileDialog(&options, 'TEXT', 'ttxt', NewNavEventUPP(navEvent), NULL, &g_dialog) == noErr);
		timer = CFRunLoopTimerCreate(NULL, CFAbsoluteTimeGetCurrent() + 2, 1, 0, 0, inspect, NULL);
		CFRunLoopAddTimer(CFRunLoopGetCurrent(), timer, kCFRunLoopCommonModes);
		CHECK(NavDialogRun(g_dialog) == noErr);
		CHECK(g_seen);
		NavDialogDispose(g_dialog);
	}
	printf(g_failures ? "FAIL carbon_navigation_custom_button\n" : "PASS carbon_navigation_custom_button\n");
	return g_failures != 0;
}

#endif
