// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names of three private frameworks that Books imports, with the results of
// macOS 26.7.3.
// Build on a Mac: clang -fno-objc-arc private_stub_books.m -framework CoreGraphics -framework Foundation

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#include <dlfcn.h>
#include <math.h>
#include <objc/runtime.h>
#include <stdio.h>

#ifndef ROOT
#define ROOT ""
#endif
#define CALL(type, name, ...) ((type (*)(__VA_ARGS__))find(#name))

// A framework, its classes with their superclasses, and its other names
static const char *const frameworks[][3] = {
	{ "/System/Library/PrivateFrameworks/BookCoverUtility.framework/BookCoverUtility",
		"BCUPurgeableImage:NSObject ",
		"BCUCoverEffectsIdentifierSeriesStackDiagonal BCUCoverEffectsIdentifierSeriesStackHorizontal "
		"BCUCoverEffectsIdentifierSeriesStackHorizontalRTL " },
	{ "/System/Library/PrivateFrameworks/BookLibraryCore.framework/BookLibraryCore",
		"BLBookletMigrationInfo:NSObject BLBookletMigrationStore:NSObject BLDownloadManifestRequest:BLRequest "
		"BLDownloadStatus:NSObject BLJaliscoBookletItem:NSObject BLJaliscoDAAPClient:NSObject "
		"BLLibraryUtility:NSObject BLMetadataStore:NSObject BLPurchaseRequest:BLRequest "
		"BLPurchaseResponseItem:NSObject BLRequest:NSObject BLUtilities:NSObject IMLibraryPlist:NSObject ",
		"BLDownloadKindAudiobook BLDownloadKindEBook BLDownloadKindPDF BLDownloadQueuePropertyIsPurchase "
		"BLDownloadQueuePropertyStoreItemIdentifier BLJaliscoDAAPClientErrorDomain "
		"BLDownloadQueuePurchaseFailedNotification BLDownloadQueuePurchaseSucceededNotification " },
	{ "/System/Library/PrivateFrameworks/BookUtility.framework/BookUtility",
		"BUAccountsProvider:NSObject BUAppGroup:NSObject BUBag:NSObject BUCoalescingCallBlock:NSObject "
		"BUNetworkMonitor:NSObject BURestrictionsProvider:NSObject BUZipArchive:NSObject "
		"BUZipFileArchive:BUZipArchive ",
		"BUBooksGroupContainerIdentifier BUClassAndProtocolCast BUDynamicCast "
		"BUIsGDPRAcknowledgementNeededForBooks BUIsRunningTests BUOnboardingAllBundleIDs BUProtocolCast "
		"BUStoreIdFromObject BUStoreIdStringFromObject CGPointAdd CGPointMultiply CGPointRoundForScale "
		"CGPointSubtract CGRectCenterRectInRect CGRectFitRectInRect CGRectFitRectInRectAbsoluteNoRounding "
		"CGRectFitRectInRectClip CGRectGetCenter CGRectGetCenterNoRounding CGRectMakeWithCenterAndSize "
		"CGRectMakeWithOriginSize CGRectMakeWithSize CGRectRoundedForScale CGSizeCeilForScale CGSizeScale "
		"CGSizeScaledToFillInSize CGSizeScaleThatFillsInCGSize CGSizeScaleThatFitsInCGSize " },
};
enum { frameworkCount = sizeof(frameworks) / sizeof(frameworks[0]) };

static void *handles[frameworkCount];
static int failures;

static void expect(BOOL right, const char *what)
{
	if (right) return;
	printf("FAIL: %s\n", what);
	failures++;
}

static void *find(const char *name)
{
	for (int i = 0; i < frameworkCount; i++) {
		char wanted[128];
		snprintf(wanted, sizeof(wanted), "%s ", name);
		if (strstr(frameworks[i][2], wanted)) return dlsym(handles[i], name);
	}
	return NULL;
}

static NSArray *words(const char *text)
{
	return [[[NSString stringWithUTF8String:text] stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]] componentsSeparatedByString:@" "];
}

