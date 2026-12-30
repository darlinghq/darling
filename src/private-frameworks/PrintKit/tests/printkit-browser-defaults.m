// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
/*
 * Regression test for +[PKPrinterBrowser browserWithDelegate:] and
 * +[PKDefaults iCloudPrinters].
 *   clang -fno-objc-arc -framework Foundation \
 *         -o /tmp/printkit-browser-defaults \
 *         src/private-frameworks/PrintKit/tests/printkit-browser-defaults.m
 * Exits non-zero on failure.
 */
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <stdio.h>

@interface NSObject (PrintKitTest)
+ (NSArray *)iCloudPrinters;
+ (instancetype)browserWithDelegate:(id)delegate;
- (id)delegate;
- (void)setDelegate:(id)delegate;
+ (id)_printkitTestUnknownClassSelector;
- (id)_printkitTestUnknownInstanceSelector;
@end

static int fail;
static int gDelegateDeallocCount;
static BOOL gSubclassDeallocated;

static void report(BOOL ok, const char *what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		fail = 1;
}

@interface PKTestDelegateProbe : NSObject
@end

@implementation PKTestDelegateProbe
- (void)dealloc
{
	gDelegateDeallocCount++;
	[super dealloc];
}
@end

static void subclassDealloc(id self, SEL _cmd)
{
	gSubclassDeallocated = YES;
	struct objc_super sup = { self, class_getSuperclass(object_getClass(self)) };
	((void (*)(struct objc_super *, SEL))objc_msgSendSuper)(&sup, _cmd);
}

static id nilInit(id self, SEL _cmd)
{
	(void)_cmd;
	[self release];
	return nil;
}

static void checkStubForwarding(Class cls, const char *name)
{
	SEL unknownCls = @selector(_printkitTestUnknownClassSelector);
	SEL unknownInst = @selector(_printkitTestUnknownInstanceSelector);

	BOOL clsUnknownResponds = [cls respondsToSelector:unknownCls];
	report(!clsUnknownResponds, name);

	BOOL threw = NO;
	id clsResult = (id)0x1;
	@try {
		clsResult = [cls _printkitTestUnknownClassSelector];
	} @catch (NSException *ex) {
		(void)ex;
		threw = YES;
	}
	report(!threw && clsResult == nil, "unknown class selector forwards without throwing and returns nil");

	id inst = [[cls alloc] init];
	BOOL instUnknownResponds = [inst respondsToSelector:unknownInst];
	report(!instUnknownResponds, "instance respondsToSelector: is NO for unknown selector");

	threw = NO;
	id instResult = (id)0x1;
	@try {
		instResult = [inst _printkitTestUnknownInstanceSelector];
	} @catch (NSException *ex) {
		(void)ex;
		threw = YES;
	}
	report(!threw && instResult == nil, "unknown instance selector forwards without throwing and returns nil");
	[inst release];
}

int main(void)
{
	void *handle = dlopen("/System/Library/PrivateFrameworks/PrintKit.framework/Versions/A/PrintKit", RTLD_NOW);
	report(handle != NULL, "dlopen PrintKit succeeds");
	if (!handle)
		return 1;

	Class defaultsClass = NSClassFromString(@"PKDefaults");
	Class browserClass = NSClassFromString(@"PKPrinterBrowser");
	report(defaultsClass != Nil, "PKDefaults class is loaded");
	report(browserClass != Nil, "PKPrinterBrowser class is loaded");
	if (defaultsClass == Nil || browserClass == Nil)
		return 1;

	BOOL hasICloud = [defaultsClass respondsToSelector:@selector(iCloudPrinters)];
	BOOL hasBrowser = [browserClass respondsToSelector:@selector(browserWithDelegate:)];
	report(hasICloud, "PKDefaults responds to +iCloudPrinters");
	report(hasBrowser, "PKPrinterBrowser responds to +browserWithDelegate:");

	@autoreleasepool {
		checkStubForwarding(defaultsClass, "PKDefaults class respondsToSelector: is NO for unknown selector");
		checkStubForwarding(browserClass, "PKPrinterBrowser class respondsToSelector: is NO for unknown selector");

		if (hasICloud) {
			NSArray *printers = [defaultsClass iCloudPrinters];
			report(printers != nil && [printers isKindOfClass:[NSArray class]] && [printers count] == 0,
			       "+[PKDefaults iCloudPrinters] returns an empty NSArray");
		}

		if (hasBrowser) {
			gDelegateDeallocCount = 0;
			PKTestDelegateProbe *delegate1 = [[PKTestDelegateProbe alloc] init];
			id browser = [[browserClass browserWithDelegate:delegate1] retain];
			report(browser != nil && [browser isKindOfClass:browserClass],
			       "+[PKPrinterBrowser browserWithDelegate:] returns a PKPrinterBrowser instance");
			report([browser delegate] == delegate1, "delegate matches argument passed to browserWithDelegate:");

			[delegate1 release];
			report(gDelegateDeallocCount == 1, "browserWithDelegate: does not retain delegate");

			PKTestDelegateProbe *delegate2 = [[PKTestDelegateProbe alloc] init];
			[browser setDelegate:delegate2];
			report([browser delegate] == delegate2, "setDelegate: stores non-nil delegate");
			[delegate2 release];
			report(gDelegateDeallocCount == 2, "setDelegate: does not retain delegate");

			[browser setDelegate:nil];
			report([browser delegate] == nil, "setDelegate:nil clears delegate");
			[browser release];

			id nilBrowser = [browserClass browserWithDelegate:nil];
			report(nilBrowser != nil && [nilBrowser isKindOfClass:browserClass] && [nilBrowser delegate] == nil,
			       "browserWithDelegate:nil returns instance with nil delegate");

			Class subClass = objc_allocateClassPair(browserClass, "PKTestBrowserSubclass", 0);
			if (subClass != Nil) {
				class_addMethod(subClass, @selector(dealloc), (IMP)subclassDealloc, "v@:");
				objc_registerClassPair(subClass);
				gSubclassDeallocated = NO;
				@autoreleasepool {
					id sub = [subClass browserWithDelegate:nil];
					report(sub != nil && [sub isKindOfClass:subClass],
					       "+browserWithDelegate: instantiates subclass via self");
				}
				report(gSubclassDeallocated, "+browserWithDelegate: returns autoreleased (+0) instance");
			}

			Class nilInitClass = objc_allocateClassPair(browserClass, "PKTestNilInitBrowser", 0);
			if (nilInitClass != Nil) {
				class_addMethod(nilInitClass, @selector(init), (IMP)nilInit, "@@:");
				objc_registerClassPair(nilInitClass);
				id failed = [nilInitClass browserWithDelegate:nil];
				report(failed == nil, "+browserWithDelegate: handles nil from init without crashing");
			}
		}
	}
	return fail;
}
