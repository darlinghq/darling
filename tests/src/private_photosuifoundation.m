// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names and functions of the private framework PhotosUIFoundation that Photos imports, with the results of macOS 26.7.3.
// Build on a Mac: clang -fno-objc-arc private_photosuifoundation.m -framework AppKit

#import <AppKit/AppKit.h>
#include <dlfcn.h>
#include <math.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

#ifndef ROOT
#define ROOT ""
#endif

// A framework, its classes with their superclasses, and its other names
static const char *const frameworks[][3] = {
	{ "/System/Library/PrivateFrameworks/PhotosUIFoundation.framework/PhotosUIFoundation",
		"PXActionManager:NSObject PXAlert:NSObject PXArrayChangeDetails:NSObject "
		"PXAssetCollectionReference:PXSectionedObjectReference PXAssetReference:PXSectionedObjectReference "
		"PXAssetsDataSource:PXSectionedDataSource PXBadgeHelper:NSObject PXBrowserSelectionSnapshot:NSObject "
		"PXBrowserVisibleContentSnapshot:NSObject PXCollectionsBrowserSelectionSnapshot:NSObject "
		"PXDeferrableDataSourceManager:PXSectionedDataSourceManager PXDisplayAssetCountsByPlaybackStyle:NSObject "
		"PXDisplayRect:NSObject PXImageRequestOptions:NSObject PXIndexPathSet:NSObject PXInfoUpdater:NSObject "
		"PXLoadingStatusManager:NSObject PXMemoriesTitleHelper:NSObject PXMenuSeparator:NSObject "
		"PXMutableIndexPathSet:PXIndexPathSet PXNSScrollViewController:PXScrollViewController "
		"PXObservable:NSObject PXPreloadScheduler:NSObject PXRegionOfInterest:PXDisplayRect "
		"PXReusableObjectPool:NSObject PXScrollViewController:NSObject PXSectionedDataSource:NSObject "
		"PXSectionedDataSourceChangeDetails:NSObject PXSectionedDataSourceManager:PXObservable "
		"PXSectionedObjectReference:NSObject PXSectionedSelectionManager:PXObservable PXSelectionSnapshot:NSObject "
		"PXSheetPresenter:NSObject PXStandaloneWindowController:NSWindowController PXStatusController:NSObject "
		"PXStatusViewModel:PXObservable PXTwoTuple:NSObject PXUpdater:NSObject PXUserDefaults:NSObject "
		"PXWindowPresenter:NSWindowController ",
		"PXActionParameterKeyContent PXActionTypeAddContent PXActionTypeEdit PXActionTypeHelp PXActionTypeNew "
		"PXAssetActionErrorDomain PXAssetCollectionActionTypeCreateMemory PXUserDefaultsIncludeSharedWithYou "
		"NSIndexPathsFromPXIndexPathSet PXAssertGetLog PXAssetActionNoAdjustmentToCopyErrorForAsset "
		"PXAssetActionNoAdjustmentToPasteErrorForAssets PXClamp PXDataSourceIdentifierNull "
		"PXDebugDescriptionFromSystemAuthenticationType PXDegreesToRadians px_dispatch_on_main_queue "
		"px_dispatch_on_main_queue_sync px_dispatch_on_main_queue_when_idle_after_delay px_dispatch_queue_wait "
		"PXDisplayAssetFetchResultFromArray PXDisplayAssetFetchResultSubfetchResultWithRange PXEdgeInsetsAdd "
		"PXEdgeInsetsByFlippingVertically PXEdgeInsetsInsetRect PXEdgeInsetsMake PXEdgeInsetsTouch "
		"PXEdgeInsetsZero PXExists PXFilter PXFind PXFlatMap PXFloatApproximatelyEqualToFloat "
		"PXFloatEqualToFloatWithTolerance PXFloatGreaterThanFloat PXFontWithTextStyleSymbolicTraits "
		"PXIndexPathFromSimpleIndexPath PXIterateAsynchronously PXLocalizedStringWithValidatedFormat "
		"PXLocalizedVideoDuration PXMap PXMediaTypeForAssets PXMonospacedNumberFontWithSize "
		"PXMonospacedNumberFontWithSizeAndWeight PXPointAdd PXPointFloorToPixel PXPointIsNull "
		"PXPresentationEnvironmentForSender PXRadiansToDegrees PXRectClampPoint PXRectDenormalize "
		"PXRectFlippedVertically PXRectGetCenter PXRectNormalize PXRectRoundToPixel PXRectSafeInset PXRectUnit "
		"PXRectWithAspectRatioFillingRect PXRectWithAspectRatioFittingRect PXRectWithCenterAndSize "
		"PXRectWithOriginAndSize PXSimpleIndexPathCompare PXSimpleIndexPathFromIndexPath PXSimpleIndexPathNull "
		"PXSizeApproximatelyEqualToSize PXSizeCeilingToPixel PXSizeGetArea PXSizeGetAspectRatio PXSizeIsEmpty "
		"PXSizeLargerThanSize PXSizeNull PXSizeScale PXSizeWithAspectRatioFillingSize "
		"PXSizeWithAspectRatioFittingSize PXSolariumEnabled PXStringWithValidatedFormat PXTileGeometryNull "
		"PXTilingCoordinateSpaceIdentifierNull PXViewSpecContextForMemoryTile PXViewSpecOptionsWithTitleFontName "
		"OBJC_METACLASS_$_PXObservable OBJC_METACLASS_$_PXSectionedDataSource "
		"OBJC_METACLASS_$_PXSectionedDataSourceManager " },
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
		{ "PXActionParameterKeyContent", "PXActionParameterKeyContent" },
		{ "PXActionTypeAddContent", "PXActionTypeAddContent" },
		{ "PXActionTypeEdit", "PXActionTypeEdit" },
		{ "PXActionTypeHelp", "PXActionTypeHelp" },
		{ "PXActionTypeNew", "PXActionTypeNew" },
		{ "PXAssetActionErrorDomain", "PXAssetActionErrorDomain" },
		{ "PXAssetCollectionActionTypeCreateMemory", "PXAssetCollectionActionTypeCreateMemory" },
		{ "PXUserDefaultsIncludeSharedWithYou", "IncludeSharedWithYou" },
	};
	for (int i = 0; i < (int)(sizeof(texts) / sizeof(texts[0])); i++) {
		NSString **text = find(texts[i][0]);
		expect([*text isEqualToString:[NSString stringWithUTF8String:texts[i][1]]], texts[i][0]);
	}
}

