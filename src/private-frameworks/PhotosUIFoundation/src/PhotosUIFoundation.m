// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <AppKit/AppKit.h>
#include <float.h>
#include <math.h>
#include <os/log.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known, so they hold nothing.
DARLING_STUB_CLASS(PXActionManager)
DARLING_STUB_CLASS(PXAlert)
DARLING_STUB_CLASS(PXArrayChangeDetails)
DARLING_STUB_CLASS(PXSectionedObjectReference)
DARLING_STUB_SUBCLASS(PXAssetCollectionReference, PXSectionedObjectReference)
DARLING_STUB_SUBCLASS(PXAssetReference, PXSectionedObjectReference)
DARLING_STUB_CLASS(PXSectionedDataSource)
DARLING_STUB_SUBCLASS(PXAssetsDataSource, PXSectionedDataSource)
DARLING_STUB_CLASS(PXBadgeHelper)
DARLING_STUB_CLASS(PXBrowserSelectionSnapshot)
DARLING_STUB_CLASS(PXBrowserVisibleContentSnapshot)
DARLING_STUB_CLASS(PXCollectionsBrowserSelectionSnapshot)
DARLING_STUB_CLASS(PXObservable)
DARLING_STUB_SUBCLASS(PXSectionedDataSourceManager, PXObservable)
DARLING_STUB_SUBCLASS(PXDeferrableDataSourceManager, PXSectionedDataSourceManager)
DARLING_STUB_CLASS(PXDisplayAssetCountsByPlaybackStyle)
DARLING_STUB_CLASS(PXDisplayRect)
DARLING_STUB_CLASS(PXImageRequestOptions)
DARLING_STUB_CLASS(PXIndexPathSet)
DARLING_STUB_CLASS(PXInfoUpdater)
DARLING_STUB_CLASS(PXLoadingStatusManager)
DARLING_STUB_CLASS(PXMemoriesTitleHelper)
DARLING_STUB_CLASS(PXMenuSeparator)
DARLING_STUB_SUBCLASS(PXMutableIndexPathSet, PXIndexPathSet)
DARLING_STUB_CLASS(PXScrollViewController)
DARLING_STUB_SUBCLASS(PXNSScrollViewController, PXScrollViewController)
DARLING_STUB_CLASS(PXPreloadScheduler)
DARLING_STUB_SUBCLASS(PXRegionOfInterest, PXDisplayRect)
DARLING_STUB_CLASS(PXReusableObjectPool)
DARLING_STUB_CLASS(PXSectionedDataSourceChangeDetails)
DARLING_STUB_SUBCLASS(PXSectionedSelectionManager, PXObservable)
DARLING_STUB_CLASS(PXSelectionSnapshot)
DARLING_STUB_CLASS(PXSheetPresenter)
DARLING_STUB_CLASS_OF(PXStandaloneWindowController, NSWindowController)
DARLING_STUB_CLASS(PXStatusController)
DARLING_STUB_SUBCLASS(PXStatusViewModel, PXObservable)
DARLING_STUB_CLASS(PXTwoTuple)
DARLING_STUB_CLASS(PXUpdater)
DARLING_STUB_CLASS(PXUserDefaults)
DARLING_STUB_CLASS_OF(PXWindowPresenter, NSWindowController)

EXPORT NSString *const PXActionParameterKeyContent = @"PXActionParameterKeyContent";
EXPORT NSString *const PXActionTypeAddContent = @"PXActionTypeAddContent";
EXPORT NSString *const PXActionTypeEdit = @"PXActionTypeEdit";
EXPORT NSString *const PXActionTypeHelp = @"PXActionTypeHelp";
EXPORT NSString *const PXActionTypeNew = @"PXActionTypeNew";
EXPORT NSString *const PXAssetActionErrorDomain = @"PXAssetActionErrorDomain";
EXPORT NSString *const PXAssetCollectionActionTypeCreateMemory = @"PXAssetCollectionActionTypeCreateMemory";
EXPORT NSString *const PXUserDefaultsIncludeSharedWithYou = @"IncludeSharedWithYou";

EXPORT const NSInteger PXDataSourceIdentifierNull = 0;
EXPORT const NSInteger PXTilingCoordinateSpaceIdentifierNull = 0;
// GUESS: its type and size are not known.
EXPORT const uint8_t PXTileGeometryNull[256] __attribute__((aligned(16))) = { 0 };

