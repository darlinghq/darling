// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names of a private framework that Music and TV import, with the results of macOS 26.7.3.
// Build on a Mac: clang -fno-objc-arc private_stub_ampdesktopui.m -framework AppKit -framework QuartzCore

#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <math.h>
#include <stdio.h>

#ifndef ROOT
#define ROOT ""
#endif

// A framework, its classes with their superclasses, and its other names
static const char *const frameworks[][3] = {
	{ "/System/Library/PrivateFrameworks/AMPDesktopUI.framework/AMPDesktopUI",
		"AMPAction:NSObject AMPAdjustableDividerTableRow:NSTableRowView AMPAlbumHeaderLockup:NSTableCellView "
		"AMPAvatarLabeledLockup:AMPBindableView AMPAvatarLockup:NSButton AMPAvatarShelfLockup:AMPBindableView "
		"AMPAvatarStackLockup:AMPBindableView AMPBasicAction:AMPAction AMPBasicSlider:NSSlider "
		"AMPBindableView:NSView AMPCollapsableView:NSView AMPCollectionGridLayout:AMPCollectionGridBaseLayout "
		"AMPCollectionLargeSectionHeader:NSView AMPCollectionView:NSCollectionView "
		"AMPContentAdvisoryLockup:AMPBindableView AMPContentAdvisoryModel:NSObject "
		"AMPDeviceRemoteController:AMPViewController AMPDimmableTextField:NSTextField "
		"AMPDynamicGridMetrics:NSObject AMPEditingPlaylistHeaderLockup:AMPBindableView "
		"AMPEmptyStateLockup:AMPBindableView AMPEpisodeSectionModel:NSObject AMPFilterableCategory:NSObject "
		"AMPFilterableViewModelForwarder:NSObject AMPFilterBarToolbar:NSToolbar "
		"AMPFilterBarViewController:NSViewController AMPIsEmptyArrayValueTransformer:NSValueTransformer "
		"AMPIsEmptyStringValueTransformer:NSValueTransformer AMPLargeProductHeaderLockup:AMPBindableView "
		"AMPModalDialogFooterLockup:AMPBindableView AMPModalFooterLockup:AMPBindableView "
		"AMPModalLargeHeaderLockup:AMPModalSmallHeaderLockup AMPModalNameEditorLockup:AMPBindableView "
		"AMPModalSectionHeaderCell:NSTableCellView AMPModalSwitchCell:NSTableCellView "
		"AMPNavigationController:AMPViewController AMPNewImagePicker:NSObject "
		"AMPNotEmptyArrayValueTransformer:NSValueTransformer "
		"AMPNotEmptyStringValueTransformer:AMPIsEmptyStringValueTransformer AMPPercentageWatchedView:NSView "
		"AMPRolloverTableCell:NSTableCellView AMPRolloverTableView:NSTableView AMPScrubber:AMPBasicSlider "
		"AMPScrubberCell:NSSliderCell AMPShadowLayer:CALayer AMPSimpleTrackItem:NSCollectionViewItem "
		"AMPSortOption:NSObject AMPSwooshShelfLockup:AMPBindableView AMPTrackGridLockup:NSTableCellView "
		"AMPTracklistFooterLockup:NSTableCellView AMPTrackSectionModel:NSObject "
		"AMPTrackTableLockup:NSTableCellView AMPVibrantContainerView:NSView "
		"AMPVideoDetailHeaderLockup:AMPBindableView AMPVideoPrerollLockup:AMPBindableView "
		"AMPViewableByMenuHelper:NSObject AMPViewByOption:NSObject AMPViewController:NSViewController "
		"BadgeStackLockup:NSView DefaultArtwork:NSObject DualMaskedView:NSView ImageMenuItemView:NSView "
		"LibraryCreditsLockupSectionModel:NSObject MarqueeView:NSView MovieDetailLockup:NSTableCellView "
		"NSWindowCatchBadSheetClosing:NSWindow SimpleListLockup:NSView TempAppKitSPI:NSObject "
		"TVShowDetailLockup:NSTableCellView VideoHUDAudioMenuItem:NSObject VideoHUDAudioMenuSection:NSObject "
		"VideoHUDMoreBrickLockupModel:NSObject VideoHUDPlaybackDestinationItem:NSObject ",
		"AssignLayerImageContents ConvertTimestampToSeconds CreateShadowLayer GetContentsPixelDimensions "
		"GlueLayerToSuperLayer KillLayerAnimations NSAlignmentFromTEJust SetShadowLayerContentToRadiosityShadow "
		"SetUndeterminedArtworkStateBackground AMPVolumeSliderDarkAppearance kDetailTextBindingName "
		"kLoadedMaxValueBindingName kLoadedMinValueBindingName kNotedPositionColorBindingName "
		"kNotedPositionValueBindingName kAMPModalSheetMargin " },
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
		// Most classes are stubs here: a message that nobody implements gives nil.
		expect(class && ([class isSubclassOfClass:[NSValueTransformer class]] || ![class performSelector:@selector(darlingTestMessage)]), [each UTF8String]);
#endif
	}
	for (NSString *each in words(frameworks[i][2])) expect(![each length] || dlsym(handles[i], [each UTF8String]), [each UTF8String]);
}

static void testConstants(void)
{
	static const char *const texts[][2] = {
		{ "AMPVolumeSliderDarkAppearance", "VolumeSliderDarkAppearance" },
		{ "kDetailTextBindingName", "detailText" },
		{ "kLoadedMaxValueBindingName", "loadedMaxValue" },
		{ "kLoadedMinValueBindingName", "loadedMinValue" },
		{ "kNotedPositionColorBindingName", "notedPositionColor" },
		{ "kNotedPositionValueBindingName", "notedPositionValue" },
	};
	for (int i = 0; i < 6; i++) {
		NSString **text = find(texts[i][0]);
		expect(text && [*text isEqualToString:[NSString stringWithUTF8String:texts[i][1]]], texts[i][0]);
	}
	const CGFloat *margin = find("kAMPModalSheetMargin");
	expect(margin && *margin == 25, "margin of a sheet");
}

