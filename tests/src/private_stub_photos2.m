// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names and functions of eight private frameworks that Photos imports, with the results of macOS 26.7.3.
// Build on a Mac: clang -fno-objc-arc private_stub_photos2.m -framework AppKit

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>

#ifndef ROOT
#define ROOT ""
#endif

// A framework, its classes with their superclasses, and its other names
static const char *const frameworks[][3] = {
	{ "/System/Library/PrivateFrameworks/GridZero.framework/GridZero",
		"PXAssetImageContainer:NSObject PXCuratedLibraryHitTestResult:PXGHitTestResult "
		"PXGridInlinePlaybackController:NSObject PXGridInlinePlaybackRecord:NSObject "
		"PXPhotosContentController:NSObject PXPhotosGridFloatingHeaderSnapshot:NSObject "
		"PXPhotosGridSettings:NSObject PXPhotosViewConfiguration:NSObject ",
		"PXPhotosGridActionSetAllLibrariesFilter PXPhotosGridActionSetPersonalLibraryFilter "
		"PXPhotosGridActionSetSharedLibraryFilter PXPhotosGridActionToggleAspectFit "
		"PXPhotosGridActionToggleIncludeOthersInSocialGroupAssetsFilter "
		"PXPhotosGridActionToggleIncludeScreenshotsFilter PXPhotosGridActionZoomIn PXPhotosGridActionZoomOut "
		"PXCuratedLibraryZoomLevelDescription PXRegionOfInterestForAssetReference "
		"OBJC_METACLASS_$_PXGridInlinePlaybackController OBJC_METACLASS_$_PXGridInlinePlaybackRecord " },
	{ "/System/Library/PrivateFrameworks/LibraryRepair.framework/LibraryRepair",
		"LROperation:NSObject ",
		"LRErrorDomain LRRepairNeededCode " },
	{ "/System/Library/PrivateFrameworks/Mondrian.framework/Mondrian",
		"MOAssetsView:NSView MOLRUCache:NSObject MOLiveUpdateController:NSObject MOMediaItem:NSObject "
		"MOMediaSection:NSObject MOMediaView:NSView MOMediaViewCell:UXCollectionViewCell "
		"MOMediaViewDefaultCell:MOMediaViewCell MOMediaViewLayout:UXCollectionViewLayout "
		"MOMediaViewSupplementary:UXCollectionReusableView MONSOperation:NSOperation "
		"MOPhotosMomentCaptionCell:MOMediaViewDefaultCell MOPhotosScroller:NSScroller "
		"MOPhotosSupplementaryFooter:MOMediaViewSupplementary MOPhotosSupplementaryFooterInfo:NSObject "
		"MOPhotosSupplementaryHeader:MOMediaViewSupplementary ",
		"MOMediaViewCellDefaultReuseIdentifier MOMediaViewSupplementaryViewSectionFooterDefaultReuseIdentifier "
		"MOPhotosMomentsViewElementKindMainFooter MOPhotosMomentsViewElementKindMainHeader "
		"kMOMediaItemThumbnailResolutionLow kMOMediaItemThumbnailResolutionNatural "
		"kRecommendedVisibleContentPreparationWaitDelay MOAssetsViewCustomStyleCellRegistration "
		"MOAssetsViewCustomStyleDefaultCellRegistration MOAssetsViewCustomStyleFooterViewRegistration "
		"MOAssetsViewCustomStyleHeaderViewRegistration MOAssetsViewCustomStyleSupplementaryViewRegistration "
		"MOGetLog MOGridLocationZero MOGridRectGetEdge MOGridRectInvalid MOGridSizeForAspectRatio MOGridSizeUnit "
		"MOGridSlotConsumerConsumeSlots MOGridSlotConsumerCreate MOGridSlotConsumerDispose MOGridSlotConsumerReset "
		"MORectWithAspectRatioCenteredInsideRect NSStringFromMOGridSize OBJC_IVAR_$_MOMediaItem._url "
		"OBJC_METACLASS_$_MOAssetsView OBJC_METACLASS_$_MOLiveUpdateController OBJC_METACLASS_$_MOMediaItem "
		"OBJC_METACLASS_$_MOMediaSection OBJC_METACLASS_$_MOMediaView OBJC_METACLASS_$_MOMediaViewDefaultCell "
		"OBJC_METACLASS_$_MOMediaViewLayout OBJC_METACLASS_$_MOMediaViewSupplementary "
		"OBJC_METACLASS_$_MONSOperation OBJC_METACLASS_$_MOPhotosMomentCaptionCell "
		"OBJC_METACLASS_$_MOPhotosScroller OBJC_METACLASS_$_MOPhotosSupplementaryFooter "
		"OBJC_METACLASS_$_MOPhotosSupplementaryHeader " },
	{ "/System/Library/PrivateFrameworks/NeutrinoCore.framework/NeutrinoCore",
		"NUAdjustment:NSObject NUAspectFitScalePolicy:NUFitScalePolicy NUBrushStroke:NSObject "
		"NUBufferRenderRequest:NUImageRenderRequest NUColorSampler:NSObject NUColorSpace:NSObject "
		"NUCompositionUtilities:NSObject NUError:NSError NUFillScalePolicy:NSObject NUFitScalePolicy:NSObject "
		"NUGenericAdjustment:NUAdjustment NUGeometryRequest:NURenderRequest NUGlobalSettings:NSObject "
		"NUHistogramRenderRequest:NURenderRequest NUIdentifier:NSObject NUImageExportFormat:NSObject "
		"NUImageExportFormatHEIF:NUImageExportFormat NUImageExportFormatJPEG:NUImageExportFormat "
		"NUImageExportFormatPNG:NUImageExportFormat NUImageExportFormatTIFF:NUImageExportFormat "
		"NUImageFactory:NSObject NUImageHistogram:NSObject NUImagePropertiesRequest:NURenderRequest "
		"NUImageRenderRequest:NURenderRequest NUMutableBrushStroke:NUBrushStroke NUPixelCountScalePolicy:NSObject "
		"NUPriority:NSObject NURenderRequest:NSObject NURenderTransaction:NSObject NUScheduler:NSObject "
		"NUTagColorSampler:NUColorSampler NUVideoPropertiesRequest:NURenderRequest "
		"NUVideoRenderRequest:NURenderRequest NUVideoUtilities:NSObject ",
		"NUErrorDomain NUIsAppleInternal NUIsRoughlyEqual NUOrientationConcat NUOrientationFromClockwiseRotation "
		"NUOrientationTransformPoint NUOrientationTransformRect NUPixelPointFromCGPoint NUPixelPointToCGPoint "
		"NUPixelPointZero NUPixelRectFromCGRect NUPixelRectToCGRect NUPixelSizeFromCGSize NUPixelSizeIsEmpty "
		"NUPixelSizeToCGSize NUPixelSizeZero NUScaleInvert NUScaleToDouble " },
	{ "/System/Library/PrivateFrameworks/PhotoFoundation.framework/PhotoFoundation",
		"PFCoalescer:NSObject ",
		"_PFAssertContinueHandler _PFAssertFailHandler PFCount PFExists PFFilter PFFind "
		"PFLocalizedStringWithValidatedFormat PFMap PFMapIndexes PFOSVariantHasInternalUI PFRectUnit PFReduce "
		"PFStringVersionOfLinkTimeLibrary PFStringVersionOfRunTimeLibrary PFStringWithValidatedFormat PFUIGetLog " },
	{ "/System/Library/PrivateFrameworks/PhotosPlayer.framework/PhotosPlayer",
		"ISAnimatedImagePlayer:NSObject ISAnimatedImageView:NSView ISVideoPlayerNSView:NSView "
		"ISWrappedMemoriesAppleMusicPlayer:NSObject ",
		"" },
	{ "/System/Library/PrivateFrameworks/PhotosUIPrivate.framework/PhotosUIPrivate",
		"PHActionUIFactory:NSObject PHAssetView:NSView PHPasteboardItemManager:NSObject "
		"PUVFXFaceLandmarksLayer:CAShapeLayer PUVFXRetouchOverlay:NSView ",
		"PHObjectReferenceCookieType PULocalizedString PXAppIntentsAddPendingEditsRequestProviderDependency " },
	{ "/System/Library/PrivateFrameworks/Tungsten.framework/Tungsten",
		"PXGAnimator:NSObject PXGBasicAXGroup:NSAccessibilityElement PXGCGImageTextureProvider:PXGTextureProvider "
		"PXGDecorationReference:NSObject PXGDecorationTextureProvider:PXGCGImageTextureProvider "
		"PXGHitTestResult:NSObject PXGReusableAXInfo:NSAccessibilityElement PXGTextureProvider:NSObject "
		"PXGView:NSView PXGViewMouseSession:NSObject ",
		"PXGAXElementResolvedFrameInContentCoordinateSpace PXGAXGetElementForUserInfo "
		"PXGAXGetToAssetCollectionReferenceForUserInfo " },
};
enum { frameworkCount = sizeof(frameworks) / sizeof(frameworks[0]) };

