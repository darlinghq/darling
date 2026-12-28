// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known.
DARLING_STUB_CLASS(AMPAction)
DARLING_STUB_CLASS_OF(AMPAdjustableDividerTableRow, NSTableRowView)
DARLING_STUB_CLASS_OF(AMPAlbumHeaderLockup, NSTableCellView)
DARLING_STUB_CLASS_OF(AMPBindableView, NSView)
DARLING_STUB_SUBCLASS(AMPAvatarLabeledLockup, AMPBindableView)
DARLING_STUB_CLASS_OF(AMPAvatarLockup, NSButton)
DARLING_STUB_SUBCLASS(AMPAvatarShelfLockup, AMPBindableView)
DARLING_STUB_SUBCLASS(AMPAvatarStackLockup, AMPBindableView)
DARLING_STUB_SUBCLASS(AMPBasicAction, AMPAction)
DARLING_STUB_CLASS_OF(AMPBasicSlider, NSSlider)
DARLING_STUB_CLASS_OF(AMPCollapsableView, NSView)
DARLING_STUB_CLASS_OF(AMPCollectionGridBaseLayout, NSCollectionViewLayout)
DARLING_STUB_SUBCLASS(AMPCollectionGridLayout, AMPCollectionGridBaseLayout)
DARLING_STUB_CLASS_OF(AMPCollectionLargeSectionHeader, NSView)
DARLING_STUB_CLASS_OF(AMPCollectionView, NSCollectionView)
DARLING_STUB_SUBCLASS(AMPContentAdvisoryLockup, AMPBindableView)
DARLING_STUB_CLASS(AMPContentAdvisoryModel)
DARLING_STUB_CLASS_OF(AMPViewController, NSViewController)
DARLING_STUB_SUBCLASS(AMPDeviceRemoteController, AMPViewController)
DARLING_STUB_CLASS_OF(AMPDimmableTextField, NSTextField)
DARLING_STUB_CLASS(AMPDynamicGridMetrics)
DARLING_STUB_SUBCLASS(AMPEditingPlaylistHeaderLockup, AMPBindableView)
DARLING_STUB_SUBCLASS(AMPEmptyStateLockup, AMPBindableView)
DARLING_STUB_CLASS(AMPEpisodeSectionModel)
DARLING_STUB_CLASS_OF(AMPFilterBarToolbar, NSToolbar)
DARLING_STUB_CLASS_OF(AMPFilterBarViewController, NSViewController)
DARLING_STUB_CLASS(AMPFilterableCategory)
DARLING_STUB_CLASS(AMPFilterableViewModelForwarder)
DARLING_STUB_SUBCLASS(AMPLargeProductHeaderLockup, AMPBindableView)
DARLING_STUB_SUBCLASS(AMPModalDialogFooterLockup, AMPBindableView)
DARLING_STUB_SUBCLASS(AMPModalFooterLockup, AMPBindableView)
DARLING_STUB_SUBCLASS(AMPModalSmallHeaderLockup, AMPBindableView)
DARLING_STUB_SUBCLASS(AMPModalLargeHeaderLockup, AMPModalSmallHeaderLockup)
DARLING_STUB_SUBCLASS(AMPModalNameEditorLockup, AMPBindableView)
DARLING_STUB_CLASS_OF(AMPModalSectionHeaderCell, NSTableCellView)
DARLING_STUB_CLASS_OF(AMPModalSwitchCell, NSTableCellView)
DARLING_STUB_SUBCLASS(AMPNavigationController, AMPViewController)
DARLING_STUB_CLASS(AMPNewImagePicker)
DARLING_STUB_CLASS_OF(AMPPercentageWatchedView, NSView)
DARLING_STUB_CLASS_OF(AMPRolloverTableCell, NSTableCellView)
DARLING_STUB_CLASS_OF(AMPRolloverTableView, NSTableView)
DARLING_STUB_SUBCLASS(AMPScrubber, AMPBasicSlider)
DARLING_STUB_CLASS_OF(AMPScrubberCell, NSSliderCell)
DARLING_STUB_CLASS_OF(AMPShadowLayer, CALayer)
DARLING_STUB_CLASS_OF(AMPSimpleTrackItem, NSCollectionViewItem)
DARLING_STUB_CLASS(AMPSortOption)
DARLING_STUB_SUBCLASS(AMPSwooshShelfLockup, AMPBindableView)
DARLING_STUB_CLASS_OF(AMPTrackGridLockup, NSTableCellView)
DARLING_STUB_CLASS(AMPTrackSectionModel)
DARLING_STUB_CLASS_OF(AMPTrackTableLockup, NSTableCellView)
DARLING_STUB_CLASS_OF(AMPTracklistFooterLockup, NSTableCellView)
DARLING_STUB_CLASS_OF(AMPVibrantContainerView, NSView)
DARLING_STUB_SUBCLASS(AMPVideoDetailHeaderLockup, AMPBindableView)
DARLING_STUB_SUBCLASS(AMPVideoPrerollLockup, AMPBindableView)
DARLING_STUB_CLASS(AMPViewByOption)
DARLING_STUB_CLASS(AMPViewableByMenuHelper)
DARLING_STUB_CLASS_OF(BadgeStackLockup, NSView)
DARLING_STUB_CLASS(DefaultArtwork)
DARLING_STUB_CLASS_OF(DualMaskedView, NSView)
DARLING_STUB_CLASS_OF(ImageMenuItemView, NSView)
DARLING_STUB_CLASS(LibraryCreditsLockupSectionModel)
DARLING_STUB_CLASS_OF(MarqueeView, NSView)
DARLING_STUB_CLASS_OF(MovieDetailLockup, NSTableCellView)
DARLING_STUB_CLASS_OF(NSWindowCatchBadSheetClosing, NSWindow)
DARLING_STUB_CLASS_OF(SimpleListLockup, NSView)
DARLING_STUB_CLASS_OF(TVShowDetailLockup, NSTableCellView)
DARLING_STUB_CLASS(TempAppKitSPI)
DARLING_STUB_CLASS(VideoHUDAudioMenuItem)
DARLING_STUB_CLASS(VideoHUDAudioMenuSection)
DARLING_STUB_CLASS(VideoHUDMoreBrickLockupModel)
DARLING_STUB_CLASS(VideoHUDPlaybackDestinationItem)

