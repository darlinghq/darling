// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The names of small private frameworks that use AppKit or exist only for Mac Catalyst, with the superclasses and results of
// macOS 26.7.3. Build on a Mac: clang private_stub_views.m -framework AppKit, and for Mac Catalyst
// clang -target x86_64-apple-ios26.0-macabi private_stub_views.m -framework Foundation

#import <Foundation/Foundation.h>
#include <TargetConditionals.h>
#if !TARGET_OS_MACCATALYST
#import <AppKit/AppKit.h>
#endif
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

// A process for macOS cannot load the frameworks of Mac Catalyst on a Mac. Darling can.
static const char *const classes[][3] = {
#if TARGET_OS_MACCATALYST || defined(DARLING)
	{ "/System/iOSSupport CallsSearch", "MPAnalyticsLogger", "NSObject" },
	{ "/System/iOSSupport TeaSnappy", "SNAssembly", "NSObject" },
	{ "/System/iOSSupport TeaSnappy", "SNTestRunner", "NSObject" },
#endif
#ifdef DARLING
	// The superclasses are guesses.
	{ "/System/iOSSupport ContactsAutocompleteUI", "CNAutocompleteSearchController", "NSObject" },
	{ "/System/iOSSupport ContactsAutocompleteUI", "CNComposeRecipient", "NSObject" },
#endif
#if !TARGET_OS_MACCATALYST
	{ " AOSUI", "MMUpsellWebKitViewController", "NSObject" },
	{ " CharacterPicker", "CPKEmojiDataSource", "CPKDefaultDataSource" },
	{ " CharacterPicker", "CPKPopover", "NSPopover" },
	{ " ContactsAutocompleteUI", "CNAutocompleteResultFormatter", "NSFormatter" },
	{ " ContactsAutocompleteUI", "CNAutocompleteSuggestionsViewController", "NSViewController" },
	{ " ContactsAutocompleteUI", "CNExtendedAutocompleteResultWindow", "CNMixedModelAutocompleteResultWindow" },
	{ " IntentsCore", "INCAppLaunchRequest", "NSObject" },
	{ " IntentsCore", "INCExtensionConnection", "NSObject" },
	{ " LoginUIKit", "LUI2MultiWindowController", "NSObject" },
#endif
};

static int failures;

static void expect(BOOL condition, const char *what)
{
	if (condition) return;
	printf("FAIL: %s\n", what);
	failures++;
}

static void *address(const char *framework, const char *prefix, const char *name)
{
	const char *space = strchr(framework, ' ');
	char path[256], symbol[128];

	snprintf(path, sizeof(path), "%.*s/System/Library/PrivateFrameworks/%s.framework/%s", (int)(space - framework), framework,
		space + 1, space + 1);
	snprintf(symbol, sizeof(symbol), "%s%s", prefix, name);
	void *handle = dlopen(path, RTLD_NOW);
	return handle ? dlsym(handle, symbol) : NULL;
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	setvbuf(stdout, NULL, _IOLBF, 0);

	for (size_t i = 0; i < sizeof(classes) / sizeof(classes[0]); i++) {
		Class class = (Class)address(classes[i][0], "OBJC_CLASS_$_", classes[i][1]);
		const char *parent = class ? class_getName(class_getSuperclass(class)) : "missing";
		if (strcmp(parent, classes[i][2])) {
			printf("FAIL: the superclass of %s is %s\n", classes[i][1], parent);
			failures++;
		}
#ifdef DARLING
		// The classes are stubs here: a message that nobody implements gives nil. Objects of AppKit need a display.
		expect(class && ![class performSelector:@selector(darlingTestMessage)], classes[i][1]);
		if (class_getSuperclass(class) == [NSObject class]) {
			id object = [[[class alloc] init] autorelease];
			expect(object && ![object performSelector:@selector(darlingTestMessage)], classes[i][1]);
		}
#endif
	}

#if !TARGET_OS_MACCATALYST
	NSString *const *name = address(" AOSUI", "", "MMAccountPropertiesChangedNotification");
	expect(name && [*name isEqualToString:@"com.me.accountPropertyChanged"], "MMAccountPropertiesChangedNotification");

	Class window = objc_getClass("CNExtendedAutocompleteResultWindow");
	expect([window isSubclassOfClass:[NSWindow class]], "CNExtendedAutocompleteResultWindow is a window");

	NSImage *(*imageOfSize)(CGImageRef, CGSize) = address(" LoginUIKit", "", "LUICreateImageOfSizeFromCGImage");
	expect(imageOfSize != NULL, "LUICreateImageOfSizeFromCGImage is missing");
	if (imageOfSize) {
		CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
		CGContextRef context = CGBitmapContextCreate(NULL, 100, 50, 8, 400, space, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
		CGImageRef picture = CGBitmapContextCreateImage(context);
		NSImage *small = imageOfSize(picture, CGSizeMake(40, 40)), *same = imageOfSize(picture, CGSizeZero);
		NSAutoreleasePool *inner = [[NSAutoreleasePool alloc] init];
		NSImage *kept = [imageOfSize(picture, CGSizeMake(40, 40)) retain];

		expect([small isKindOfClass:[NSImage class]] && NSEqualSizes([small size], NSMakeSize(40, 40)), "image of 40 x 40");
		expect([same isKindOfClass:[NSImage class]] && NSEqualSizes([same size], NSMakeSize(100, 50)), "image without a size");
		expect(!imageOfSize(NULL, CGSizeMake(40, 40)), "image of no picture");
		expect(!imageOfSize(picture, CGSizeMake(40, 0)) && !imageOfSize(picture, CGSizeMake(0, 40)), "image of size zero");
		[inner drain];
		expect([kept retainCount] == 1, "the caller does not own the image");
		[kept release];
		CGImageRelease(picture);
		CGContextRelease(context);
		CGColorSpaceRelease(space);
	}
	expect(address(" LoginUIKit", "", "LUICopyDesktopPictureForScreenLock") != NULL, "LUICopyDesktopPictureForScreenLock is missing");
#endif

	puts(failures ? "FAILED" : "PASS");
	[pool drain];
	return failures != 0;
}
