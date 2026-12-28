// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The names of MapsUI that Maps imports, and the functions, with the results of macOS 26.7.3 in English. Maps links the
// framework for Mac Catalyst. Build on a Mac: clang -target x86_64-apple-ios26.0-macabi -isysroot "$(xcrun --show-sdk-path)" mapsui.m
// -framework Foundation -framework CoreGraphics

#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <math.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

#define CALL(type, name, ...) ((type (*)(__VA_ARGS__))dlsym(framework, #name))

// The parts of UIKit that are used here, found at run time
@interface NSObject (UIKitNames)
+ (id)traitCollectionWithUserInterfaceIdiom:(NSInteger)idiom;
- (CGFloat)pointSize;
- (NSString *)fontName;
@end

// A superclass and the classes that derive from it
static const char *const classes[][2] = {
	{ "MKUGCCallToActionViewAppearance",
		"MUPlaceCallToActionAppearance " },
	{ "MKViewWithHairline",
		"MUAppleRatingRowView " },
	{ "MUActionRowItemViewModel",
		"MUDirectionsActionRowItemViewModel MUPlaceActionControlledItemViewModel " },
	{ "MUActivityDataProvider",
		"MUPlaceActivityDataProvider MURouteActivityDataProvider " },
	{ "MUConstraintLayout",
		"MUCompositionalStackLayout MUEdgeLayout MUSizeLayout MUStackLayout " },
	{ "MUGroupedActionsRowView",
		"MUPlaceCardActionsRowView " },
	{ "MUImpressionsCalculator",
		"MUScrollViewImpressionsCalculator " },
	{ "MUPassthroughView",
		"MUScrollableSegmentedPickerView " },
	{ "MUPlaceActivityDataProvider",
		"MULookAroundActivityDataProvider " },
	{ "MUPlaceSectionRowView",
		"MUButtonCellRowView MULabeledValueActionRowView MULabeledValueActionTextFieldRowView " },
	{ "MUPlaceVerticalCardContainerView",
		"MUActionGroupSectionView " },
	{ "MUStackView",
		"MUPlaceVerticalCardContainerView " },
	{ "NSObject",
		"MUARPSuggestionViewModel MUActivityDataProvider MUAppleCategoryRatingViewModel MUCompositionalStackLayoutGroup "
		"MUConstraintLayout MUCoordinateStringFormatter MUDevice MUFactoidViewModel "
		"MUGroupedActionsRowViewConfiguration MUImpressionElement MUImpressionsCalculatorConfiguration "
		"MUImpressionsLogger MULabeledValueActionViewModel MULinkMetadataActivityProvider MUPersonalGuideViewModel "
		"MUPhotoGalleryTransitionAnimator MUPlaceActivityDataProviderConfiguration MUPlaceEnrichmentAPIController "
		"MUPlaceHeaderViewModel MUPlacePhotoHeaderAttributionFormatter MUPlaceSectionController "
		"MUPlaceSectionHeaderViewModel MUPlaceUserAttributionViewModel MUPlaceViewControllerConfiguration "
		"MUPlaceholderGridCache MUPlatterConfigurator MUPresentationOptions MURouteActivityDataProviderConfiguration "
		"MURouteSnapshotKey MURouteSnapshotManager MUScrollableSegmentedPickerCategory MUTextActivityProvider "
		"MUTitleOnlyCategoryRatingViewModel MUUGCRatingViewModel MUURLActivityProvider MUUnratedCategoryRatingViewModel "
		"MUWebBasedPlacecardResourceManager MapsUILocalizationBridge MapsUIUtilities " },
	{ "UIActivityViewController",
		"MUActivityViewController " },
	{ "UIButton",
		"MUPhotoOptionsMenuButton " },
	{ "UILabel",
		"MUFadingLabel " },
	{ "UIScrollView",
		"MUScrollableStackView " },
	{ "UIView",
		"MUBendableGrabberView MUBlurView MUExpandingLabel MUFeatureDiscoveryAnnotationView MUGroupedActionsRowView "
		"MUPagingScrollContainerView MUPagingScrollControlsView MUPassthroughView MUPlaceHeaderView MUPlaceSectionView "
		"MUPlatterView MUStackView " },
	{ "UIViewController",
		"MUPlacePhotoGalleryViewController MUPlaceViewController MUTransitLineItemViewController " },
	{ "_MKGradientView",
		"MUGradientView " },
};

