// Copyright (C) 2026 Lubos Dolezel
//
// The title of a push button of a program on the classic screen is bounded by the control's rectangle only (Inside Macintosh:
// Macintosh Toolbox Essentials, Control Manager): such a program's buttons are sized for the classic system font, and ours is
// wider. i386 only (the classic screen is 32-bit). Needs a window system.
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef __LP64__
int main(void)
{
	printf("SKIP classic_screen_button_title (the classic screen is 32-bit)\n");
	return 77;
}
#else

// The first and last column with dark pixels in the middle rows of a push button 60 wide and 20 high, away from its frame
static int inkColumns(WindowRef window, CFStringRef title, int* first, int* last)
{
	enum { width = 60, height = 20 };
	static unsigned char pixels[width * height * 4];
	ControlRef button = NULL;
	Rect rect = { 10, 10, 10 + height, 10 + width };
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef ctx = CGBitmapContextCreate(pixels, width, height, 8, width * 4, space, (CGBitmapInfo) kCGImageAlphaPremultipliedLast);
	EventRef event = NULL;
	ControlPartCode part = kControlEntireControl;
	int found = 0;

	CGColorSpaceRelease(space);
	if (!ctx || CreatePushButtonControl(window, &rect, title, &button) != noErr)
		return 0;
	CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
	CGContextFillRect(ctx, CGRectMake(0, 0, width, height));
	// the context of a view has its origin at the top left
	CGContextTranslateCTM(ctx, 0, height);
	CGContextScaleCTM(ctx, 1, -1);
	if (CreateEvent(NULL, kEventClassControl, kEventControlDraw, 0, kEventAttributeNone, &event) != noErr)
		return 0;
	SetEventParameter(event, kEventParamDirectObject, typeControlRef, sizeof(button), &button);
	SetEventParameter(event, kEventParamCGContextRef, typeCGContextRef, sizeof(ctx), &ctx);
	SetEventParameter(event, kEventParamControlPart, typeControlPartCode, sizeof(part), &part);
	SendEventToEventTarget(event, GetControlEventTarget(button));
	for (int x = 2; x < width - 2; x++)
		for (int y = 6; y < height - 6; y++)
		{
			unsigned char* p = pixels + (y * width + x) * 4;

			if (p[0] + p[1] + p[2] < 250)
			{
				if (!found)
					*first = x;
				found = 1;
				*last = x;
			}
		}
	ReleaseEvent(event);
	CGContextRelease(ctx);
	DisposeControl(button);
	return found;
}

int main(void)
{
	OSStatus (*begin)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)
		= (OSStatus (*)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)) dlsym(RTLD_DEFAULT, "_HIClassicScreenBegin");
	WindowRef window = NULL;
	ControlRef root = NULL;
	Rect bounds = { 60, 40, 160, 240 };
	int first = -1, last = -1;

	if (!begin || begin(640, 480, 1, "classic_screen_button_title", NULL, false) != noErr
		|| CreateNewWindow(kFloatingWindowClass, kWindowStandardHandlerAttribute, &bounds, &window) != noErr)
	{
		printf("FAIL: no classic screen\n");
		return 1;
	}
	CreateRootControl(window, &root);
	if (!inkColumns(window, CFSTR("WWWWWWWWWWWWWWWWWWWWWWWW"), &first, &last) || first > 5 || last < 54)
	{
		printf("FAIL classic_screen_button_title: ink from %d to %d\n", first, last);
		return 1;
	}
	printf("PASS classic_screen_button_title\n");
	return 0;
}
#endif
