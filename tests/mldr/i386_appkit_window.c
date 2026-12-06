/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// An i386 Cocoa program that opens a window, draws into it (a filled rectangle and a line of text) and quits after
// two seconds: Darling's i386 AppKit and CoreGraphics on the host's display libraries (and libdbus, which AppKit binds
// when it loads), in process through the host-library bridge (src/startup/mldr/emu/emu_hostlib32.c) or through mldr32.
// It loads AppKit and the Objective-C runtime with dlopen and calls them through the runtime, as the SDK of the source
// tree can neither compile AppKit's headers for i386 (they need Carbon headers it lacks) nor link against it. It
// prints how often the view was drawn and whether the window is visible, then PASS (exit status 0) or FAIL (1); the
// window can be looked at on the display server meanwhile. Built with the Darling SDK:
//
//   clang -target i386-apple-macos10.13 -isysroot $SDK -o i386_appkit_window tests/mldr/i386_appkit_window.c
//
// Run it in Darling with DISPLAY set to an X server of your own (Xvfb), or with WAYLAND_DISPLAY set to the full host
// path of a headless compositor's socket and DARLING_APPKIT_BACKEND=wayland, and again with DARLING_I386_IN_PROCESS=0
// for mldr32; DBUS_SESSION_BUS_ADDRESS may name a private bus (dbus-daemon --session) or be "disabled:".

typedef struct { float x, y, width, height; } Rect32; // NSRect: CGFloat is float on i386
typedef struct { float x, y; } Point32;

#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct objc_object* id;
typedef struct objc_selector* SEL;
typedef struct objc_class* Class;
typedef void (*IMP)(void);
typedef signed char BOOL;

static Class (*objc_getClass)(const char*);
static SEL (*sel_registerName)(const char*);
static Class (*objc_allocateClassPair)(Class, const char*, size_t);
static void (*objc_registerClassPair)(Class);
static BOOL (*class_addMethod)(Class, SEL, IMP, const char*);
static void (*objc_msgSend)(void);
static void (*NSRectFill)(Rect32);


#define SEND(type, obj, name, ...) ((type)objc_msgSend)((id)(obj), sel_registerName(name), ##__VA_ARGS__)

static int draws;
static id window;

static id nsstring(const char* s)
{
	return SEND(id (*)(id, SEL, const char*), objc_getClass("NSString"), "stringWithUTF8String:", s);
}

static void draw_rect(id self, SEL cmd, Rect32 dirty)
{
	(void)self; (void)cmd; (void)dirty;
	id color = SEND(id (*)(id, SEL, float, float, float, float), objc_getClass("NSColor"),
		"colorWithCalibratedRed:green:blue:alpha:", 0.2f, 0.4f, 0.8f, 1.0f);
	SEND(void (*)(id, SEL), color, "set");
	NSRectFill((Rect32){ 10, 10, 100, 60 });
	SEND(void (*)(id, SEL, Point32, id), nsstring("i386 in-process"), "drawAtPoint:withAttributes:", (Point32){ 10, 90 },
		(id)NULL);
	draws++;
}

static void fire(id self, SEL cmd, id timer)
{
	(void)self; (void)cmd; (void)timer;
	const BOOL visible = SEND(BOOL (*)(id, SEL), window, "isVisible");
	printf("draws %d, visible %d\n", draws, visible);
	printf("%s\n", draws > 0 && visible ? "PASS" : "FAIL");
	fflush(stdout);
	if (draws == 0 || !visible)
		exit(1);
	SEND(void (*)(id, SEL, id), SEND(id (*)(id, SEL), objc_getClass("NSApplication"), "sharedApplication"), "terminate:",
		(id)NULL);
}

static void* need(void* lib, const char* name)
{
	void* p = dlsym(lib, name);
	if (p == NULL) {
		printf("FAIL: %s: %s\n", name, dlerror());
		exit(1);
	}
	return p;
}

int main(void)
{
	void* objc = dlopen("/usr/lib/libobjc.A.dylib", RTLD_NOW);
	void* appkit = dlopen("/System/Library/Frameworks/AppKit.framework/AppKit", RTLD_NOW);
	if (objc == NULL || appkit == NULL) {
		printf("FAIL: dlopen: %s\n", dlerror());
		return 1;
	}
	objc_getClass = need(objc, "objc_getClass");
	sel_registerName = need(objc, "sel_registerName");
	objc_allocateClassPair = need(objc, "objc_allocateClassPair");
	objc_registerClassPair = need(objc, "objc_registerClassPair");
	class_addMethod = need(objc, "class_addMethod");
	objc_msgSend = need(objc, "objc_msgSend");
	NSRectFill = need(appkit, "NSRectFill");
	id pool = SEND(id (*)(id, SEL), SEND(id (*)(id, SEL), objc_getClass("NSAutoreleasePool"), "alloc"), "init");
	id app = SEND(id (*)(id, SEL), objc_getClass("NSApplication"), "sharedApplication");
	SEND(BOOL (*)(id, SEL, long), app, "setActivationPolicy:", 0L);

	Class view_class = objc_allocateClassPair(objc_getClass("NSView"), "I386TestView", 0);
	class_addMethod(view_class, sel_registerName("drawRect:"), (IMP)draw_rect, "v@:{_NSRect={_NSPoint=ff}{_NSSize=ff}}");
	objc_registerClassPair(view_class);
	Class quit_class = objc_allocateClassPair(objc_getClass("NSObject"), "I386Quitter", 0);
	class_addMethod(quit_class, sel_registerName("fire:"), (IMP)fire, "v@:@");
	objc_registerClassPair(quit_class);

	const Rect32 frame = { 100, 100, 320, 200 };
	window = SEND(id (*)(id, SEL, Rect32, unsigned long, unsigned long, BOOL),
		SEND(id (*)(id, SEL), objc_getClass("NSWindow"), "alloc"), "initWithContentRect:styleMask:backing:defer:",
		frame, 1UL | 2UL, 2UL, (BOOL)0);
	SEND(void (*)(id, SEL, id), window, "setTitle:", nsstring("i386 AppKit window"));
	id view = SEND(id (*)(id, SEL, Rect32), SEND(id (*)(id, SEL), (id)view_class, "alloc"), "initWithFrame:",
		(Rect32){ 0, 0, 320, 200 });
	SEND(void (*)(id, SEL, id), window, "setContentView:", view);
	SEND(void (*)(id, SEL, id), window, "makeKeyAndOrderFront:", (id)NULL);
	printf("window %ld\n", SEND(long (*)(id, SEL), window, "windowNumber"));
	fflush(stdout);

	id quitter = SEND(id (*)(id, SEL), SEND(id (*)(id, SEL), (id)quit_class, "alloc"), "init");
	SEND(id (*)(id, SEL, double, id, SEL, id, BOOL), objc_getClass("NSTimer"),
		"scheduledTimerWithTimeInterval:target:selector:userInfo:repeats:", 2.0, quitter, sel_registerName("fire:"),
		(id)NULL, (BOOL)0);
	SEND(void (*)(id, SEL), app, "run");
	SEND(void (*)(id, SEL), pool, "drain");
	return 0;
}