// Constants whose text is their name
static const char texts[] =
	"DidDisplayBrowseCategories DidFailDisplayBrowseCategories "
	"MUPlaceEnrichmentSectionControllerDidFetchEnrichmentNotification "
	"MUPlaceEnrichmentSectionControllerDidFinishLoadingNotification "
	"MUPlaceEnrichmentSectionControllerDidStartLoadingNotification "
	"MUPlaceViewControllerWillUpdatePlaceItemNotification MURouteSnapshotManagerDidPurgeNotification "
	"MUWebBasedPlacecardContentLoadNotification MUWebBasedPlacecardScrollTestNotification "
	"MUWebContentViewControllerDidFinishLoadingNotification WillStartDisplayBrowseCategories ";

// Functions, sizes and settings
static const char symbols[] =
	"annotatedSnapshotImageWithMapItems HTMLBodyWrapperStringWithFormat HTMLStringForPhoto "
	"HTMLStringForURLWithLabel imageWithPlaceholderAndLoadHandler kMUPlaceHorizontalMarginSpacing "
	"kMUPlaceHorizontalStackSpacing kMUPlacePlatterPadding kMUPlaceSystemSpacing kRichPreviewSnapshotSize "
	"MUBendableGrabberViewDefaultHeight MUBendableGrabberViewDefaultMaximumAngle MUBendableGrabberViewDefaultWidth "
	"MUHTMLStringForAnnotatedSnapshotImageWithMapItems MUPlacePlatterCornerRadius "
	"MUPlaceSectionHeaderAccessoryButtonFont MUPlaceSectionHeaderFont "
	"MUPlaceSectionHeaderLeadingSpacingForInitialOffset MURegisterForButtonShapeEnablementChanges "
	"MapsUIConfig_EnhancedPlaceHeaderLogoEndTransition MapsUIConfig_EnhancedPlaceHeaderLogoStartTransition "
	"MapsUIConfig_ExtraRouteSharingOptionsEnabled MapsUIConfig_FlexiblePlacecardAllowInFirstParty "
	"MapsUIConfig_FlexiblePlacecardAllowInMaps MapsUIConfig_FlexiblePlacecardAllowInThirdParty "
	"MapsUIConfig_FlexiblePlacecardAXIDEnabled MapsUIConfig_FlexiblePlacecardAXIDURL "
	"MapsUIConfig_FlexiblePlacecardDebugPanelEnabled MapsUIConfig_FlexiblePlacecardDebugPanelURL "
	"MapsUIConfig_FlexiblePlacecardDisableBuiltInBundleFallback "
	"MapsUIConfig_FlexiblePlacecardForceToFallbackBuiltInBundle MapsUIConfig_FlexiblePlacecardShowDebugIndicator "
	"MapsUIConfig_ForceSeparatorPlacecardStyle "
	"MapsUIConfig_MakeRatingScoreAndCallToActionRibbonItemsMutuallyExclusive MapsUIConfig_StubPlacecard ";

static void *framework;
static int failures;

static void expect(BOOL right, const char *what)
{
	if (right) return;
	printf("FAIL: %s\n", what);
	failures++;
}

static void same(NSString *text, NSString *expected, const char *what)
{
	if ([text isEqualToString:expected]) return;
	printf("FAIL: %s is %s\n", what, text ? [text UTF8String] : "nil");
	failures++;
}

static NSArray *words(const char *text)
{
	return [[NSString stringWithUTF8String:text] componentsSeparatedByString:@" "];
}