EXPORT NSString *const AMPVolumeSliderDarkAppearance = @"VolumeSliderDarkAppearance";
EXPORT NSString *const kDetailTextBindingName = @"detailText";
EXPORT NSString *const kLoadedMaxValueBindingName = @"loadedMaxValue";
EXPORT NSString *const kLoadedMinValueBindingName = @"loadedMinValue";
EXPORT NSString *const kNotedPositionColorBindingName = @"notedPositionColor";
EXPORT NSString *const kNotedPositionValueBindingName = @"notedPositionValue";

EXPORT const CGFloat kAMPModalSheetMargin = 25;

// Anything that is no array counts as empty.
EXPORT @interface AMPIsEmptyArrayValueTransformer : NSValueTransformer
@end

@implementation AMPIsEmptyArrayValueTransformer

+ (Class)transformedValueClass
{
	return [NSNumber class];
}

- (id)transformedValue:(id)value
{
	return [NSNumber numberWithBool:![value isKindOfClass:[NSArray class]] || [value count] == 0];
}

@end

// QUIRK: only an empty array gives NO. On macOS nil and other objects give YES here too.
EXPORT @interface AMPNotEmptyArrayValueTransformer : NSValueTransformer
@end

@implementation AMPNotEmptyArrayValueTransformer

+ (Class)transformedValueClass
{
	return [NSNumber class];
}

- (id)transformedValue:(id)value
{
	return [NSNumber numberWithBool:![value isKindOfClass:[NSArray class]] || [value count] > 0];
}

@end

// Anything that is no string counts as empty.
EXPORT @interface AMPIsEmptyStringValueTransformer : NSValueTransformer
@end

@implementation AMPIsEmptyStringValueTransformer

+ (Class)transformedValueClass
{
	return [NSNumber class];
}

- (id)transformedValue:(id)value
{
	return [NSNumber numberWithBool:![value isKindOfClass:[NSString class]] || [value length] == 0];
}

@end

EXPORT @interface AMPNotEmptyStringValueTransformer : AMPIsEmptyStringValueTransformer
@end

@implementation AMPNotEmptyStringValueTransformer