static void testTransformers(void)
{
	// The results for nil, "", "a", an empty array, an array with one object and a number
	static const char *const results[][2] = { { "AMPIsEmptyArrayValueTransformer", "111101" }, { "AMPNotEmptyArrayValueTransformer", "111011" },
		{ "AMPIsEmptyStringValueTransformer", "110111" }, { "AMPNotEmptyStringValueTransformer", "001000" } };
	id values[] = { nil, @"", @"a", @[], @[ @1 ], @0 };
	for (int i = 0; i < 4; i++) {
		NSValueTransformer *transformer = [NSValueTransformer valueTransformerForName:[NSString stringWithUTF8String:results[i][0]]];
		expect(transformer && [[transformer class] transformedValueClass] == [NSNumber class], results[i][0]);
		for (int k = 0; k < 6; k++)
			expect([[transformer transformedValue:values[k]] isEqual:[NSNumber numberWithBool:results[i][1][k] == '1']], results[i][0]);
	}
}

static void testLayers(void)
{
	CALayer *layer = [CALayer layer], *child = [CALayer layer];
	[layer setFrame:CGRectMake(5, 6, 100, 50)];
	[layer addSublayer:child];

	((void (*)(id, CGFloat, CGFloat, CGFloat, CGFloat))find("GlueLayerToSuperLayer"))(child, 1, 2, 3, 4);
	((void (*)(id, CGFloat, CGFloat, CGFloat, CGFloat))find("GlueLayerToSuperLayer"))(child, 1, 2, 3, 4);
	expect([[child constraints] count] == 4, "four constraints");
	for (CAConstraint *each in [child constraints]) {
		CAConstraintAttribute edge = [each attribute];
		CGFloat offset = edge == kCAConstraintMinY ? 1 : edge == kCAConstraintMinX ? 2 : edge == kCAConstraintMaxY ? 3 : edge == kCAConstraintMaxX ? 4 : -1;
		expect([each offset] == offset && [each sourceAttribute] == edge && [each scale] == 1 && [[each sourceName] isEqualToString:@"superlayer"], "constraint of an edge");
	}

	for (CALayer *each in @[ layer, child ]) {
		CABasicAnimation *animation = [CABasicAnimation animationWithKeyPath:@"opacity"];
		[animation setDuration:100];
		[each addAnimation:animation forKey:@"test"];
	}
	((void (*)(id))find("KillLayerAnimations"))(layer);
	expect([[layer animationKeys] count] == 0 && [[child animationKeys] count] == 1, "animations of the layer only");
	for (NSString *each in words("backgroundColor borderColor borderWidth bounds contents cornerRadius filters hidden onOrderIn position"))
		expect([[layer actions] objectForKey:each] == [NSNull null], [each UTF8String]);

	CALayer *shadow = ((id (*)(id))find("CreateShadowLayer"))(layer);
	expect([shadow isKindOfClass:NSClassFromString(@"AMPShadowLayer")] && [[layer sublayers] lastObject] == shadow, "place of the shadow layer");
	expect(CGRectEqualToRect([shadow frame], CGRectMake(0, 0, 100, 50)), "frame of the shadow layer");

	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, 30, 20, 8, 0, space, kCGImageAlphaPremultipliedLast);
	CGColorSpaceRelease(space);
	CGImageRef image = CGBitmapContextCreateImage(context);
	CGContextRelease(context);
	((void (*)(id, CGImageRef))find("SetShadowLayerContentToRadiosityShadow"))(shadow, image);
	CGImageRef drawn = (CGImageRef)[shadow contents];
	expect(drawn && drawn != image && CGImageGetWidth(drawn) == 100 && CGImageGetHeight(drawn) == 50, "image of the shadow layer");
	((void (*)(id, id))find("AssignLayerImageContents"))(child, (id)image);
	expect([child contents] == (id)image, "image of a layer");
	expect(CGSizeEqualToSize(((CGSize (*)(id))find("GetContentsPixelDimensions"))((id)image), CGSizeZero), "no size of an image");
	CGImageRelease(image);

	((void (*)(id))find("SetUndeterminedArtworkStateBackground"))(child);
	CGColorRef color = [child backgroundColor];
	expect(color && CGColorGetNumberOfComponents(color) == 2 && CGColorGetComponents(color)[0] == 0 && fabs(CGColorGetComponents(color)[1] - 0.3) < 0.001, "background");
}

static void testNumbers(void)
{
	expect([NSClassFromString(@"AMPCollectionGridLayout") isSubclassOfClass:[NSCollectionViewLayout class]], "layout of a collection view");
	NSTextAlignment (*alignment)(int) = (NSTextAlignment (*)(int))find("NSAlignmentFromTEJust");
	expect(alignment(0) == NSTextAlignmentLeft && alignment(-2) == NSTextAlignmentLeft && alignment(1) == NSTextAlignmentCenter && alignment(-1) == NSTextAlignmentRight
		&& alignment(2) == NSTextAlignmentNatural, "alignments");
	expect(fabs(((double (*)(uint64_t))find("ConvertTimestampToSeconds"))(1500000000) - 1.5) < 1e-9, "seconds");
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
		testConstants();
		// The functions are only called if all names are there.
		if (!failures) testTransformers();
		if (!failures) testLayers();
		if (!failures) testNumbers();
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