static void testNames(int i)
{
	for (NSString *each in words(frameworks[i][1])) {
		if (![each length]) continue;
		NSArray *names = [each componentsSeparatedByString:@":"];
		Class class = (Class)dlsym(handles[i], [[@"OBJC_CLASS_$_" stringByAppendingString:[names objectAtIndex:0]] UTF8String]);
		expect(class && [NSStringFromClass(class_getSuperclass(class)) isEqualToString:[names objectAtIndex:1]], [each UTF8String]);
#ifdef DARLING
		// The classes are stubs here: a message that nobody implements gives nil.
		expect(class && ![class performSelector:@selector(darlingTestMessage)], [each UTF8String]);
#endif
	}
	for (NSString *each in words(frameworks[i][2])) expect(![each length] || dlsym(handles[i], [each UTF8String]), [each UTF8String]);
}

static void testTexts(void)
{
	static const char *const texts[][2] = {
		{ "BCUCoverEffectsIdentifierSeriesStackDiagonal", "BCUCoverEffectsIdentifierSeriesStackDiagonal" },
		{ "BCUCoverEffectsIdentifierSeriesStackHorizontal", "BCUCoverEffectsIdentifierSeriesStackHorizontal" },
		{ "BCUCoverEffectsIdentifierSeriesStackHorizontalRTL", "BCUCoverEffectsIdentifierSeriesStackHorizontalRTL" },
		{ "BLDownloadKindAudiobook", "book" },
		{ "BLDownloadKindEBook", "ebook" },
		{ "BLDownloadKindPDF", "pdf" },
		{ "BLDownloadQueuePropertyIsPurchase", "isPurchase" },
		{ "BLDownloadQueuePropertyStoreItemIdentifier", "storeItemIdentifier" },
		{ "BLJaliscoDAAPClientErrorDomain", "BLJaliscoDAAPClientError" },
		{ "BUBooksGroupContainerIdentifier", "group.com.apple.iBooks" },
	};
	for (int i = 0; i < (int)(sizeof(texts) / sizeof(texts[0])); i++) {
		NSString **text = find(texts[i][0]);
		expect([*text isEqualToString:[NSString stringWithUTF8String:texts[i][1]]], texts[i][0]);
	}
}

static BOOL sameRect(CGRect a, CGRect b)
{
	return fabs(a.origin.x - b.origin.x) < 1e-6 && fabs(a.origin.y - b.origin.y) < 1e-6 && fabs(a.size.width - b.size.width) < 1e-6 && fabs(a.size.height - b.size.height) < 1e-6;
}

static BOOL samePoint(CGPoint a, CGPoint b)
{
	return fabs(a.x - b.x) < 1e-6 && fabs(a.y - b.y) < 1e-6;
}

static BOOL sameSize(CGSize a, CGSize b)
{
	return fabs(a.width - b.width) < 1e-6 && fabs(a.height - b.height) < 1e-6;
}

static void testObjects(void)
{
	NSString *text = @"12345";
	Protocol *right = @protocol(NSCopying), *also = @protocol(NSSecureCoding), *wrong = @protocol(NSLocking);
	expect(CALL(id, BUDynamicCast, Class, id)([NSString class], text) == text && !CALL(id, BUDynamicCast, Class, id)([NSArray class], text) && !CALL(id, BUDynamicCast, Class, id)([NSString class], nil), "cast to a class");
	expect(CALL(id, BUProtocolCast, Protocol *, id)(right, text) == text && !CALL(id, BUProtocolCast, Protocol *, id)(wrong, text), "cast to a protocol");
	id (*both)(id, Class, NSUInteger, ...) = CALL(id, BUClassAndProtocolCast, id, Class, NSUInteger, ...);
	expect(both(text, [NSString class], 1, right) == text && both(text, [NSString class], 2, right, also) == text, "cast to a class and protocols");
	expect(!both(text, [NSArray class], 1, right) && !both(text, [NSString class], 1, wrong) && !both(text, [NSString class], 2, right, wrong), "wrong cast to a class and protocols");

	long long (*number)(id) = CALL(long long, BUStoreIdFromObject, id);
	expect(number(@12345) == 12345 && number(text) == 12345 && number(@" 12 ") == 12 && number(@"12abc") == 12 && number(@"1.5") == 1 && number(@1.9) == 1 && number(@"-5") == -5 && number(@9999999999LL) == 9999999999LL, "store id");
	expect(!number(nil) && !number(@"abc") && !number(@"") && !number([NSNull null]) && number(@"99999999999999999999") == -1, "store id of other objects");
	NSString *(*string)(id) = CALL(NSString *, BUStoreIdStringFromObject, id);
	expect(string(text) == text && [string(@12345) isEqualToString:text] && [string(@1.5) isEqualToString:@"1.5"] && !string([NSNull null]) && !string(nil), "store id as a text");
	expect(!CALL(BOOL, BUIsRunningTests, void)() && [CALL(NSArray *, BUOnboardingAllBundleIDs, void)() count] == 1, "other functions");
#ifdef DARLING
	expect(CALL(BOOL, BUIsGDPRAcknowledgementNeededForBooks, void)(), "acknowledgement still needed");
#endif
}