- (id)transformedValue:(id)value
{
	return [NSNumber numberWithBool:![[super transformedValue:value] boolValue]];
}

@end

// The alignments of TextEdit: teJustLeft 0, teJustCenter 1, teJustRight -1, teForceLeft -2
EXPORT NSTextAlignment NSAlignmentFromTEJust(int just)
{
	switch (just) {
	case 0:
	case -2:
		return NSTextAlignmentLeft;
	case 1:
		return NSTextAlignmentCenter;
	case -1:
		return NSTextAlignmentRight;
	default:
		return NSTextAlignmentNatural;
	}
}

// GUESS: nanoseconds. macOS was only asked where a tick of the host clock is one nanosecond.
EXPORT double ConvertTimestampToSeconds(uint64_t timestamp)
{
	return timestamp / 1e9;
}

EXPORT void AssignLayerImageContents(CALayer *layer, id image)
{
	[layer setContents:image];
}

// Stub: macOS gave no size for images, pixel buffers, surfaces and layers. What it does measure is not known.
EXPORT CGSize GetContentsPixelDimensions(id contents)
{
	return CGSizeZero;
}

// Ends the animations of this layer, not those of its sublayers, and turns off new ones for these keys.
// GUESS: older actions of the layer are replaced. macOS has two more keys, which are not known. opacity is not one of them.
EXPORT void KillLayerAnimations(CALayer *layer)
{
	[layer removeAllAnimations];
	NSMutableDictionary *actions = [NSMutableDictionary dictionary];
	for (NSString *key in @[ @"backgroundColor", @"borderColor", @"borderWidth", @"bounds", @"contents", @"cornerRadius", @"filters", @"hidden", @"onOrderIn", @"position" ])
		[actions setObject:[NSNull null] forKey:key];
	[layer setActions:actions];
}

// Ties the four edges to those of the superlayer. The superlayer needs a CAConstraintLayoutManager for it.
EXPORT void GlueLayerToSuperLayer(CALayer *layer, CGFloat top, CGFloat left, CGFloat bottom, CGFloat right)
{
	const struct { CAConstraintAttribute edge; CGFloat offset; } edges[] = {
		{ kCAConstraintMinX, left }, { kCAConstraintMaxX, right }, { kCAConstraintMinY, top }, { kCAConstraintMaxY, bottom },
	};
	NSMutableArray *constraints = [NSMutableArray array];
	for (int i = 0; i < 4; i++)
		[constraints addObject:[CAConstraint constraintWithAttribute:edges[i].edge relativeTo:@"superlayer" attribute:edges[i].edge offset:edges[i].offset]];
	[layer setConstraints:constraints];
}

// A layer as large as this one, above its other sublayers. GUESS: the caller owns it, as the name says.
EXPORT CALayer *CreateShadowLayer(CALayer *layer)
{
	CALayer *shadow = [[AMPShadowLayer alloc] init];
	if (layer) [shadow setFrame:[layer bounds]];
	[layer addSublayer:shadow];
	return shadow;
}

// Draws the image in the size of the layer. macOS also gives the layer two filters, which are missing here, so it is not blurred.
EXPORT void SetShadowLayerContentToRadiosityShadow(CALayer *layer, CGImageRef image)
{
	CGSize size = [layer bounds].size;
	CGImageRef shadow = NULL;
	if (image && size.width >= 1 && size.height >= 1) {
		CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
		CGContextRef context = CGBitmapContextCreate(NULL, size.width, size.height, 8, 0, space, kCGImageAlphaPremultipliedLast);
		CGColorSpaceRelease(space);
		if (context) {
			CGContextDrawImage(context, CGRectMake(0, 0, size.width, size.height), image);
			shadow = CGBitmapContextCreateImage(context);
			CGContextRelease(context);
		}
	}
	[layer setContents:(id)shadow];
	CGImageRelease(shadow);
}

// Black with an opacity of 0.3
EXPORT void SetUndeterminedArtworkStateBackground(CALayer *layer)
{
	const CGFloat components[] = { 0, 0.3 };
	CGColorSpaceRef space = CGColorSpaceCreateDeviceGray();
	CGColorRef color = CGColorCreate(space, components);
	[layer setBackgroundColor:color];
	CGColorRelease(color);
	CGColorSpaceRelease(space);
}