static BOOL near(const CGFloat *result, const CGFloat *wanted, int count)
{
	for (int i = 0; i < count; i++) {
		CGFloat a = result[i], b = wanted[i];
		if (a != b && !(isnan(a) && isnan(b)) && !(fabs(a - b) <= 1e-9 * fmax(1, fabs(b)))) return NO;
	}
	return YES;
}
#define NUMBERS(kind, count, name, type, arguments, ...) \
	do { \
		kind result = ((kind (*)type)find(#name))arguments; \
		expect(near((CGFloat *)&result, (CGFloat[]){ __VA_ARGS__ }, count), #name #arguments); \
	} while (0)
#define RECT(name, type, arguments, ...) NUMBERS(CGRect, 4, name, type, arguments, __VA_ARGS__)
#define INSETS(name, type, arguments, ...) NUMBERS(Insets, 4, name, type, arguments, __VA_ARGS__)
#define POINT(name, type, arguments, ...) NUMBERS(CGPoint, 2, name, type, arguments, __VA_ARGS__)
#define SIZE(name, type, arguments, ...) NUMBERS(CGSize, 2, name, type, arguments, __VA_ARGS__)
#define NUMBER(name, type, arguments, wanted) NUMBERS(CGFloat, 1, name, type, arguments, wanted)
#define TRUTH(name, type, arguments, wanted) expect(((BOOL (*)type)find(#name))arguments == wanted, #name #arguments)
#define P CGPointMake
#define S CGSizeMake
typedef struct {
	CGFloat top, left, bottom, right;
} Insets;

static const CGRect start = { { 10, 20 }, { 100, 200 } }, part = { { 30, 60 }, { 50, 40 } };
static const Insets some = { 1, 2, 3, 4 }, more = { 10, 20, 30, 40 };

static void testNumbers(void)
{
	NUMBER(PXClamp, (CGFloat, CGFloat, CGFloat), (1, 5, 3), 3);
	NUMBER(PXClamp, (CGFloat, CGFloat, CGFloat), (1, -5, 3), 1);
	NUMBER(PXClamp, (CGFloat, CGFloat, CGFloat), (1, 2, 3), 2);
	NUMBER(PXClamp, (CGFloat, CGFloat, CGFloat), (5, 1, 3), 5);
	NUMBER(PXClamp, (CGFloat, CGFloat, CGFloat), (0, 3, 1), 1);
	NUMBER(PXClamp, (CGFloat, CGFloat, CGFloat), (NAN, 1, 3), NAN);
	NUMBER(PXDegreesToRadians, (CGFloat), (-450), -2.5 * M_PI);
	NUMBER(PXRadiansToDegrees, (CGFloat), (M_PI / 2), 90);
	static const CGFloat tolerances[][3] = { { 1, 2, 1 }, { 1, 2, 1.5 }, { 2, 1, 1 }, { 1, 1, 0 }, { 1, 2, 0.5 }, { 1, 2, -1 } };
	for (int i = 0; i < 6; i++) TRUTH(PXFloatEqualToFloatWithTolerance, (CGFloat, CGFloat, CGFloat), (tolerances[i][0], tolerances[i][1], tolerances[i][2]), i < 4);
	TRUTH(PXFloatApproximatelyEqualToFloat, (CGFloat, CGFloat), (0, 9.99999e-6), YES);
	TRUTH(PXFloatApproximatelyEqualToFloat, (CGFloat, CGFloat), (0, -9.99999e-6), YES);
	TRUTH(PXFloatApproximatelyEqualToFloat, (CGFloat, CGFloat), (0, 1e-5), NO);
	TRUTH(PXFloatGreaterThanFloat, (CGFloat, CGFloat), (1.1921e-7, 0), YES);
	TRUTH(PXFloatGreaterThanFloat, (CGFloat, CGFloat), (1.1920e-7, 0), NO);
	TRUTH(PXFloatGreaterThanFloat, (CGFloat, CGFloat), (1, 2), NO);
	POINT(PXPointAdd, (CGPoint, CGPoint), (P(1, 2), P(10, 20)), 11, 22);
	POINT(PXPointFloorToPixel, (CGPoint, CGFloat), (P(1.3, -1.3), 2), 1, -1.5);
	POINT(PXPointFloorToPixel, (CGPoint, CGFloat), (P(1.7, 2.9), 0), NAN, NAN);
	static const CGFloat nulls[][2] = { { INFINITY, INFINITY }, { 0, 0 }, { INFINITY, 0 }, { 0, INFINITY }, { -INFINITY, -INFINITY }, { NAN, NAN } };
	for (int i = 0; i < 6; i++) TRUTH(PXPointIsNull, (CGPoint), (P(nulls[i][0], nulls[i][1])), i == 0);
	expect(near(find("PXSizeNull"), nulls[0], 2), "PXSizeNull");
	expect(*(NSInteger *)find("PXDataSourceIdentifierNull") == 0 && *(NSInteger *)find("PXTilingCoordinateSpaceIdentifierNull") == 0, "identifiers");
}

static void testSizes(void)
{
	static const CGFloat sizes[][5] = { { 3, 4, 12, 0.75, NO }, { -3, 4, -12, 0.75, NO }, { 0, 4, 0, 1, YES }, { 3, 0, 0, 1, YES }, { 0, 0, 0, 1, YES }, { -3, -4, 12, 0.75, NO } };
	for (int i = 0; i < 6; i++) {
		CGSize size = S(sizes[i][0], sizes[i][1]);
		NUMBER(PXSizeGetArea, (CGSize), (size), sizes[i][2]);
		NUMBER(PXSizeGetAspectRatio, (CGSize), (size), sizes[i][3]);
		TRUTH(PXSizeIsEmpty, (CGSize), (size), sizes[i][4]);
	}
	static const CGFloat larger[][5] = { { 3, 4, 2, 3, YES }, { 3, 4, 10, 2, YES }, { 10, 2, 3, 4, YES }, { 3, 4, 2, 6, YES }, { 3, 4, 3, 3, YES }, { 3, 4, 3, 4, NO }, { 2, 3, 3, 4, NO }, { -3, -4, 1, 1, NO } };
	for (int i = 0; i < 8; i++) TRUTH(PXSizeLargerThanSize, (CGSize, CGSize), (S(larger[i][0], larger[i][1]), S(larger[i][2], larger[i][3])), larger[i][4]);
	TRUTH(PXSizeApproximatelyEqualToSize, (CGSize, CGSize), (S(3, 4), S(3, 4.000001)), YES);
	TRUTH(PXSizeApproximatelyEqualToSize, (CGSize, CGSize), (S(3, 4), S(3, 4.0001)), NO);
	TRUTH(PXSizeApproximatelyEqualToSize, (CGSize, CGSize), (S(3, 4), S(3.0001, 4)), NO);
	SIZE(PXSizeCeilingToPixel, (CGSize, CGFloat), (S(1.3, -1.3), 2), 1.5, -1);
	SIZE(PXSizeScale, (CGSize, CGFloat), (S(3, 4), 2.5), 7.5, 10);
	static const CGFloat ratios[][5] = { { 1, 200, 200, 100, 100 }, { 2, 400, 200, 100, 50 }, { 0.25, 100, 400, 50, 200 }, { 0, 100, INFINITY, 0, 200 }, { -1, 100, -100, -200, 200 } };
	for (int i = 0; i < 5; i++) {
		const CGFloat *r = ratios[i];
		SIZE(PXSizeWithAspectRatioFillingSize, (CGFloat, CGSize), (r[0], start.size), r[1], r[2]);
		SIZE(PXSizeWithAspectRatioFittingSize, (CGFloat, CGSize), (r[0], start.size), r[3], r[4]);
		RECT(PXRectWithAspectRatioFillingRect, (CGFloat, CGRect), (r[0], start), 60 - r[1] / 2, 120 - r[2] / 2, r[1], r[2]);
		RECT(PXRectWithAspectRatioFittingRect, (CGFloat, CGRect), (r[0], start), 60 - r[3] / 2, 120 - r[4] / 2, r[3], r[4]);
	}
	SIZE(PXSizeWithAspectRatioFillingSize, (CGFloat, CGSize), (2, S(0, 5)), 0, 0);
	SIZE(PXSizeWithAspectRatioFittingSize, (CGFloat, CGSize), (2, S(5, 0)), 0, 0);
	SIZE(PXSizeWithAspectRatioFillingSize, (CGFloat, CGSize), (1, S(-100, 200)), 200, 200);
	SIZE(PXSizeWithAspectRatioFittingSize, (CGFloat, CGSize), (1, S(-100, 200)), -100, -100);
}

static void testRectangles(void)
{
	RECT(PXRectWithOriginAndSize, (CGPoint, CGSize), (P(50, 60), S(10, 20)), 50, 60, 10, 20);
	RECT(PXRectWithCenterAndSize, (CGPoint, CGSize), (P(50, 60), S(10, 20)), 45, 50, 10, 20);
	POINT(PXRectGetCenter, (CGRect), (start), 60, 120);
	POINT(PXRectGetCenter, (CGRect), (CGRectMake(10, 20, -100, 200)), -40, 120);
	POINT(PXRectClampPoint, (CGRect, CGPoint), (start, P(0, 0)), 10, 20);
	POINT(PXRectClampPoint, (CGRect, CGPoint), (start, P(50, 900)), 50, 220);
	POINT(PXRectClampPoint, (CGRect, CGPoint), (CGRectMake(10, 20, -5, -5), P(7, 30)), 10, 20);
	POINT(PXRectClampPoint, (CGRect, CGPoint), (CGRectNull, P(7, 30)), INFINITY, INFINITY);
	RECT(PXRectDenormalize, (CGRect, CGRect), (CGRectMake(0.1, 0.2, 0.5, 0.25), start), 20, 60, 50, 50);
	RECT(PXRectNormalize, (CGRect, CGRect), (part, start), 0.2, 0.2, 0.5, 0.2);
	RECT(PXRectNormalize, (CGRect, CGRect), (part, CGRectMake(10, 20, 0, 200)), 20, 0.2, 0, 0.2);
	RECT(PXRectNormalize, (CGRect, CGRect), (part, CGRectMake(10, 20, 100, 0)), 0.2, 40, 0.5, 0);
	RECT(PXRectNormalize, (CGRect, CGRect), (part, CGRectMake(10, 20, -100, 200)), -0.2, 0.2, -0.5, 0.2);
	RECT(PXRectFlippedVertically, (CGRect, CGRect), (start, CGRectMake(5, 7, 1000, 900)), 10, 687, 100, 200);
	RECT(PXRectFlippedVertically, (CGRect, CGRect), (CGRectMake(10, 20, 100, -30), CGRectMake(5, 7, 1000, 900)), 10, 917, 100, -30);
	RECT(PXRectRoundToPixel, (CGRect, CGFloat), (CGRectMake(1.3, 1.3, 2.4, 2.3), 2), 1.5, 1.5, 2, 2);
	RECT(PXRectRoundToPixel, (CGRect, CGFloat), (CGRectMake(1.6, 0.4, 2.2, 2.2), 1), 2, 0, 2, 3);
	RECT(PXRectRoundToPixel, (CGRect, CGFloat), (CGRectMake(-0.5, -1.5, 1, 1), 1), -1, -2, 2, 1);
	RECT(PXRectSafeInset, (CGRect, CGFloat), (start, 5), 15, 25, 90, 190);
	RECT(PXRectSafeInset, (CGRect, CGFloat), (start, 60), 60, 70, 0, 100);
	RECT(PXRectSafeInset, (CGRect, CGFloat), (start, -5), 5, 15, 110, 210);
	RECT(PXRectSafeInset, (CGRect, CGFloat), (CGRectMake(0, 0, -10, 20), 3), -15, -5, 20, 30);
	RECT(PXRectSafeInset, (CGRect, CGFloat), (CGRectNull, 3), INFINITY, INFINITY, 0, 0);
	INSETS(PXEdgeInsetsMake, (CGFloat, CGFloat, CGFloat, CGFloat), (1, 2, 3, 4), 1, 2, 3, 4);
	INSETS(PXEdgeInsetsByFlippingVertically, (Insets), (some), 3, 2, 1, 4);
	for (NSUInteger i = 0; i <= 16; i++) INSETS(PXEdgeInsetsAdd, (Insets, Insets, NSUInteger), (some, more, i), i & 1 ? 11 : 1, i & 2 ? 22 : 2, i & 4 ? 33 : 3, i & 8 ? 44 : 4);
	RECT(PXEdgeInsetsInsetRect, (CGRect, Insets), (start, some), 12, 21, 94, 196);
	RECT(PXEdgeInsetsInsetRect, (CGRect, Insets), (CGRectMake(10, 20, 5, 5), more), 30, 30, -55, -35);
}

@interface TestAsset : NSObject {
@public
	NSInteger type;
}
@end
@implementation TestAsset
- (NSInteger)mediaType
{
	return type;
}
@end

static NSArray *assets(NSInteger a, NSInteger b)
{
	TestAsset *first = [[TestAsset new] autorelease], *second = [[TestAsset new] autorelease];
	first->type = a;
	second->type = b;
	return [NSArray arrayWithObjects:first, second, nil];
}

static void testCollections(void)
{
	NSArray *(*map)(id, id) = find("PXMap"), *(*flatMap)(id, id) = find("PXFlatMap"), *(*filter)(id, id) = find("PXFilter");
	id (*findOne)(id, id) = find("PXFind");
	BOOL (*exists)(id, id) = find("PXExists");
	NSArray *numbers = [NSArray arrayWithObjects:@1, @2, @3, nil], *none = [NSArray array];
	BOOL (^aboveOne)(id) = ^BOOL(id each) { return [each intValue] > 1; };
	BOOL (^never)(id) = ^BOOL(id each) { return NO; };
	id (^timesTen)(id) = ^id(id each) { return [each intValue] == 2 ? nil : [NSNumber numberWithInt:[each intValue] * 10]; };
	id (^twice)(id) = ^id(id each) { return [each intValue] == 2 ? nil : [NSArray arrayWithObjects:each, each, nil]; };
	expect([map(numbers, timesTen) isEqual:(@[@10, @30])] && [map(none, timesTen) isEqual:none] && !map(nil, timesTen), "PXMap");
	expect([flatMap(numbers, twice) isEqual:(@[@1, @1, @3, @3])] && !flatMap(nil, twice), "PXFlatMap");
	expect([filter(numbers, aboveOne) isEqual:(@[@2, @3])] && !filter(nil, aboveOne), "PXFilter");
	expect([filter([NSSet setWithArray:numbers], aboveOne) isKindOfClass:[NSArray class]], "PXFilter with a set");
	expect([findOne(numbers, aboveOne) isEqual:@2] && !findOne(numbers, never) && !findOne(nil, aboveOne), "PXFind");
	expect(exists(numbers, aboveOne) && !exists(numbers, never) && !exists(none, aboveOne) && !exists(nil, aboveOne), "PXExists");

	NSInteger (*type)(NSArray *) = find("PXMediaTypeForAssets");
	expect(type(assets(1, 1)) == 1 && type(assets(2, 2)) == 2 && type(assets(1, 2)) == 0 && type(none) == 0, "PXMediaTypeForAssets");
	id (*result)(NSArray *) = find("PXDisplayAssetFetchResultFromArray"), (*rest)(id, NSRange) = find("PXDisplayAssetFetchResultSubfetchResultWithRange");
	id fetched = result(numbers);
	expect([fetched count] == 3 && [[fetched objectAtIndex:1] isEqual:@2] && [result(nil) count] == 0, "PXDisplayAssetFetchResultFromArray");
	expect([rest(fetched, NSMakeRange(1, 2)) count] == 2 && [[rest(fetched, NSMakeRange(1, 2)) objectAtIndex:0] isEqual:@2], "PXDisplayAssetFetchResultSubfetchResultWithRange");
	NSError *copy = ((NSError * (*)(id))find("PXAssetActionNoAdjustmentToCopyErrorForAsset"))([assets(1, 1) lastObject]);
	NSError *paste = ((NSError * (*)(id))find("PXAssetActionNoAdjustmentToPasteErrorForAssets"))(assets(1, 1));
	expect([[copy domain] isEqual:@"PXAssetActionErrorDomain"] && [copy code] == 0 && [[copy userInfo] objectForKey:@"NSDebugDescription"], "error for copying");
	expect([[paste domain] isEqual:@"PXAssetActionErrorDomain"] && [paste code] == 1, "error for pasting");
}

typedef struct {
	NSInteger source, section, item, subitem;
} Path;

static void testPaths(void)
{
	NSComparisonResult (*compare)(Path, Path) = find("PXSimpleIndexPathCompare");
	NSIndexPath *(*make)(Path) = find("PXIndexPathFromSimpleIndexPath");
	Path (*simple)(NSInteger, NSIndexPath *) = find("PXSimpleIndexPathFromIndexPath");
	static const Path order[] = { { 0, 9, 9, 9 }, { 1, 2, 3, 3 }, { 1, 2, 3, 4 }, { 1, 2, 3, 5 }, { 1, 2, 4, 0 }, { 1, 3, 0, 0 }, { 2, 0, 0, 0 } };
	for (int i = 0; i < 7; i++) {
		for (int j = 0; j < 7; j++) expect(compare(order[i], order[j]) == (i > j) - (i < j), "PXSimpleIndexPathCompare");
	}
	NSUInteger indexes[] = { 5, 6, 7, 8 };
	expect([make((Path){ 7, 5, 6, NSNotFound }) isEqual:[NSIndexPath indexPathWithIndexes:indexes length:2]], "PXIndexPathFromSimpleIndexPath");
	expect([make((Path){ 7, NSNotFound, 6, NSNotFound }) length] == 2, "PXIndexPathFromSimpleIndexPath without a section");
	expect(!make((Path){ 0, 5, 6, NSNotFound }) && !make((Path){ 7, 5, 6, 0 }) && !make((Path){ 7, 5, NSNotFound, NSNotFound }), "PXIndexPathFromSimpleIndexPath, no item");
	for (int i = 0; i <= 4; i++) {
		Path path = simple(9, i ? [NSIndexPath indexPathWithIndexes:indexes length:i] : nil), wanted = { 0, NSNotFound, NSNotFound, NSNotFound };
		if (i >= 1 && i <= 3) wanted = (Path){ 9, 5, i > 1 ? 6 : NSNotFound, i > 2 ? 7 : NSNotFound };
		expect(!memcmp(&path, &wanted, sizeof(path)), "PXSimpleIndexPathFromIndexPath");
	}
#ifdef DARLING
	Path none = simple(9, nil);
	expect(!memcmp(find("PXSimpleIndexPathNull"), &none, sizeof(none)), "PXSimpleIndexPathNull");
	expect([((NSString * (*)(double, id))find("PXLocalizedVideoDuration"))(1e19, nil) isEqual:@"0:00"], "a duration that is too long");
#endif
	expect([((id (*)(id))find("NSIndexPathsFromPXIndexPathSet"))(nil) isEqual:[NSArray array]], "NSIndexPathsFromPXIndexPathSet");
}

static CGFloat width(NSString *text, NSFont *font)
{
	return [text sizeWithAttributes:[NSDictionary dictionaryWithObject:font forKey:NSFontAttributeName]].width;
}

static void testTextsAndFonts(void)
{
	static const struct {
		double seconds;
		const char *text;
	} durations[] = { { 0, "0:00" }, { 0.4, "0:00" }, { 0.5, "0:01" }, { 2.5, "0:03" }, { 59.6, "1:00" }, { 65, "1:05" }, { 600, "10:00" }, { 3725, "1:02:05" }, { 360000, "100:00:00" }, { -5, "-0:05" }, { -65, "-1:05" }, { -0.4, "0:00" }, { -0.6, "-0:01" } };
	NSString *(*duration)(double, NSDateComponentsFormatter *) = find("PXLocalizedVideoDuration");
	for (int i = 0; i < 13; i++) expect([duration(durations[i].seconds, nil) isEqual:[NSString stringWithUTF8String:durations[i].text]], durations[i].text);
	NSString *(*string)(NSString *, NSString *, ...) = find("PXStringWithValidatedFormat"), *(*localized)(NSString *, NSString *, ...) = find("PXLocalizedStringWithValidatedFormat");
	expect([string(@"a %@ b %ld", @"%@ %ld", @"x", 5L) isEqual:@"a x b 5"], "a format that fits");
	expect([string(@"%2$@ %1$@", @"%@ %@", @"x", @"y") isEqual:@"y x"], "a format with positions");
	expect([string(@"a %@", @"%@ %@", @"x", @"y") isEqual:@"a x"] && [string(@"none", @"") isEqual:@"none"], "a format with fewer arguments");
	expect([string(@"%.2f", @"%f", 1.5) isEqual:@"1.50"] && [string(@"%d", @"%ld", 5L) isEqual:@"5"], "a format with other lengths");
	expect(![string(@"a %@ b", @"%ld", @"x") isEqual:@"a x b"], "a format that does not fit");
	expect([localized(@"a %@ b %ld", @"%@ %ld", @"x", 5L) isEqual:@"a x b 5"], "a localized format");
	expect([localized(@"%ld", @"%ld", 12345L) isEqual:[NSString localizedStringWithFormat:@"%ld", 12345L]], "a localized number");
	for (NSInteger i = 0; i < 6; i++) expect([((NSString * (*)(NSInteger))find("PXDebugDescriptionFromSystemAuthenticationType"))(i) length] > 0, "PXDebugDescriptionFromSystemAuthenticationType");

	NSFont *(*style)(NSInteger, uint32_t) = find("PXFontWithTextStyleSymbolicTraits");
	for (int i = 0; i < 12; i++) {
		expect([style(i + 1, 0) pointSize] > 0, "font of a text style");
		expect([style(i + 1, NSFontBoldTrait) pointSize] == [style(i + 1, 0) pointSize], "font of a bold text style");
	}
	expect(![[style(1, NSFontBoldTrait) fontName] isEqual:[style(1, 0) fontName]], "a bold text style");
	NSFont *digits = ((NSFont * (*)(CGFloat))find("PXMonospacedNumberFontWithSize"))(17);
	expect([digits pointSize] == 17 && width(@"1", digits) == width(@"8", digits), "PXMonospacedNumberFontWithSize");
	for (NSString *text in [NSArray arrayWithObjects:@"1", @"8", @"a", nil]) {
		expect(width(text, digits) == width(text, [NSFont monospacedDigitSystemFontOfSize:17 weight:NSFontWeightRegular]), "width of a font for numbers");
	}
	expect([((NSFont * (*)(CGFloat, NSInteger))find("PXMonospacedNumberFontWithSizeAndWeight"))(17, 5) pointSize] == 17, "PXMonospacedNumberFontWithSizeAndWeight");
}

static void spin(double seconds)
{
	[[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

static void testQueues(void)
{
	void (*run)(dispatch_block_t) = find("px_dispatch_on_main_queue"), (*runSync)(dispatch_block_t) = find("px_dispatch_on_main_queue_sync");
	void (*runIdle)(double, dispatch_block_t) = find("px_dispatch_on_main_queue_when_idle_after_delay"), (*wait)(dispatch_queue_t, double) = find("px_dispatch_queue_wait");
	__block int count = 0;
	run(^{ count++; });
	runSync(^{ count++; });
	expect(count == 2, "blocks for the main queue on the main thread");
	__block BOOL atOnce = YES, onMain = NO, laterOnMain = NO;
	dispatch_queue_t queue = dispatch_queue_create("test", NULL);
	dispatch_async(queue, ^{
		__block BOOL ran = NO;
		runSync(^{ ran = onMain = [NSThread isMainThread]; });
		run(^{ count++; laterOnMain = [NSThread isMainThread]; });
		atOnce = !ran;
	});
	spin(0.5);
	expect(onMain && laterOnMain && !atOnce && count == 3, "blocks for the main queue from another thread");
	double begin = [[NSProcessInfo processInfo] systemUptime];
	__block double ranAfter = 0;
	runIdle(0.3, ^{ ranAfter = [[NSProcessInfo processInfo] systemUptime] - begin; });
	expect(ranAfter == 0, "a block for later");
	spin(1.5);
	expect(ranAfter >= 0.29, "px_dispatch_on_main_queue_when_idle_after_delay");
	__block BOOL finished = NO;
	dispatch_async(queue, ^{ usleep(200000); finished = YES; });
	wait(queue, 10);
	expect(finished, "px_dispatch_queue_wait");
	dispatch_semaphore_t hold = dispatch_semaphore_create(0);
	dispatch_async(queue, ^{ dispatch_semaphore_wait(hold, DISPATCH_TIME_FOREVER); });
	wait(queue, 0.1);
	dispatch_semaphore_signal(hold);
#ifdef DARLING
	// macOS (x86_64) does not wait at all here.
	finished = NO;
	dispatch_async(queue, ^{ usleep(200000); finished = YES; });
	wait(queue, INFINITY);
	expect(finished, "px_dispatch_queue_wait without an end");
#endif

	__block BOOL ended = NO;
	((void (*)(NSInteger, id, dispatch_block_t))find("PXIterateAsynchronously"))(0, ^{}, ^{ ended = YES; });
	expect(ended, "PXIterateAsynchronously with nothing to do");
	expect(((id (*)(void))find("PXAssertGetLog"))() != nil, "PXAssertGetLog");
	expect(!((id (*)(id))find("PXPresentationEnvironmentForSender"))(nil), "PXPresentationEnvironmentForSender");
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
		if (!failures) testNumbers();
		if (!failures) testSizes();
		if (!failures) testRectangles();
		if (!failures) testCollections();
		if (!failures) testPaths();
		if (!failures) testTextsAndFonts();
		if (!failures) testQueues();
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