typedef struct { NSInteger a, b; } Pair;
typedef struct { Pair origin, size; } PixelRect;
typedef struct { int width, height; } GridSize;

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
		{ "PXPhotosGridActionSetAllLibrariesFilter", "PXPhotosGridActionSetAllLibrariesFilter" },
		{ "PXPhotosGridActionSetPersonalLibraryFilter", "PXPhotosGridActionSetPersonalLibraryFilter" },
		{ "PXPhotosGridActionSetSharedLibraryFilter", "PXPhotosGridActionSetSharedLibraryFilter" },
		{ "PXPhotosGridActionToggleAspectFit", "PXPhotosGridActionToggleAspectFit" },
		{ "PXPhotosGridActionToggleIncludeOthersInSocialGroupAssetsFilter", "PXPhotosGridActionToggleIncludeOthersInSocialGroupAssetsFilter" },
		{ "PXPhotosGridActionToggleIncludeScreenshotsFilter", "PXPhotosGridActionToggleIncludeScreenshotsFilter" },
		{ "PXPhotosGridActionZoomIn", "PXPhotosGridActionZoomIn" },
		{ "PXPhotosGridActionZoomOut", "PXPhotosGridActionZoomOut" },
		{ "MOMediaViewCellDefaultReuseIdentifier", "MOMediaViewCellDefaultReuseIdentifier" },
		{ "MOMediaViewSupplementaryViewSectionFooterDefaultReuseIdentifier", "MOMediaViewSupplementaryViewSectionFooterDefaultReuseIdentifier" },
		{ "MOPhotosMomentsViewElementKindMainFooter", "MOPhotosMomentsViewElementKindMainFooter" },
		{ "MOPhotosMomentsViewElementKindMainHeader", "MOPhotosMomentsViewElementKindMainHeader" },
		{ "PHObjectReferenceCookieType", "PHObjectReferenceCookieType" },
	};
	for (int i = 0; i < (int)(sizeof(texts) / sizeof(texts[0])); i++) {
		NSString **text = find(texts[i][0]);
		expect([*text isEqualToString:[NSString stringWithUTF8String:texts[i][1]]], texts[i][0]);
	}
}

