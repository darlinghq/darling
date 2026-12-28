// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Shared by the tests of AppSupportUI. They are built twice: for the AppKit copy, and with APPSUPPORTUI_CATALYST for the
// UIKit copy in /System/iOSSupport. The frameworks are loaded by path.
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <float.h>
#include <math.h>
#include <objc/message.h>
#include <objc/runtime.h>

#ifdef APPSUPPORTUI_CATALYST
#define ROOT "/System/iOSSupport"
#define LAYOUT "layoutIfNeeded"
#define PLATFORM_VIEW "UIView"
#else
#define ROOT ""
#define LAYOUT "layoutSubtreeIfNeeded"
#define PLATFORM_VIEW "NSView"
#endif

static int failures;

#define expect(condition, ...) do { if (!(condition)) { printf("FAIL: " __VA_ARGS__); puts(""); failures++; } } while (0)

#define CALL(result, object, name, types, ...) ((result (*)(id, SEL, types))objc_msgSend)(object, sel_registerName(name), __VA_ARGS__)
#define GET(result, object, name) ((result (*)(id, SEL))objc_msgSend)(object, sel_registerName(name))

static CGRect frameOf(id view)
{
#ifdef __x86_64__
	return ((CGRect (*)(id, SEL))objc_msgSend_stret)(view, sel_registerName("frame"));
#else
	return GET(CGRect, view, "frame");
#endif
}

// A view that wants the size it was made with.
static const char sizeKey;
static CGSize ownSize(id self, SEL selector)
{
	CGSize size;
	[objc_getAssociatedObject(self, &sizeKey) getValue:&size];
	return size;
}

static CGSize fittingSize(id self, SEL selector, CGSize limit)
{
	return ownSize(self, selector);
}

static id box(CGFloat width, CGFloat height)
{
	static Class class;
	if (!class) {
		class = objc_allocateClassPair(objc_getClass(PLATFORM_VIEW), "TestBox", 0);
		class_addMethod(class, sel_registerName("intrinsicContentSize"), (IMP)ownSize, "{CGSize=dd}@:");
		// The UIKit copy asks its views with this one.
		class_addMethod(class, sel_registerName("sizeThatFits:"), (IMP)fittingSize, "{CGSize=dd}@:{CGSize=dd}");
		objc_registerClassPair(class);
	}
	CGSize size = CGSizeMake(width, height);
	id view = [CALL(id, [class alloc], "initWithFrame:", CGRect, CGRectZero) autorelease];
	objc_setAssociatedObject(view, &sizeKey, [NSValue valueWithBytes:&size objCType:@encode(CGSize)], OBJC_ASSOCIATION_RETAIN);
	return view;
}

static NSArray *boxes(void)
{
	return [NSArray arrayWithObjects:box(40, 20), box(60, 30), box(20, 10), nil];
}

static void setAlignment(id container, long alignment, id view, long axis)
{
	((void (*)(id, SEL, long, id, long))objc_msgSend)(container, sel_registerName("setAlignment:forView:inAxis:"), alignment, view, axis);
}

static __attribute__((unused)) long alignmentOf(id container, id view, long axis)
{
	return ((long (*)(id, SEL, id, long))objc_msgSend)(container, sel_registerName("alignmentForView:inAxis:"), view, axis);
}

static id make(const char *class, NSArray *views)
{
	return [CALL(id, [objc_getClass(class) alloc], "initWithArrangedSubviews:", id, views) autorelease];
}

// Lays VIEW out in WIDTH x HEIGHT and compares the size it wants and the frames of VIEWS. The expected frames are exact:
// the origins are rounded down and the sizes up to whole pixels.
static void checkLayout(const char *what, id view, NSArray *views, CGFloat width, CGFloat height, CGSize own, const CGFloat (*frames)[4])
{
	CGSize size = GET(CGSize, view, "intrinsicContentSize");
	expect(CGSizeEqualToSize(size, own), "%s: own size %g x %g, not %g x %g", what, size.width, size.height, own.width, own.height);

	CALL(void, view, "setFrame:", CGRect, CGRectMake(0, 0, width, height));
	GET(void, view, LAYOUT);
#ifdef APPSUPPORTUI_CATALYST
	CGFloat scale = GET(CGFloat, GET(id, (id)objc_getClass("UIScreen"), "mainScreen"), "scale");
#else
	CGFloat scale = 1;
#endif
	for (NSUInteger i = 0; i < views.count; i++) {
		CGRect frame = frameOf([views objectAtIndex:i]);
		CGFloat actual[] = { frame.origin.x, frame.origin.y, frame.size.width, frame.size.height }, expected[4];
		BOOL same = YES;
		for (int k = 0; k < 4; k++) {
			expected[k] = (k < 2 ? floor(frames[i][k] * scale + 0.001) : ceil(frames[i][k] * scale - 0.001)) / scale;
			if (fabs(actual[k] - expected[k]) > 0.001) same = NO;
		}
		expect(same, "%s: view %lu is at %g %g %g %g, not at %g %g %g %g", what, (unsigned long)i, actual[0], actual[1], actual[2], actual[3],
			expected[0], expected[1], expected[2], expected[3]);
	}
}

#define THIRD (1.0 / 3)

static void *loadFramework(void)
{
	void *library = dlopen(ROOT "/System/Library/PrivateFrameworks/AppSupportUI.framework/AppSupportUI", RTLD_NOW);
	if (!library) printf("FAIL: %s\n", dlerror());
	return library;
}