// MARK: Index paths

typedef struct {
	NSInteger dataSourceIdentifier, section, item, subitem;
} PXSimpleIndexPath;

EXPORT const PXSimpleIndexPath PXSimpleIndexPathNull = { 0, NSNotFound, NSNotFound, NSNotFound };

EXPORT NSComparisonResult PXSimpleIndexPathCompare(PXSimpleIndexPath first, PXSimpleIndexPath second)
{
	const NSInteger *a = &first.dataSourceIdentifier, *b = &second.dataSourceIdentifier;
	for (int i = 0; i < 4; i++) {
		if (a[i] != b[i]) return a[i] < b[i] ? NSOrderedAscending : NSOrderedDescending;
	}
	return NSOrderedSame;
}

// Only the path of an item becomes an index path.
EXPORT NSIndexPath *PXIndexPathFromSimpleIndexPath(PXSimpleIndexPath path)
{
	if (path.dataSourceIdentifier == PXDataSourceIdentifierNull || path.item == NSNotFound || path.subitem != NSNotFound) return nil;
	NSUInteger indexes[] = { path.section, path.item };
	return [NSIndexPath indexPathWithIndexes:indexes length:2];
}

EXPORT PXSimpleIndexPath PXSimpleIndexPathFromIndexPath(NSInteger dataSourceIdentifier, NSIndexPath *indexPath)
{
	NSUInteger length = [indexPath length];
	if (length < 1 || length > 3) return PXSimpleIndexPathNull;
	return (PXSimpleIndexPath){
		dataSourceIdentifier,
		[indexPath indexAtPosition:0],
		length > 1 ? [indexPath indexAtPosition:1] : NSNotFound,
		length > 2 ? [indexPath indexAtPosition:2] : NSNotFound,
	};
}

// The methods of PXIndexPathSet are not known, so the contents of a set cannot be read.
EXPORT NSArray *NSIndexPathsFromPXIndexPathSet(PXIndexPathSet *set)
{
	if (set) NSLog(@"STUB: NSIndexPathsFromPXIndexPathSet returns no index paths");
	return [NSArray array];
}

// MARK: Collections

EXPORT NSArray *PXMap(id<NSFastEnumeration> collection, id (^transform)(id))
{
	if (!collection) return nil;
	NSMutableArray *results = [NSMutableArray array];
	for (id each in collection) {
		id result = transform(each);
		if (result) [results addObject:result];
	}
	return results;
}

EXPORT NSArray *PXFlatMap(id<NSFastEnumeration> collection, id<NSFastEnumeration> (^transform)(id))
{
	if (!collection) return nil;
	NSMutableArray *results = [NSMutableArray array];
	for (id each in collection) {
		for (id result in transform(each)) [results addObject:result];
	}
	return results;
}

EXPORT NSArray *PXFilter(id<NSFastEnumeration> collection, BOOL (^test)(id))
{
	return PXMap(collection, ^id(id each) { return test(each) ? each : nil; });
}

EXPORT id PXFind(id<NSFastEnumeration> collection, BOOL (^test)(id))
{
	for (id each in collection) {
		if (test(each)) return each;
	}
	return nil;
}

EXPORT BOOL PXExists(id<NSFastEnumeration> collection, BOOL (^test)(id))
{
	return PXFind(collection, test) != nil;
}

// The arguments of the block are not known, so it is not called.
EXPORT void PXIterateAsynchronously(NSInteger count, id block, dispatch_block_t completion)
{
	if (count) NSLog(@"STUB: PXIterateAsynchronously does not iterate and does not call its completion");
	else if (completion) completion();
}

// MARK: Assets

@protocol PXAssetWithMediaType
- (NSInteger)mediaType;
@end

// 0 if the assets are of more than one type
EXPORT NSInteger PXMediaTypeForAssets(id<NSFastEnumeration> assets)
{
	NSInteger type = 0;
	for (id<PXAssetWithMediaType> asset in assets) {
		if (type && [asset mediaType] != type) return 0;
		type = [asset mediaType];
		if (!type) return 0;
	}
	return type;
}

