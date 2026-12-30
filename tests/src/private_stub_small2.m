// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names and functions of PhotosUIEdit and fifteen small frameworks that Photos, Books, Home, App Store and other
// applications import, with the results of macOS 26. On a Mac a program can only load the frameworks of its own kind:
// clang -fno-objc-arc private_stub_small2.m -framework AppKit, or for those of Mac Catalyst
// clang -fno-objc-arc -target x86_64-apple-ios26.0-macabi -isysroot "$(xcrun --show-sdk-path)" private_stub_small2.m
// -framework Foundation -framework CoreGraphics

#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <math.h>
#include <objc/runtime.h>
#include <stdio.h>

// For frameworks of ours that were built on a Mac: ROOT is their folder, with -DDARLING -DONE_KIND
#ifndef ROOT
#define ROOT ""
#endif

// Whether it is a framework for Mac Catalyst, its path, its classes with their superclasses, and its other names
static const struct {
	int catalyst;
	const char *path, *classes, *names;
} frameworks[] = {
	{ 1, "/System/iOSSupport/System/Library/PrivateFrameworks/BookLibrary.framework/BookLibrary",
		"BLDownloadQueue:BLDownloadQueueNonUI BLDownloadQueueNonUI:NSObject ",
		"" },
	{ 1, "/System/iOSSupport/System/Library/PrivateFrameworks/DataDetectorsUI.framework/DataDetectorsUI",
		"DDRevealBridge:NSObject ",
		"kDDRVInteractionDidFinishNotification kDataDetectorsSourceRectKey " },
	{ 1, "/System/iOSSupport/System/Library/PrivateFrameworks/FMCoreUI.framework/FMCoreUI",
		"FMDistanceBadge:UILabel ",
		"" },
	{ 1, "/System/iOSSupport/System/Library/PrivateFrameworks/HelpKit.framework/HelpKit",
		"HLPHelpViewController:UIViewController ",
		"" },
	{ 1, "/System/iOSSupport/System/Library/PrivateFrameworks/HomeRecommendationEngine.framework/HomeRecommendationEngine",
		"HREActionSetRecommendation:HRERecommendation HREActionSetTemplate:HREActionTemplate "
		"HREActionTemplate:HRETemplate HREArriveHomeTemplate:HREActionSetTemplate "
		"HREAutoArriveHomeTemplate:HREPresenceTriggerTemplate HREPresenceTriggerTemplate:HRETriggerTemplate "
		"HRERecommendation:NSObject HRERecommendationEngine:NSObject HRETemplate:NSObject "
		"HRETriggerRecommendation:HRERecommendation HRETriggerTemplate:HREActionTemplate ",
		"" },
	{ 1, "/System/iOSSupport/System/Library/PrivateFrameworks/NewsAnalytics.framework/NewsAnalytics",
		"NYAssembly:NSObject ",
		"" },
	{ 0, "/System/Library/PrivateFrameworks/PhotosUIEdit.framework/PhotosUIEdit",
		"PEAdjustmentDataCache:NSObject PEAdjustmentPreset:PEEditAction PEAdjustmentPresetManager:NSObject "
		"PEAnalyticsUtility:NSObject PEAutoAdjustmentController:NSObject PECleanupSegmentAnalyzer:NSObject "
		"PECopyEditsConfiguration:NSObject PEEditAction:NSObject PEEditActionEventBuilder:NSObject "
		"PEEditSessionEventBuilder:NSObject PEGlobalSettings:NSObject PEModelDeliveryManager:NSObject "
		"PEPasteablePreset:PEAdjustmentPreset PEPlaybackRateOption:NSObject PESCAPReviewManager:NSObject "
		"PESCAPReviewPayload:NSObject PESerializationUtility:NSObject PESmartPasteablePreset:PEPasteablePreset "
		"PESpatialAudioMixMode:NSObject PESupport:NSObject PEValuesCalculator:NSObject ",
		"PEAdjustmentApertureErrorDomain PEAdjustmentApertureMediaTypeErrorKey PEAdjustmentDepthErrorDomain "
		"PEAdjustmentFilterErrorDomain PEAdjustmentFilterMediaTypeErrorKey PEAdjustmentStraightenErrorDomain "
		"PEAdjustmentStraightenMediaTypeErrorKey PEModelDeliveryErrorDomain PEAnalyticsEventEditAction "
		"PEAnalyticsEventEditSession PEAdjustmentCanApplyAdjustments PEEditActionTypeString PELocalizedString " },
	{ 0, "/System/Library/PrivateFrameworks/Portrait.framework/Portrait",
		"",
		"PTGroupIDIsValid " },
	{ 1, "/System/iOSSupport/System/Library/PrivateFrameworks/ScreenTimeUI.framework/ScreenTimeUI",
		"STLockoutViewController:UIViewController ",
		"" },
	{ 0, "/System/Library/PrivateFrameworks/StoreFoundation.framework/StoreFoundation",
		"",
		"kDefaultsInAppReviewEnabledKey " },
	{ 0, "/System/Library/PrivateFrameworks/StoreJavaScript.framework/StoreJavaScript",
		"FRJSFunction:NSObject ",
		"" },
	{ 0, "/System/Library/PrivateFrameworks/StoreUI.framework/StoreUI",
		"FRWKView:NSView ",
		"" },
	{ 1, "/System/iOSSupport/System/Library/PrivateFrameworks/TSReading.framework/TSReading",
		"",
		"TSDBitmapContextCreate " },
	{ 0, "/System/Library/PrivateFrameworks/TextToSpeech.framework/TextToSpeech",
		"TTSAXResourceManager:NSObject ",
		"" },
	{ 0, "/System/Library/PrivateFrameworks/TranslationUI.framework/TranslationUI",
		"LTUITranslationSheetController:NSWindowController ",
		"" },
	{ 0, "/System/Library/PrivateFrameworks/UIKitServices.framework/UIKitServices",
		"",
		"UISColorLuminance " },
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

static BOOL loads(int i)
{
#if defined(DARLING) && !defined(ONE_KIND)
	return YES;
#else
	return frameworks[i].catalyst == TARGET_OS_MACCATALYST;
#endif
}

// NULL if the framework is not for this kind of program.
static void *find(const char *name)
{
	for (int i = 0; i < frameworkCount; i++) {
		char wanted[128];
		snprintf(wanted, sizeof(wanted), "%s ", name);
		if (strstr(frameworks[i].names, wanted)) return handles[i] ? dlsym(handles[i], name) : NULL;
	}
	expect(NO, name);
	return NULL;
}

static NSArray *words(const char *text)
{
	return [[[NSString stringWithUTF8String:text] stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]] componentsSeparatedByString:@" "];
}