static void testGeometry(void)
{
	PixelRect (*round)(CGRect, NSInteger) = find("NUPixelRectFromCGRect");
	static const struct { double x, width; NSInteger mode, first, count; } edges[] = {
		{ 1.4, 10.5, 0, 1, 11 }, { -1.5, 3, 0, -2, 4 }, { 1.4, 10.5, 1, 2, 9 }, { 1.2, 0, 1, 2, 0 }, { 1.5, 3, 2, 2, 2 },
		{ 2.5, 3.4, 2, 2, 4 }, { -0.4, 3, 3, 0, 2 }, { 1.4, 10.5, 4, 2, 10 }, { 0.6, 4.5, 4, 0, 6 }, { 0.25, 4.5, 4, 0, 4 },
		{ 0.5, 3.6, 4, 0, 4 }, { 1.2, 0, 4, 1, 0 },
	};
	for (int i = 0; i < (int)(sizeof(edges) / sizeof(edges[0])); i++) {
		PixelRect wide = round(CGRectMake(edges[i].x, 0, edges[i].width, 8), edges[i].mode);
		PixelRect high = round(CGRectMake(0, edges[i].x, 8, edges[i].width), edges[i].mode);
		expect(wide.origin.a == edges[i].first && wide.size.a == edges[i].count, "NUPixelRectFromCGRect, width");
		expect(high.origin.b == edges[i].first && high.size.b == edges[i].count, "NUPixelRectFromCGRect, height");
	}
	PixelRect none = round(CGRectNull, 0);
	expect(none.origin.a == NSIntegerMin && none.size.a == 0, "NUPixelRectFromCGRect(CGRectNull)");

	Pair (*point)(CGPoint, NSInteger) = find("NUPixelPointFromCGPoint");
	Pair (*size)(CGSize, NSInteger) = find("NUPixelSizeFromCGSize");
	static const NSInteger rounded[][2] = { { 3, -2 }, { 2, -3 }, { 3, -3 }, { 2, -2 } };
	for (int mode = 0; mode < 4; mode++) {
		Pair p = point(CGPointMake(2.5, -2.5), mode), s = size(CGSizeMake(2.5, -2.5), mode);
		expect(p.a == rounded[mode][0] && p.b == rounded[mode][1], "NUPixelPointFromCGPoint");
		expect(s.a == rounded[mode][0] && s.b == rounded[mode][1], "NUPixelSizeFromCGSize");
	}
	expect(CGRectEqualToRect(((CGRect (*)(PixelRect))find("NUPixelRectToCGRect"))((PixelRect){ { 1, 2 }, { 3, 4 } }), CGRectMake(1, 2, 3, 4)), "NUPixelRectToCGRect");
	expect(CGSizeEqualToSize(((CGSize (*)(Pair))find("NUPixelSizeToCGSize"))((Pair){ 3, 4 }), CGSizeMake(3, 4)), "NUPixelSizeToCGSize");
	expect(CGPointEqualToPoint(((CGPoint (*)(Pair))find("NUPixelPointToCGPoint"))((Pair){ -3, 4 }), CGPointMake(-3, 4)), "NUPixelPointToCGPoint");
	BOOL (*empty)(Pair) = find("NUPixelSizeIsEmpty");
	expect(empty((Pair){ 0, 5 }) && empty((Pair){ 5, 0 }) && !empty((Pair){ -1, 5 }), "NUPixelSizeIsEmpty");
	expect(((double (*)(Pair))find("NUScaleToDouble"))((Pair){ 3, 4 }) == 0.75, "NUScaleToDouble");
	Pair inverse = ((Pair (*)(Pair))find("NUScaleInvert"))((Pair){ 3, 4 });
	expect(inverse.a == 4 && inverse.b == 3, "NUScaleInvert");
	BOOL (*near)(double, double, double) = find("NUIsRoughlyEqual");
	expect(near(1, 1.5, 0.5) && near(1, 1, 0) && !near(1, 1.2, 0.1), "NUIsRoughlyEqual");
}