// A fetch result is only an array here.
EXPORT NSArray *PXDisplayAssetFetchResultFromArray(NSArray *assets)
{
	return assets ? [[assets copy] autorelease] : [NSArray array];
}

EXPORT NSArray *PXDisplayAssetFetchResultSubfetchResultWithRange(NSArray *result, NSRange range)
{
	return [result subarrayWithRange:range];
}

static NSError *assetError(NSInteger code, NSString *description)
{
	return [NSError errorWithDomain:PXAssetActionErrorDomain code:code userInfo:[NSDictionary dictionaryWithObject:description forKey:NSDebugDescriptionErrorKey]];
}

EXPORT NSError *PXAssetActionNoAdjustmentToCopyErrorForAsset(id asset)
{
	return assetError(0, [NSString stringWithFormat:@"%@ has no edits to copy", asset]);
}

EXPORT NSError *PXAssetActionNoAdjustmentToPasteErrorForAssets(NSArray *assets)
{
	return assetError(1, [NSString stringWithFormat:@"no edits to paste to %lu assets", (unsigned long)[assets count]]);
}

// MARK: Queues

EXPORT void px_dispatch_on_main_queue(dispatch_block_t block)
{
	if ([NSThread isMainThread]) block();
	else dispatch_async(dispatch_get_main_queue(), block);
}

EXPORT void px_dispatch_on_main_queue_sync(dispatch_block_t block)
{
	if ([NSThread isMainThread]) block();
	else dispatch_sync(dispatch_get_main_queue(), block);
}

static dispatch_time_t timeAfter(NSTimeInterval seconds)
{
	if (seconds > 1e9) return DISPATCH_TIME_FOREVER; // in nanoseconds it may not fit
	return dispatch_time(DISPATCH_TIME_NOW, seconds > 0 ? seconds * NSEC_PER_SEC : 0);
}

// The delay starts when the main run loop has nothing left to do.
EXPORT void px_dispatch_on_main_queue_when_idle_after_delay(NSTimeInterval delay, dispatch_block_t block)
{
	CFRunLoopObserverRef observer = CFRunLoopObserverCreateWithHandler(NULL, kCFRunLoopBeforeWaiting, false, 0, ^(CFRunLoopObserverRef o, CFRunLoopActivity activity) {
		dispatch_after(timeAfter(delay), dispatch_get_main_queue(), block);
	});
	CFRunLoopAddObserver(CFRunLoopGetMain(), observer, kCFRunLoopCommonModes);
	CFRelease(observer);
	CFRunLoopWakeUp(CFRunLoopGetMain());
}

EXPORT void px_dispatch_queue_wait(dispatch_queue_t queue, NSTimeInterval seconds)
{
	dispatch_group_t group = dispatch_group_create();
	dispatch_group_async(group, queue, ^{});
	dispatch_group_wait(group, timeAfter(seconds));
	dispatch_release(group);
}

// GUESS: the names of the subsystem and the category.
EXPORT os_log_t PXAssertGetLog(void)
{
	static os_log_t log;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ log = os_log_create("PhotosUIFoundation", "assert"); });
	return log;
}

// MARK: Texts and fonts

enum { maxFormatArguments = 16 };

// The kinds of the arguments of a format: @, i (integer), f (floating point), s, S or p. NO if the format is not understood.
// PhotoFoundation compares formats, too, but there they must be the same. Here fewer arguments and other integer lengths fit.
static BOOL readFormat(NSString *format, char kinds[maxFormatArguments])
{
	memset(kinds, 0, maxFormatArguments);
	int next = 0;
	for (const char *c = [format UTF8String]; c && *c; c++) {
		if (*c != '%') continue;
		if (*++c == '%') continue;
		int position = 0;
		size_t digits = strspn(c, "0123456789");
		if (digits && c[digits] == '$') {
			position = atoi(c);
			c += digits + 1;
		}
		c += strspn(c, "0123456789+-# '.hlqjzt");
		char kind = !*c ? 0 : strchr("diouxXcCDOU", *c) ? 'i' : strchr("aAeEfFgG", *c) ? 'f' : strchr("@sSp", *c) ? *c : 0;
		if (!position) position = ++next;
		if (!kind || position < 1 || position > maxFormatArguments) return NO;
		kinds[position - 1] = kind;
	}
	return YES;
}