static void testNames(int i)
{
	for (NSString *each in words(frameworks[i].classes)) {
		if (![each length]) continue;
		NSArray *names = [each componentsSeparatedByString:@":"];
		// Not dlsym: some of the classes are only there as superclasses.
		Class class = NSClassFromString([names objectAtIndex:0]);
		expect(class && [NSStringFromClass(class_getSuperclass(class)) isEqualToString:[names objectAtIndex:1]], [each UTF8String]);
#ifdef DARLING
		// The classes are stubs here: a message that nobody implements gives nil. On a Mac the name can also find a class
		// of Apple that UIKit loaded.
		Class stub = dlsym(handles[i], [[@"OBJC_CLASS_$_" stringByAppendingString:[names objectAtIndex:0]] UTF8String]);
		expect(stub && ![stub performSelector:@selector(darlingTestMessage)], [each UTF8String]);
#endif
	}
	for (NSString *each in words(frameworks[i].names)) expect(![each length] || dlsym(handles[i], [each UTF8String]), [each UTF8String]);
}

static void testTexts(void)
{
	static const char *const texts[][2] = {
		{ "kDDRVInteractionDidFinishNotification", "kDDRVInteractionDidFinishNotification" },
		{ "PEAdjustmentApertureErrorDomain", "PEAdjustmentApertureErrorDomain" },
		{ "PEAdjustmentApertureMediaTypeErrorKey", "PEAdjustmentApertureMediaTypeErrorKey" },
		{ "PEAdjustmentDepthErrorDomain", "PEAdjustmentDepthErrorDomain" },
		{ "PEAdjustmentFilterErrorDomain", "PEAdjustmentFilterErrorDomain" },
		{ "PEAdjustmentFilterMediaTypeErrorKey", "PEAdjustmentFilterMediaTypeErrorKey" },
		{ "PEAdjustmentStraightenErrorDomain", "PEAdjustmentStraightenErrorDomain" },
		{ "PEAdjustmentStraightenMediaTypeErrorKey", "PEAdjustmentStraightenMediaTypeErrorKey" },
		{ "PEModelDeliveryErrorDomain", "PEModelDeliveryError" },
		{ "kDefaultsInAppReviewEnabledKey", "InAppReviewEnabled" },
	};
	for (int i = 0; i < (int)(sizeof(texts) / sizeof(texts[0])); i++) {
		NSString **text = find(texts[i][0]);
		if (text) expect([*text isEqualToString:[NSString stringWithUTF8String:texts[i][1]]], texts[i][0]);
	}
}