static void testConstants(void)
{
	static const NSInteger zero[2];
	static const int none[2], one[] = { 1, 1 }, invalid[] = { -1, -1, 0, 0 };
	expect(!memcmp(find("NUPixelPointZero"), zero, sizeof(zero)) && !memcmp(find("NUPixelSizeZero"), zero, sizeof(zero)), "the zeros of NeutrinoCore");
	expect(!memcmp(find("MOGridLocationZero"), none, sizeof(none)), "MOGridLocationZero");
	expect(!memcmp(find("MOGridSizeUnit"), one, sizeof(one)), "MOGridSizeUnit");
	expect(!memcmp(find("MOGridRectInvalid"), invalid, sizeof(invalid)), "MOGridRectInvalid");
	expect(CGRectEqualToRect(*(const CGRect *)find("PFRectUnit"), CGRectMake(0, 0, 1, 1)), "PFRectUnit");
	expect(*(const NSInteger *)find("LRRepairNeededCode") == 5, "LRRepairNeededCode");
	expect(*(const NSInteger *)find("kMOMediaItemThumbnailResolutionLow") == 64, "kMOMediaItemThumbnailResolutionLow");
	expect(*(const NSInteger *)find("kMOMediaItemThumbnailResolutionNatural") == -1, "kMOMediaItemThumbnailResolutionNatural");
	expect(*(const double *)find("kRecommendedVisibleContentPreparationWaitDelay") == 0.3, "kRecommendedVisibleContentPreparationWaitDelay");
}

