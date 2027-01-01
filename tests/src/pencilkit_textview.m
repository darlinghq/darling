/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/*
 * Covers the QUIRK in src/frameworks/PencilKit/src/NSTextView+PencilKit.m: undocumented class methods of NSTextView that
 * appear when PencilKit is loaded, NO at first, with one value for all subclasses.
 */

#import <AppKit/AppKit.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@interface NSTextView (PencilKitTest)
+ (BOOL)enableDrawingAttachmentViews;
+ (void)setEnableDrawingAttachmentViews:(BOOL)enable;
@end

@interface TestTextView : NSTextView
@end
@implementation TestTextView
@end

static int failures;

static void expect(BOOL condition, const char *what)
{
	printf("%s: %s\n", condition ? "ok" : "FAIL", what);
	failures += !condition;
}

int main(void)
{
	@autoreleasepool {
		setvbuf(stdout, NULL, _IONBF, 0);
		SEL get = @selector(enableDrawingAttachmentViews), set = @selector(setEnableDrawingAttachmentViews:);
		expect(![NSTextView respondsToSelector:get] && ![NSTextView respondsToSelector:set], "AppKit alone has neither class method");
		if (!dlopen("/System/Library/Frameworks/PencilKit.framework/PencilKit", RTLD_NOW)) {
			printf("FAIL: %s\n", dlerror());
			return 1;
		}
		BOOL present = [NSTextView respondsToSelector:get] && [NSTextView respondsToSelector:set];
		expect(present, "NSTextView has both class methods");
		if (!present)
			return 1;
		char type[8];
		method_getReturnType(class_getClassMethod(NSTextView.class, get), type, sizeof(type));
		expect(strcmp(type, @encode(BOOL)) == 0, "the getter returns a BOOL");
		expect(![NSTextView instancesRespondToSelector:set], "text views have no such method");
		expect(!NSTextView.enableDrawingAttachmentViews, "the value is NO at first");
		NSTextView.enableDrawingAttachmentViews = YES;
		expect(NSTextView.enableDrawingAttachmentViews && TestTextView.enableDrawingAttachmentViews, "a subclass sees the value");
		TestTextView.enableDrawingAttachmentViews = NO;
		expect(!NSTextView.enableDrawingAttachmentViews, "a subclass changes the value for all");
		puts(failures ? "FAIL: pencilkit_textview" : "PASS: pencilkit_textview");
	}
	return failures != 0;
}