static void testGeometry(void)
{
	const CGPoint a = { 1.3, -2.6 }, b = { 10.5, 20.25 };
	expect(samePoint(CALL(CGPoint, CGPointAdd, CGPoint, CGPoint)(a, b), CGPointMake(11.8, 17.65)) && samePoint(CALL(CGPoint, CGPointSubtract, CGPoint, CGPoint)(a, b), CGPointMake(-9.2, -22.85))
		&& samePoint(CALL(CGPoint, CGPointMultiply, CGPoint, CGFloat)(a, 3), CGPointMake(3.9, -7.8)), "points");
	CGPoint (*roundPoint)(CGPoint, CGFloat) = CALL(CGPoint, CGPointRoundForScale, CGPoint, CGFloat);
	expect(samePoint(roundPoint(a, 2), CGPointMake(1.5, -2.5)) && samePoint(roundPoint(b, 0), CGPointMake(11, 20)) && samePoint(roundPoint(CGPointMake(-2.5, 2.5), 1), CGPointMake(-3, 3)), "rounded point");
	const CGRect small = { { -3.3, 4.4 }, { 10.3, 7.7 } }, wide = { { 0, 0 }, { 100, 50 } }, tall = { { 10, 20 }, { 33, 77 } }, empty = CGRectZero;
	expect(sameRect(CALL(CGRect, CGRectRoundedForScale, CGRect, CGFloat)(small, 2), CGRectMake(-3.5, 4.5, 10.5, 7.5)), "rounded rect");
	expect(sameSize(CALL(CGSize, CGSizeCeilForScale, CGSize, CGFloat)(small.size, 2), CGSizeMake(10.5, 8)) && sameSize(CALL(CGSize, CGSizeCeilForScale, CGSize, CGFloat)(small.size, 0), CGSizeMake(11, 8)), "size rounded up");
	expect(sameSize(CALL(CGSize, CGSizeScale, CGSize, CGFloat)(wide.size, 3), CGSizeMake(300, 150)) && sameSize(CALL(CGSize, CGSizeScaledToFillInSize, CGSize, CGSize)(wide.size, CGSizeMake(30, 90)), CGSizeMake(180, 90)), "scaled size");
	expect(CALL(CGFloat, CGSizeScaleThatFitsInCGSize, CGSize, CGSize)(wide.size, CGSizeMake(400, 300)) == 4 && CALL(CGFloat, CGSizeScaleThatFillsInCGSize, CGSize, CGSize)(wide.size, CGSizeMake(400, 300)) == 6
		&& CALL(CGFloat, CGSizeScaleThatFitsInCGSize, CGSize, CGSize)(CGSizeZero, wide.size) == 0 && CALL(CGFloat, CGSizeScaleThatFillsInCGSize, CGSize, CGSize)(CGSizeZero, wide.size) == 0
		&& CALL(CGFloat, CGSizeScaleThatFitsInCGSize, CGSize, CGSize)(CGSizeMake(0, 5), CGSizeMake(0, 10)) == 2, "scales");
	expect(sameRect(CALL(CGRect, CGRectMakeWithOriginSize, CGPoint, CGSize)(b, wide.size), CGRectMake(10.5, 20.25, 100, 50)) && sameRect(CALL(CGRect, CGRectMakeWithSize, CGSize)(wide.size), wide)
		&& sameRect(CALL(CGRect, CGRectMakeWithCenterAndSize, CGPoint, CGSize)(b, wide.size), CGRectMake(-39.5, -4.75, 100, 50)), "new rects");
	CGPoint (*center)(CGRect) = CALL(CGPoint, CGRectGetCenter, CGRect);
	expect(samePoint(center(tall), CGPointMake(27, 59)) && samePoint(center(small), CGPointMake(2, 9)) && samePoint(center(CGRectMake(-3.5, -5.5, 2, 4)), CGPointMake(-2, -3)) && samePoint(CALL(CGPoint, CGRectGetCenterNoRounding, CGRect)(tall), CGPointMake(26.5, 58.5)), "centers");
	expect(sameRect(CALL(CGRect, CGRectCenterRectInRect, CGRect, CGRect)(wide, tall), CGRectMake(-23.5, 33.5, 100, 50))
		&& sameRect(CALL(CGRect, CGRectCenterRectInRect, CGRect, CGRect)(CGRectMake(0, 0, -10, 5), tall), (CGRect){ { 21.5, 56 }, { -10, 5 } }), "centered rect");

	const struct { CGRect rect, target, outwards, exact, clipped; } fits[] = {
		{ wide, tall, { { 0, 30 }, { 33, 17 } }, { { 10, 50.25 }, { 33, 16.5 } }, { { 0, 30 }, { 33, 16 } } },
		{ wide, small, { { 0, 1 }, { 11, 6 } }, { { -3.3, 5.675 }, { 10.3, 5.15 } }, { { 0, 1 }, { 10, 5 } } },
		{ tall, wide, { { 39, 0 }, { 22, 50 } }, { { 100 / 2 - 50 * 33 / 77.0 / 2, 0 }, { 50 * 33 / 77.0, 50 } }, { { 39, 0 }, { 21, 50 } } },
		{ empty, tall, { { 16, 38 }, { 1, 1 } }, { { 26.5, 58.5 }, { 0, 0 } }, { { 16, 38 }, { 0, 0 } } },
		{ wide, empty, empty, empty, empty },
		{ { { 0, 0 }, { 0, 5 } }, tall, { { 16, 0 }, { 1, 77 } }, { { 26.5, 20 }, { 0, 77 } }, { { 16, 0 }, { 0, 77 } } },
		{ { { 0, 0 }, { -10, 5 } }, tall, { { 0, 30 }, { 33, 17 } }, { { 10, 50.25 }, { 33, -16.5 } }, { { 0, 30 }, { 33, 16 } } },
		{ { { 0, 0 }, { -10, -5 } }, tall, { { 0, 0 }, { 154, 77 } }, { { -50.5, 20 }, { 154, 77 } }, { { 0, 0 }, { 154, 77 } } },
		{ { { 0, 0 }, { 10, -5 } }, tall, { { -61, 0 }, { 155, 77 } }, { { -50.5, 20 }, { -154, 77 } }, { { -61, 0 }, { 154, 77 } } },
	};
	for (int i = 0; i < (int)(sizeof(fits) / sizeof(fits[0])); i++) {
		char what[64];
		snprintf(what, sizeof(what), "fitted rect %d", i);
		expect(sameRect(CALL(CGRect, CGRectFitRectInRect, CGRect, CGRect)(fits[i].rect, fits[i].target), fits[i].outwards)
			&& sameRect(CALL(CGRect, CGRectFitRectInRectAbsoluteNoRounding, CGRect, CGRect)(fits[i].rect, fits[i].target), fits[i].exact)
			&& sameRect(CALL(CGRect, CGRectFitRectInRectClip, CGRect, CGRect)(fits[i].rect, fits[i].target), fits[i].clipped), what);
	}
}

int main(void)
{
	@autoreleasepool {
		for (int i = 0; i < frameworkCount; i++) {
			char path[1024];
			snprintf(path, sizeof(path), ROOT "%s", frameworks[i][0]);
			handles[i] = dlopen(path, RTLD_NOW);
			if (!handles[i]) {
				printf("FAIL: %s\nFAILED\n", dlerror());
				return 1;
			}
			testNames(i);
		}
		// The functions are only called if all names are there.
		if (!failures) testTexts();
		if (!failures) testObjects();
		if (!failures) testGeometry();
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