static NSString *validatedString(NSString *format, NSString *valid, NSLocale *locale, va_list arguments)
{
	char kinds[maxFormatArguments], allowed[maxFormatArguments];
	BOOL fits = readFormat(format, kinds) && readFormat(valid, allowed);
	for (int i = 0; fits && i < maxFormatArguments; i++) fits = !kinds[i] || kinds[i] == allowed[i];
	if (fits) return [[[NSString alloc] initWithFormat:format locale:locale arguments:arguments] autorelease];
	// macOS returns a text of its own here.
	NSLog(@"the format \"%@\" does not fit \"%@\"", format, valid);
	return format;
}

EXPORT NSString *PXStringWithValidatedFormat(NSString *format, NSString *validFormatSpecifiers, ...)
{
	va_list arguments;
	va_start(arguments, validFormatSpecifiers);
	NSString *result = validatedString(format, validFormatSpecifiers, nil, arguments);
	va_end(arguments);
	return result;
}

EXPORT NSString *PXLocalizedStringWithValidatedFormat(NSString *format, NSString *validFormatSpecifiers, ...)
{
	va_list arguments;
	va_start(arguments, validFormatSpecifiers);
	NSString *result = validatedString(format, validFormatSpecifiers, [NSLocale currentLocale], arguments);
	va_end(arguments);
	return result;
}

// GUESS: other languages than English use the same format, and the settings of the formatter do not matter.
EXPORT NSString *PXLocalizedVideoDuration(NSTimeInterval duration, NSDateComponentsFormatter *formatter)
{
	if (!(fabs(duration) < 1e18)) {
		NSLog(@"PXLocalizedVideoDuration: %g is not a duration", duration);
		duration = 0;
	}
	long seconds = lround(fabs(duration)), minutes = seconds / 60;
	const char *sign = duration < 0 && seconds ? "-" : "";
	if (minutes < 60) return [NSString stringWithFormat:@"%s%ld:%02ld", sign, minutes, seconds % 60];
	return [NSString stringWithFormat:@"%s%ld:%02ld:%02ld", sign, minutes / 60, minutes % 60, seconds % 60];
}

// The text is our own. What the numbers mean is not known.
EXPORT NSString *PXDebugDescriptionFromSystemAuthenticationType(NSInteger type)
{
	return [NSString stringWithFormat:@"authentication type %ld", (long)type];
}

EXPORT NSFont *PXMonospacedNumberFontWithSize(CGFloat size)
{
	return [NSFont monospacedDigitSystemFontOfSize:size weight:NSFontWeightRegular];
}

// No weight that was tried changes the font on macOS.
EXPORT NSFont *PXMonospacedNumberFontWithSizeAndWeight(CGFloat size, NSInteger weight)
{
	return PXMonospacedNumberFontWithSize(size);
}

// GUESS: every style has the size of the system font, and bold is the only trait that is needed. macOS has more sizes.
EXPORT NSFont *PXFontWithTextStyleSymbolicTraits(NSInteger style, uint32_t traits)
{
	if (style < 1 || style > 12) {
		// macOS aborts for 0.
		NSLog(@"PXFontWithTextStyleSymbolicTraits: %ld is not a text style", (long)style);
	}
	if (traits & ~NSFontBoldTrait) NSLog(@"PXFontWithTextStyleSymbolicTraits: only bold is done, not all of %#x", traits);
	return traits & NSFontBoldTrait ? [NSFont boldSystemFontOfSize:[NSFont systemFontSize]] : [NSFont systemFontOfSize:[NSFont systemFontSize]];
}

// macOS 26 says YES. It is about the look of its controls, which AppKit does not have here.
EXPORT BOOL PXSolariumEnabled(void)
{
	return NO;
}