static void testOrientations(void)
{
	NSInteger (*concat)(NSInteger, NSInteger) = find("NUOrientationConcat");
	expect(concat(2, 6) == 7 && concat(6, 2) == 5 && concat(6, 6) == 3 && concat(6, 8) == 1 && concat(5, 8) == 4, "NUOrientationConcat");
	NSInteger (*rotation)(NSInteger) = find("NUOrientationFromClockwiseRotation");
	expect(rotation(0) == 1 && rotation(90) == 6 && rotation(180) == 3 && rotation(-90) == 8 && rotation(45) == 1, "NUOrientationFromClockwiseRotation");
	CGRect (*transform)(NSInteger, CGRect, Pair) = find("NUOrientationTransformRect");
	static const double rects[8][4] = { { 1, 2, 3, 4 }, { 6, 2, 3, 4 }, { 6, 14, 3, 4 }, { 1, 14, 3, 4 }, { 14, 6, 4, 3 }, { 2, 6, 4, 3 }, { 2, 1, 4, 3 }, { 14, 1, 4, 3 } };
	for (int i = 0; i < 8; i++) {
		CGRect wanted = CGRectMake(rects[i][0], rects[i][1], rects[i][2], rects[i][3]);
		expect(CGRectEqualToRect(transform(i + 1, CGRectMake(1, 2, 3, 4), (Pair){ 10, 20 }), wanted), "NUOrientationTransformRect");
	}
	CGPoint (*point)(NSInteger, CGPoint) = find("NUOrientationTransformPoint");
	expect(CGPointEqualToPoint(point(1, CGPointMake(1, 2)), CGPointMake(1, 2)), "NUOrientationTransformPoint, 1");
	expect(CGPointEqualToPoint(point(7, CGPointMake(1, 2)), CGPointMake(2, 1)), "NUOrientationTransformPoint, 7");
}