static void testNames(void)
{
	for (size_t i = 0; i < sizeof(classes) / sizeof(classes[0]); i++) {
		for (NSString *each in words(classes[i][1])) {
			if (![each length]) continue;
			// Maps links to the symbol, a registered class is not enough.
			Class class = (Class)dlsym(framework, [[@"OBJC_CLASS_$_" stringByAppendingString:each] UTF8String]);
			expect(class && !strcmp(class_getName(class_getSuperclass(class)), classes[i][0]), [each UTF8String]);
#ifdef DARLING
			// The classes are stubs here: a message that nobody implements gives nil.
			expect(class && ![class performSelector:@selector(darlingTestMessage)], [each UTF8String]);
#endif
		}
	}
	for (NSString *each in words(symbols)) expect(![each length] || dlsym(framework, [each UTF8String]), [each UTF8String]);
	for (NSString *each in words(texts)) {
		if (![each length]) continue;
		NSString **text = dlsym(framework, [each UTF8String]);
		same(text ? *text : nil, each, [each UTF8String]);
	}
#ifdef DARLING
	// An object of each kind: a model, a view, a label, a button, a scroll view, views of MapKit and a view controller
	for (NSString *each in words("MUPlaceHeaderViewModel MUBlurView MUFadingLabel MUPhotoOptionsMenuButton MUScrollableStackView "
		"MUGradientView MUButtonCellRowView MUPlaceViewController")) {
		NSObject *object = [[[NSClassFromString(each) alloc] init] autorelease];
		expect(object && ![object performSelector:@selector(darlingTestMessage)], [each UTF8String]);
	}
#endif
}

static void testSizes(void)
{
	static const struct { const char *name; double value; } sizes[] = { { "kMUPlaceHorizontalMarginSpacing", 20 }, { "kMUPlacePlatterPadding", 16 },
		{ "kMUPlaceSystemSpacing", 8 }, { "MUBendableGrabberViewDefaultHeight", 5 }, { "MUBendableGrabberViewDefaultWidth", 56 },
		{ "MUBendableGrabberViewDefaultMaximumAngle", 0.31830988618379069 } };
	for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
		const CGFloat *size = dlsym(framework, sizes[i].name);
		expect(size && *size == sizes[i].value, sizes[i].name);
	}
	const CGSize *snapshot = dlsym(framework, "kRichPreviewSnapshotSize");
	expect(snapshot && snapshot->width == 300 && snapshot->height == 300, "kRichPreviewSnapshotSize");

	CGFloat (*stack)(BOOL) = CALL(CGFloat, kMUPlaceHorizontalStackSpacing, BOOL);
	expect(stack(NO) == 8 && stack(YES) == 10, "stack spacing");
	CGFloat (*leading)(CGFloat) = CALL(CGFloat, MUPlaceSectionHeaderLeadingSpacingForInitialOffset, CGFloat);
	expect(leading(0) == 4 && leading(-3.5) == 0.5 && leading(20) == 24, "leading spacing");
}

@interface Environment : NSObject
@property (retain) id traitCollection;
@end
@implementation Environment
@synthesize traitCollection;
- (void)dealloc
{
	[traitCollection release];
	[super dealloc];
}
@end

static void testRadiusAndFonts(void)
{
	CGFloat (*radius)(id) = CALL(CGFloat, MUPlacePlatterCornerRadius, id);
	expect(radius(nil) == 26, "radius without an environment");
	for (NSInteger idiom = -1; idiom < 9; idiom++) {
		Environment *environment = [[[Environment alloc] init] autorelease];
		environment.traitCollection = [NSClassFromString(@"UITraitCollection") traitCollectionWithUserInterfaceIdiom:idiom];
		CGFloat expected = idiom == 3 ? 10 : idiom == 5 ? 12 / 0.77 : idiom == 6 ? 16 : 26;
		if (fabs(radius(environment) - expected) < 1e-9) continue;
		printf("FAIL: radius for the idiom %ld is %g\n", (long)idiom, radius(environment));
		failures++;
	}
	id header = CALL(id, MUPlaceSectionHeaderFont, void)(), button = CALL(id, MUPlaceSectionHeaderAccessoryButtonFont, void)();
	expect([header pointSize] == 20, "header font");
	expect([button pointSize] == 15, "button font");
	// Semibold and regular
	expect(![[header fontName] isEqualToString:[button fontName]], "the header font has the weight of the button font");
}

