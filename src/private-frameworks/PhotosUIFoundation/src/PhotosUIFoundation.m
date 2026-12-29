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