static void testLuminance(void)
{
	CGFloat (*luminance)(CGColorRef) = find("UISColorLuminance");
	if (!luminance) return;
	static const CGFloat colors[][5] = {
		{ 0, 0, 0, 1, 0 }, { 1, 1, 1, 1, 1 }, { 1, 0, 0, 1, 0.222495 }, { 0, 1, 0, 1, 0.716895 }, { 0, 0, 1, 1, 0.06061 },
		{ 0.5, 0.5, 0.5, 1, 0.214041 }, { 0.2, 0.4, 0.6, 1, 0.121925 }, { 1, 1, 1, 0.5, 1 }, { 1, 0, 0, 0, 0.222495 },
	};
	for (int i = 0; i < (int)(sizeof(colors) / sizeof(colors[0])); i++) {
		CGColorRef color = CGColorCreateSRGB(colors[i][0], colors[i][1], colors[i][2], colors[i][3]);
		expect(fabs(luminance(color) - colors[i][4]) < 0.001, "UISColorLuminance");
		CGColorRelease(color);
	}
	// Outside of sRGB
	const CGFloat red[] = { 1, 0, 0, 1 }, bright[] = { 1.5, 1.5, 1.5, 1 };
	CGColorSpaceRef p3 = CGColorSpaceCreateWithName(kCGColorSpaceDisplayP3), extended = CGColorSpaceCreateWithName(kCGColorSpaceExtendedSRGB);
	expect(fabs(luminance(CGColorCreate(p3, red)) - 0.241192) < 0.001, "UISColorLuminance of P3 red");
	expect(fabs(luminance(CGColorCreate(extended, bright)) - 1) < 0.001, "UISColorLuminance of more than white");
	for (int i = 0; i < 2; i++) {
		CGColorRef gray = CGColorCreateGenericGray(i, 1);
		expect(fabs(luminance(gray) - i) < 0.001, "UISColorLuminance of gray");
		CGColorRelease(gray);
	}
}