// Stubs: the arguments and results are not known. NULL also reads as nil, NO or an integer 0.
#define STUB(name) \
	EXPORT void *name(void) \
	{ \
		NSLog(@"STUB: " #name " does nothing"); \
		return NULL; \
	}
STUB(PXPresentationEnvironmentForSender)
STUB(PXViewSpecContextForMemoryTile)
STUB(PXViewSpecOptionsWithTitleFontName)

// MARK: Numbers, points and sizes

EXPORT const CGSize PXSizeNull = { INFINITY, INFINITY };

// Measured as the largest of the first value and the smaller one of the others.
// GUESS: the first one is the lower limit.
EXPORT CGFloat PXClamp(CGFloat minimum, CGFloat value, CGFloat maximum)
{
	CGFloat limited = value < maximum ? value : maximum;
	return limited > minimum ? limited : minimum;
}

EXPORT CGFloat PXDegreesToRadians(CGFloat degrees)
{
	return degrees * M_PI / 180;
}

EXPORT CGFloat PXRadiansToDegrees(CGFloat radians)
{
	return radians * 180 / M_PI;
}

EXPORT BOOL PXFloatEqualToFloatWithTolerance(CGFloat a, CGFloat b, CGFloat tolerance)
{
	return fabs(a - b) <= tolerance;
}

EXPORT BOOL PXFloatApproximatelyEqualToFloat(CGFloat a, CGFloat b)
{
	return PXFloatEqualToFloatWithTolerance(a, b, 1e-5f);
}

EXPORT BOOL PXFloatGreaterThanFloat(CGFloat a, CGFloat b)
{
	return a - b > FLT_EPSILON;
}

EXPORT CGPoint PXPointAdd(CGPoint a, CGPoint b)
{
	return CGPointMake(a.x + b.x, a.y + b.y);
}

EXPORT CGPoint PXPointFloorToPixel(CGPoint point, CGFloat scale)
{
	return CGPointMake(floor(point.x * scale) / scale, floor(point.y * scale) / scale);
}

EXPORT BOOL PXPointIsNull(CGPoint point)
{
	return point.x == INFINITY && point.y == INFINITY;
}

EXPORT BOOL PXSizeIsEmpty(CGSize size)
{
	return size.width == 0 || size.height == 0;
}

EXPORT CGFloat PXSizeGetArea(CGSize size)
{
	return size.width * size.height;
}

EXPORT CGFloat PXSizeGetAspectRatio(CGSize size)
{
	return PXSizeIsEmpty(size) ? 1 : fabs(size.width / size.height);
}

EXPORT CGSize PXSizeScale(CGSize size, CGFloat scale)
{
	return CGSizeMake(size.width * scale, size.height * scale);
}

EXPORT CGSize PXSizeCeilingToPixel(CGSize size, CGFloat scale)
{
	return CGSizeMake(ceil(size.width * scale) / scale, ceil(size.height * scale) / scale);
}

EXPORT BOOL PXSizeApproximatelyEqualToSize(CGSize a, CGSize b)
{
	return PXFloatApproximatelyEqualToFloat(a.width, b.width) && PXFloatApproximatelyEqualToFloat(a.height, b.height);
}

// One larger side is enough.
EXPORT BOOL PXSizeLargerThanSize(CGSize a, CGSize b)
{
	return a.width > b.width || a.height > b.height;
}

static CGSize sizeWithRatio(CGFloat ratio, CGSize size, BOOL fill)
{
	if (PXSizeIsEmpty(size)) return CGSizeZero;
	BOOL wider = ratio > size.width / size.height;
	return wider == fill ? CGSizeMake(size.height * ratio, size.height) : CGSizeMake(size.width, size.width / ratio);
}

EXPORT CGSize PXSizeWithAspectRatioFillingSize(CGFloat ratio, CGSize size)
{
	return sizeWithRatio(ratio, size, YES);
}

EXPORT CGSize PXSizeWithAspectRatioFittingSize(CGFloat ratio, CGSize size)
{
	return sizeWithRatio(ratio, size, NO);
}

// MARK: Rectangles
// GUESS: the order of points, rectangles and numbers in the arguments. It makes no difference on x86_64, where this was measured.

EXPORT const CGRect PXRectUnit = { { 0, 0 }, { 1, 1 } };

EXPORT CGRect PXRectWithOriginAndSize(CGPoint origin, CGSize size)
{
	return (CGRect){ origin, size };
}

EXPORT CGRect PXRectWithCenterAndSize(CGPoint center, CGSize size)
{
	return CGRectMake(center.x - size.width / 2, center.y - size.height / 2, size.width, size.height);
}

EXPORT CGPoint PXRectGetCenter(CGRect rect)
{
	return CGPointMake(rect.origin.x + rect.size.width / 2, rect.origin.y + rect.size.height / 2);
}

EXPORT CGRect PXRectWithAspectRatioFillingRect(CGFloat ratio, CGRect rect)
{
	return PXRectWithCenterAndSize(PXRectGetCenter(rect), PXSizeWithAspectRatioFillingSize(ratio, rect.size));
}

EXPORT CGRect PXRectWithAspectRatioFittingRect(CGFloat ratio, CGRect rect)
{
	return PXRectWithCenterAndSize(PXRectGetCenter(rect), PXSizeWithAspectRatioFittingSize(ratio, rect.size));
}

EXPORT CGPoint PXRectClampPoint(CGRect rect, CGPoint point)
{
	return CGPointMake(PXClamp(rect.origin.x, point.x, rect.origin.x + rect.size.width), PXClamp(rect.origin.y, point.y, rect.origin.y + rect.size.height));
}

// From a part of the space, in fractions of its size, to its place in the space
EXPORT CGRect PXRectDenormalize(CGRect rect, CGRect space)
{
	return CGRectMake(space.origin.x + rect.origin.x * space.size.width, space.origin.y + rect.origin.y * space.size.height, rect.size.width * space.size.width, rect.size.height * space.size.height);
}

// A side of the space that is 0 does not divide.
EXPORT CGRect PXRectNormalize(CGRect rect, CGRect space)
{
	CGFloat x = rect.origin.x - space.origin.x, y = rect.origin.y - space.origin.y, w = space.size.width, h = space.size.height;
	return CGRectMake(w ? x / w : x, h ? y / h : y, w ? rect.size.width / w : 0, h ? rect.size.height / h : 0);
}

EXPORT CGRect PXRectFlippedVertically(CGRect rect, CGRect space)
{
	rect.origin.y = space.origin.y + space.size.height - (rect.origin.y + rect.size.height);
	return rect;
}

// The edges are rounded, not the size.
EXPORT CGRect PXRectRoundToPixel(CGRect rect, CGFloat scale)
{
	CGFloat x = round(rect.origin.x * scale) / scale, y = round(rect.origin.y * scale) / scale;
	return CGRectMake(x, y, round((rect.origin.x + rect.size.width) * scale) / scale - x, round((rect.origin.y + rect.size.height) * scale) / scale - y);
}

// The inset is at most half of the shorter side.
EXPORT CGRect PXRectSafeInset(CGRect rect, CGFloat inset)
{
	inset = fmin(inset, fmin(rect.size.width, rect.size.height) / 2);
	return CGRectIsNull(rect) ? rect : CGRectInset(CGRectStandardize(rect), inset, inset);
}

// MARK: Edge insets

typedef struct {
	CGFloat top, left, bottom, right;
} PXEdgeInsets;

EXPORT const PXEdgeInsets PXEdgeInsetsZero = { 0, 0, 0, 0 };
// GUESS: its numbers are not known.
EXPORT const PXEdgeInsets PXEdgeInsetsTouch = { 0, 0, 0, 0 };

EXPORT PXEdgeInsets PXEdgeInsetsMake(CGFloat top, CGFloat left, CGFloat bottom, CGFloat right)
{
	return (PXEdgeInsets){ top, left, bottom, right };
}

// Only the given edges are added: 1 is the top one, 2 left, 4 bottom, 8 right.
EXPORT PXEdgeInsets PXEdgeInsetsAdd(PXEdgeInsets a, PXEdgeInsets b, NSUInteger edges)
{
	return PXEdgeInsetsMake(a.top + (edges & 1 ? b.top : 0), a.left + (edges & 2 ? b.left : 0), a.bottom + (edges & 4 ? b.bottom : 0), a.right + (edges & 8 ? b.right : 0));
}

EXPORT PXEdgeInsets PXEdgeInsetsByFlippingVertically(PXEdgeInsets insets)
{
	return PXEdgeInsetsMake(insets.bottom, insets.left, insets.top, insets.right);
}

EXPORT CGRect PXEdgeInsetsInsetRect(CGRect rect, PXEdgeInsets insets)
{
	return CGRectMake(rect.origin.x + insets.left, rect.origin.y + insets.top, rect.size.width - insets.left - insets.right, rect.size.height - insets.top - insets.bottom);
}