static void testHTML(void)
{
	NSString *(*link)(NSURL *, NSString *) = CALL(NSString *, HTMLStringForURLWithLabel, NSURL *, NSString *);
	NSURL *url = [NSURL URLWithString:@"https://example.com/a?b=1&c='2'"];
	same(link(url, @"Label"), @"<a href=\"https://example.com/a?b=1&c='2'\">Label</a>", "link");
	NSString *unnamed = link(url, nil);
	expect([unnamed hasPrefix:@"<a href=\"https://example.com/a?b=1&c='2'\">"] && [unnamed hasSuffix:@"</a>"], "link without a label");
#ifdef DARLING
	// Darling's own wording
	expect([unnamed hasSuffix:@">Show on the map</a>"], "label of a link without a label");
#endif
	same(link(url, @""), @"<a href=\"https://example.com/a?b=1&c='2'\"></a>", "link with an empty label");
	url = [NSURL URLWithString:@"b" relativeToURL:[NSURL URLWithString:@"https://example.com/a/"]];
	same(link(url, @"a<b>&\"c\" 'd' &amp; \u2013 \u2014"), @"<a href=\"https://example.com/a/b\">a&lt;b&gt;&amp;&quot;c&quot; &#39;d&#39; &amp;amp; \u2013 &mdash;</a>", "label with signs");
	same(link(url, @"1\n2\n\n3\r\n4\r5\t6\v7\f8\u20289\u20290"), @"<a href=\"https://example.com/a/b\">1<br>2<br><br>3<br><br>4<br>5\t6<br>7<br>8<br>9<br>0</a>", "label with lines");

	same(link(url, [NSString stringWithFormat:@"1%C2", (unichar)0x85]), @"<a href=\"https://example.com/a/b\">1<br>2</a>", "label with U+0085");

	NSString *(*body)(NSString *, ...) = CALL(NSString *, HTMLBodyWrapperStringWithFormat, NSString *, ...);
	same(body(@"%@ and %d <b>", @"x&y", 5), @"<html><head><meta charset=\"utf-8\" /></head><body>x&y and 5 <b></body></html>", "body");
}

@interface Observer : NSObject {
@public
	int count;
	BOOL right;
}
@end
@implementation Observer
- (void)changed:(NSNotification *)notification
{
	count++;
	right = [[notification name] isEqualToString:@"UIAccessibilityButtonShapesEnabledStatusDidChangeNotification"];
}
@end

static void testButtonShapes(void)
{
	Observer *observer = [[[Observer alloc] init] autorelease];
	CALL(void, MURegisterForButtonShapeEnablementChanges, id, SEL)(observer, @selector(changed:));
	NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
	[center postNotificationName:@"UIAccessibilityReduceMotionStatusDidChangeNotification" object:nil];
	expect(observer->count == 0, "notification of another setting");
	[center postNotificationName:@"UIAccessibilityButtonShapesEnabledStatusDidChangeNotification" object:nil];
	[center postNotificationName:@"UIAccessibilityButtonShapesEnabledStatusDidChangeNotification" object:@"object"];
	expect(observer->count == 2 && observer->right, "notification of button shapes");
	[center removeObserver:observer];
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	setvbuf(stdout, NULL, _IOLBF, 0);

	framework = dlopen("/System/iOSSupport/System/Library/PrivateFrameworks/MapsUI.framework/MapsUI", RTLD_NOW);
	if (!framework) {
		printf("FAIL: %s\nFAILED\n", dlerror());
		return 1;
	}
	testNames();
	testSizes();
	testRadiusAndFonts();
	testHTML();
	testButtonShapes();
	puts(failures ? "FAILED" : "PASS");
	[pool drain];
	return failures != 0;
}