static void testBitmapContext(void)
{
	CGContextRef (*create)(uint32_t, CGSize) = find("TSDBitmapContextCreate");
	if (!create) return;
	// Bits of a component and a pixel, bytes of a row, and format, for the lowest three bits of the options
	static const unsigned formats[8][4] = {
		{ 0 }, { 8, 32, 64, 0x2006 }, { 8, 8, 32, 7 }, { 8, 32, 64, 0x2002 }, { 0 }, { 5, 16, 32, 0x11006 }, { 8, 8, 32, 7 }, { 8, 32, 64, 0x2002 },
	};
	for (unsigned options = 0; options < 16; options++) {
		const unsigned *format = formats[options & 7];
		CGContextRef context = create(options, CGSizeMake(10, 20));
#if defined(DARLING) && !defined(ONE_KIND)
		// CoreGraphics has no context with 16 bits here.
		if (format[1] == 16) {
			expect(!context, "TSDBitmapContextCreate with 16 bits");
			continue;
		}
#endif
		expect(!context == !format[0], "TSDBitmapContextCreate");
		if (!context) continue;
		expect(CGBitmapContextGetWidth(context) == 10 && CGBitmapContextGetHeight(context) == 20, "size of a bitmap context");
		expect(CGBitmapContextGetBitsPerComponent(context) == format[0], "bits of a bitmap context");
		expect(CGBitmapContextGetBytesPerRow(context) == format[2], "rows of a bitmap context");
#if !defined(DARLING) || defined(ONE_KIND)
		// Older versions of our CoreGraphics do not count the skipped bits.
		expect(CGBitmapContextGetBitsPerPixel(context) == format[1], "pixels of a bitmap context");
#endif
		expect(CGBitmapContextGetBitmapInfo(context) == format[3], "format of a bitmap context");
		CGPoint origin = CGPointApplyAffineTransform(CGPointZero, CGContextGetCTM(context)), next = CGPointApplyAffineTransform(CGPointMake(1, 1), CGContextGetCTM(context));
		expect(origin.x == 0 && origin.y == (options & 8 ? 20 : 0) && next.x == 1 && next.y == (options & 8 ? 19 : 1), "origin of a bitmap context");
		CGContextRelease(context);
	}
	// Sizes are rounded up. 16 puts the alpha last.
	static const struct { unsigned options; CGFloat width, height; size_t columns, rows; unsigned info; } others[] = {
		{ 1, 10.4, 20.6, 11, 21, 0x2006 }, { 9, 10.4, 20.6, 11, 21, 0x2006 }, { 1, 0.4, 0.4, 1, 1, 0x2006 }, { 17, 10, 20, 10, 20, 0x2006 },
		{ 19, 10, 20, 10, 20, 0x2001 }, { 35, 10, 20, 10, 20, 0x2002 }, { 1, 0, 0 }, { 1, -3, 5 },
	};
	for (int i = 0; i < (int)(sizeof(others) / sizeof(others[0])); i++) {
		CGContextRef context = create(others[i].options, CGSizeMake(others[i].width, others[i].height));
		expect(!context == !others[i].columns, "TSDBitmapContextCreate of another size");
		if (!context) continue;
		expect(CGBitmapContextGetWidth(context) == others[i].columns && CGBitmapContextGetHeight(context) == others[i].rows, "rounded size of a bitmap context");
		expect(CGBitmapContextGetBitmapInfo(context) == others[i].info, "format of a bitmap context with more options");
		expect(CGContextGetCTM(context).ty == (others[i].options & 8 ? others[i].rows : 0), "origin of a rounded bitmap context");
		CGContextRelease(context);
	}
}

static void testFunctions(void)
{
	testLuminance();
	testBitmapContext();

	BOOL (*valid)(uint32_t) = find("PTGroupIDIsValid");
	if (valid) expect(valid(0) && valid(1) && valid(UINT32_MAX), "PTGroupIDIsValid");
	NSString *(*type)(NSInteger) = find("PEEditActionTypeString");
	if (type) expect([type(100000) length] && [type(2) length], "PEEditActionTypeString");
	NSString *(*localized)(NSString *) = find("PELocalizedString");
	if (localized) expect([localized(@"org.darlinghq.unknown") isEqualToString:@"org.darlinghq.unknown"] && [localized(nil) isEqualToString:@""], "PELocalizedString");
}

int main(void)
{
	@autoreleasepool {
		for (int i = 0; i < frameworkCount; i++) {
			if (!loads(i)) continue;
			char path[1024];
			snprintf(path, sizeof(path), ROOT "%s", frameworks[i].path);
			handles[i] = dlopen(path, RTLD_NOW);
			if (!handles[i]) {
				printf("FAIL: %s\nFAILED\n", dlerror());
				return 1;
			}
			testNames(i);
		}
		// The names are only used if all names are there.
		if (!failures) testTexts();
		if (!failures) testFunctions();
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