static void testCollections(void)
{
	NSArray *numbers = [NSArray arrayWithObjects:@1, @2, @3, @4, nil];
	NSArray *(*map)(id, id (^)(id)) = find("PFMap");
	NSArray *(*filter)(id, BOOL (^)(id)) = find("PFFilter");
	id (*first)(id, BOOL (^)(id)) = find("PFFind");
	BOOL (^large)(id) = ^BOOL(id number) { return [number intValue] > 2; };
	BOOL (^never)(id) = ^BOOL(id number) { return NO; };
	NSArray *odd = map(numbers, ^id(id number) { return [number intValue] % 2 ? number : nil; });
	expect([odd isEqual:([NSArray arrayWithObjects:@1, @3, nil])], "PFMap");
	expect(!map(nil, ^id(id number) { return number; }), "PFMap(nil)");
	expect([map([NSSet setWithArray:numbers], ^id(id number) { return @7; }) count] == 4, "PFMap of a set");
	expect([filter(numbers, large) isEqual:([NSArray arrayWithObjects:@3, @4, nil])] && !filter(nil, large), "PFFilter");
	expect([first(numbers, large) isEqual:@3] && !first(numbers, never), "PFFind");
	BOOL (*exists)(id, BOOL (^)(id)) = find("PFExists");
	expect(exists(numbers, large) && !exists(numbers, never) && !exists(nil, large), "PFExists");
	expect(((NSInteger (*)(id, BOOL (^)(id)))find("PFCount"))(numbers, large) == 2, "PFCount");
	id (*reduce)(id, id, id (^)(id, id)) = find("PFReduce");
	expect([reduce(numbers, @100, ^id(id number, id value) { return @([number intValue] * 2 + [value intValue]); }) isEqual:@120], "PFReduce");
	NSArray *(*mapIndexes)(id, id (^)(NSUInteger)) = find("PFMapIndexes");
	NSArray *even = mapIndexes([NSIndexSet indexSetWithIndexesInRange:NSMakeRange(2, 3)], ^id(NSUInteger index) { return index == 3 ? nil : @(index); });
	expect([even isEqual:([NSArray arrayWithObjects:@2, @4, nil])], "PFMapIndexes");
	NSString *(*format)(NSString *, NSString *, ...) = find("PFStringWithValidatedFormat");
	expect([format(@"%@ and %d", @"%@ %d", @"x", 5) isEqualToString:@"x and 5"], "PFStringWithValidatedFormat");
#ifdef DARLING
	// Our own rule for a wrong format: the arguments are not read, and the format is the result.
	for (NSString *wrong in [NSArray arrayWithObjects:@"%d", @"%'%d", @"%'%@", @"%\u0131%d", @"100%", nil])
		expect([format(wrong, @"") isEqualToString:wrong], "PFStringWithValidatedFormat, wrong format");
	expect([format(@"100%%", @"") isEqualToString:@"100%"], "PFStringWithValidatedFormat, percent sign");
#endif
}

static void testGrid(void)
{
	GridSize (*grid)(double) = find("MOGridSizeForAspectRatio");
	static const struct { double ratio; int width, height; } sizes[] = { { 0.3, 1, 3 }, { 0.5, 1, 2 }, { 0.75, 1, 1 }, { 1.5, 1, 1 }, { 2, 2, 1 }, { 3, 3, 1 } };
	for (int i = 0; i < (int)(sizeof(sizes) / sizeof(sizes[0])); i++) {
		GridSize size = grid(sizes[i].ratio);
		expect(size.width == sizes[i].width && size.height == sizes[i].height, "MOGridSizeForAspectRatio");
	}
	expect([((NSString *(*)(GridSize))find("NSStringFromMOGridSize"))((GridSize){ 3, 4 }) isEqualToString:@"3x4"], "NSStringFromMOGridSize");
	CGRect (*fit)(double, CGRect) = find("MORectWithAspectRatioCenteredInsideRect");
	expect(CGRectEqualToRect(fit(2, CGRectMake(0, 0, 100, 100)), CGRectMake(0, 25, 100, 50)), "MORectWithAspectRatioCenteredInsideRect, wide");
	expect(CGRectEqualToRect(fit(0.5, CGRectMake(10, 20, 100, 60)), CGRectMake(45, 20, 30, 60)), "MORectWithAspectRatioCenteredInsideRect, high");
	expect(((id (*)(void))find("MOGetLog"))() && ((id (*)(void))find("PFUIGetLog"))(), "the logs");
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
		// The names are only used if all names are there.
		if (!failures) testTexts();
		if (!failures) testConstants();
		if (!failures) testGeometry();
		if (!failures) testOrientations();
		if (!failures) testCollections();
		if (!failures) testGrid();
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
