// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names, texts and functions of the private HomeUI framework that the Home application imports, as on macOS 26,
// and the stubs of ours for methods that it sends.
// On a Mac: clang -fno-objc-arc -target x86_64-apple-ios26.0-macabi -isysroot "$(xcrun --show-sdk-path)"
// homeui_framework.m -framework Foundation
// CFLAGS: -framework Foundation

#import <Foundation/Foundation.h>
#include <CoreGraphics/CGGeometry.h>
#include <dlfcn.h>
#include <math.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

// For a framework of ours that was built on a Mac: ROOT is its folder.
#ifndef ROOT
#define ROOT ""
#endif

// Classes and their superclasses
static const char *const classes[][2] = {
	{ "HUAboutResidentDeviceViewController", "UIViewController" },
	{ "HUItemTableOBWelcomeController", "OBWelcomeController" },
	{ "HUAddGuestViewController", "HUItemTableOBWelcomeController" },
	{ "HUAddPersonRoleViewController", "OBTableWelcomeController" },
	{ "HUButtonCell", "UITableViewCell" },
	{ "HUCCFavoriteActionSetItemProvider", "HFItemProvider" },
	{ "HUCollectionViewController", "UICollectionViewController" },
	{ "HUColoredButton", "UIButton" },
	{ "HUItemCollectionViewController", "HUCollectionViewController" },
	{ "HUControllableItemCollectionViewController", "HUItemCollectionViewController" },
	{ "HUDashboardItemManager", "HFItemManager" },
	{ "HUDashboardNavigationController", "UINavigationController" },
	{ "HUDashboardViewController", "HUControllableItemCollectionViewController" },
	{ "HUTableViewController", "UITableViewController" },
	{ "HUItemTableViewController", "HUTableViewController" },
	{ "HUEditLocationViewController", "HUItemTableViewController" },
	{ "HUEditRoomViewController", "HUItemCollectionViewController" },
	{ "HUEditableTextCell", "UITableViewCell" },
	{ "HUHomeEnergyWrapper", "NSObject" },
	{ "HUHomeFeatureOnboardingUtilities", "NSObject" },
	{ "HUHomeHubsAndBridgesHelper", "NSObject" },
	{ "HUHomeUIServiceLaunchUserInfo", "NSObject" },
	{ "HUIconCell", "UITableViewCell" },
	{ "HUIncomingInvitationResponseController", "NSObject" },
	{ "HUIncomingInvitationTableViewCell", "UITableViewCell" },
	{ "HUInstructionsItem", "HFStaticItem" },
	{ "HUInvitationHelper", "NSObject" },
	{ "HUMenuToolbarManager", "NSObject" },
	{ "HUNamedWallpaperFactory", "NSObject" },
	{ "HUPocketButtonDescriptor", "NSObject" },
	{ "HUPocketButtonViewController", "UIViewController" },
	{ "HUPocketedContainerViewController", "UIViewController" },
	{ "HUPreloadedTransitionController", "NSObject" },
	{ "HUProcessedWallpaperFactory", "NSObject" },
	{ "HUSceneActionEditorViewController", "HUItemTableViewController" },
	{ "HUSceneUtilities", "NSObject" },
	{ "HUServiceDetailsViewController", "HUItemTableViewController" },
	{ "HUSideBarWindowToolbarController", "NSObject" },
	{ "HUSideBarWindowToolbarManager", "NSObject" },
	{ "HUSwitchCell", "UITableViewCell" },
	{ "HUTableViewDiffableDataSource", "UITableViewDiffableDataSource" },
	{ "HUTipsManager", "NSObject" },
	{ "HUTitleValueCell", "HUIconCell" },
	{ "HUTopContentOBWelcomeController", "OBWelcomeController" },
	{ "HUTriggerBuilderContext", "NSObject" },
	{ "HUTriggerItemProvider", "HFItemProvider" },
	{ "HUTriggerListViewController", "HUItemTableViewController" },
	{ "HUTriggerSummaryViewController", "HUItemTableViewController" },
	{ "HUViewControllerRegistry", "NSObject" },
	{ "HUViewControllerTableViewCell", "UITableViewCell" },
	{ "HUWallpaperEditingViewController", "UIViewController" },
	{ "HUWallpaperPickerInlineViewController", "UICollectionViewController" },
	{ "HUWallpaperPickerViewController", "HUTableViewController" },
	{ "HUWallpaperThumbnailCell", "UITableViewCell" },
	{ "HUWallpaperView", "UIImageView" },
};

static const char *const texts[][2] = {
	{ "HUTileCellTappableAreaStateToggleButton", "HUTileCellTappableAreaStateToggleButton" },
	{ "HUViewControllerClassIdentifierServiceLikeItemDetails", "serviceLikeItemDetails" },
	{ "OnboardingDisplayOption_OnboardingFromUserInput", "OnboardingDisplayOption_OnboardingFromUserInput" },
	{ "OnboardingDisplayOption_ShowSwitchHomeScreen", "OnboardingDisplayOption_ShowSwitchHomeScreen" },
};

static int failures;
static void *handle;

static void expect(BOOL condition, const char *what)
{
	if (condition) return;
	printf("FAIL: %s\n", what);
	failures++;
}

static void *find(const char *name)
{
	void *address = dlsym(handle, name);
	expect(address != NULL, name);
	return address;
}

static void testNames(void)
{
	for (size_t i = 0; i < sizeof(classes) / sizeof(*classes); i++) {
		Class class = objc_getClass(classes[i][0]);
		expect(class && !strcmp(class_getName(class_getSuperclass(class)), classes[i][1]), classes[i][0]);
#ifdef DARLING
		// The classes are stubs here: a message that nobody implements gives nil.
		Class stub = dlsym(handle, [[NSString stringWithFormat:@"OBJC_CLASS_$_%s", classes[i][0]] UTF8String]);
		expect(stub && ![stub performSelector:@selector(darlingTestMessage)], classes[i][0]);
#endif
	}
	for (size_t i = 0; i < sizeof(texts) / sizeof(*texts); i++) {
		NSString *const *text = find(texts[i][0]);
		if (text) expect([*text isEqualToString:[NSString stringWithUTF8String:texts[i][1]]], texts[i][0]);
	}
}

static void testFunctions(void)
{
	BOOL (*phone)(void) = find("HUIsPhoneIdiom");
	if (phone) expect(!phone(), "HUIsPhoneIdiom");
	id (*image)(NSString *) = find("HUImageNamed");
	if (image) expect(!image(@"org.darlinghq.unknown") && !image(nil), "HUImageNamed of an unknown name");
	NSString *(*localized)(NSString *) = find("HULocalizedString");
	if (localized) expect([localized(@"org.darlinghq.unknown") isEqualToString:@"org.darlinghq.unknown"] && [localized(nil) isEqualToString:@""], "HULocalizedString");
	NSString *(*describe)(NSUInteger) = find("HUStringFromIncomingInvitationResponseControllerState");
	for (NSUInteger state = 0; describe && state < 8; state++) expect([describe(state) length] > 0, "HUStringFromIncomingInvitationResponseControllerState");
}

static void testSizes(void)
{
	static const struct {
		CGSize size;
		NSInteger answer;
	} sizes[] = {
		{ { -5, 10 }, 0 }, { { 320, 480 }, 0 }, { { 320.25, 480 }, 1 }, { { 375, 667 }, 1 }, { { 375.25, 667 }, 2 },
		{ { 438, 900 }, 2 }, { { 438.25, 900 }, 3 }, { { 640, 0 }, 3 }, { { 640.25, 0 }, 4 }, { { 768, 1024 }, 4 },
		{ { 768.25, 1024 }, 5 }, { { 1023.75, 5000 }, 5 }, { { 1024, 768 }, 7 }, { { 1024, 769 }, 8 }, { { 1112, 834 }, 8 },
		{ { 1112, 835 }, 9 }, { { 1112.25, 834 }, 10 }, { { 3000, 0 }, 10 },
		{ { NAN, 10 }, 10 }, { { INFINITY, INFINITY }, 10 },
	};
	NSInteger (*class)(CGSize) = find("HUViewSizeSubclassForViewSize");
	for (size_t i = 0; class && i < sizeof(sizes) / sizeof(*sizes); i++) {
		NSInteger answer = class(sizes[i].size);
		if (answer != sizes[i].answer) printf("%g x %g: %ld\n", sizes[i].size.width, sizes[i].size.height, (long)answer);
		expect(answer == sizes[i].answer, "HUViewSizeSubclassForViewSize");
	}
}

#ifdef DARLING
// Not yet directly measured on macOS 26; verifies HomeUI attaches +[UIColor hf_keyColor] and returns a UIColor.
static void testCategories(void)
{
	Class colorClass = objc_getClass("UIColor");
	SEL sel = sel_registerName("hf_keyColor");
	Method m = colorClass ? class_getClassMethod(colorClass, sel) : NULL;
	expect(m != NULL && [colorClass respondsToSelector:sel], "UIColor respondsToSelector:hf_keyColor");
	if (m) {
		Dl_info info = { 0 };
		expect(dladdr((const void *)method_getImplementation(m), &info) && info.dli_fname && strstr(info.dli_fname, "HomeUI.framework/"),
			"UIColor hf_keyColor IMP originates from HomeUI");
		id keyColor = [colorClass performSelector:sel];
		expect(keyColor != nil && [keyColor isKindOfClass:colorClass], "UIColor hf_keyColor returns UIColor");
	}
}
#endif

#ifdef DARLING
// Ours only: the view that Home puts behind its window says that Home is not available.
@interface NSObject (HomeUITest)
- (id)initWithFrame:(CGRect)frame parentViewController:(id)parent;
- (id)backgroundColor;
- (NSArray *)subviews;
- (NSString *)text;
- (CGRect)frame;
- (void)setFrame:(CGRect)frame;
+ (id)traitCollectionWithUserInterfaceStyle:(NSInteger)style;
- (id)resolvedColorWithTraitCollection:(id)traits;
- (BOOL)getRed:(CGFloat *)red green:(CGFloat *)green blue:(CGFloat *)blue alpha:(CGFloat *)alpha;
@end

static void testUnavailable(void)
{
	// from a zero frame, as a caller that lays out later would make it
	id view = [[objc_getClass("HUWallpaperView") alloc] initWithFrame:CGRectMake(0, 0, 0, 0) parentViewController:nil];
	expect(view != nil && [view backgroundColor] != nil && [[view subviews] count] == 1, "HUWallpaperView is a view with a colour and a label");
	id label = [[view subviews] firstObject];
	expect([[label text] isEqualToString:@"Home is not available in Darling."], "HUWallpaperView text");
	[view setFrame:CGRectMake(0, 0, 800, 600)];
	CGRect frame = [label frame];
	expect(frame.origin.x == 0 && frame.origin.y == 0 && frame.size.width == 800 && frame.size.height == 600, "HUWallpaperView label fills the view after a resize");
	// UIUserInterfaceStyleLight and Dark
	CGFloat red[2] = { -1, -1 }, green, blue, alpha;
	for (int i = 0; i < 2; i++) {
		id traits = [objc_getClass("UITraitCollection") traitCollectionWithUserInterfaceStyle:i + 1];
		expect([[[view backgroundColor] resolvedColorWithTraitCollection:traits] getRed:&red[i] green:&green blue:&blue alpha:&alpha] && alpha == 1,
		    "HUWallpaperView background is opaque");
	}
	expect(red[0] > red[1], "HUWallpaperView background follows the style");
	[view release];
}
#endif

#ifdef DARLING
// Stubs of ours: macOS answers these with objects that work.
static void testStubMethods(void)
{
	static const char *const shared[][2] = {
		{ "HUSideBarWindowToolbarManager", "sharedToolbarManager" },
		{ "HUTipsManager", "sharedManager" },
		{ "HUViewControllerRegistry", "sharedInstance" },
	};
	// Forwarding would answer a missing method with 0, so look for the methods themselves.
	for (size_t i = 0; i < sizeof(shared) / sizeof(*shared); i++) {
		Class class = objc_getClass(shared[i][0]);
		SEL selector = sel_registerName(shared[i][1]);
		expect(class_getClassMethod(class, selector) != NULL, shared[i][0]);
		id object = [class performSelector:selector];
		expect([object isMemberOfClass:class] && [class performSelector:selector] == object, shared[i][0]);
		expect(![object performSelector:@selector(darlingTestMessage)], shared[i][0]);
	}
	Class dashboard = objc_getClass("HUDashboardViewController");
	SEL prefetch = sel_registerName("prefetchState");
	expect(class_getClassMethod(dashboard, prefetch) != NULL, "prefetchState");
	expect(![dashboard performSelector:prefetch], "prefetchState gives nil");

	Class menu = objc_getClass("HUMenuToolbarManager");
	SEL initMenu = sel_registerName("initWithAppNavigator:");
	expect(class_getInstanceMethod(menu, initMenu) != NULL, "initWithAppNavigator:");
	id made = [[menu alloc] performSelector:initMenu withObject:nil];
	expect([made isMemberOfClass:menu], "initWithAppNavigator:");
	[made release];

	Class sidebar = objc_getClass("HUSideBarWindowToolbarController");
	SEL initSidebar = sel_registerName("initWithWindowTitleBar:appNavigator:windowScene:");
	expect(class_getInstanceMethod(sidebar, initSidebar) != NULL, "initWithWindowTitleBar:appNavigator:windowScene:");
	id (*send)(id, SEL, id, id, id) = (id (*)(id, SEL, id, id, id))objc_msgSend;
	made = send([sidebar alloc], initSidebar, nil, nil, nil);
	expect([made isMemberOfClass:sidebar], "initWithWindowTitleBar:appNavigator:windowScene:");
	[made release];
}
#endif

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		handle = dlopen(ROOT "/System/iOSSupport/System/Library/PrivateFrameworks/HomeUI.framework/HomeUI", RTLD_NOW);
		if (!handle) {
			printf("FAIL: %s\nFAILED\n", dlerror());
			return 1;
		}
		testNames();
		testFunctions();
		testSizes();
#ifdef DARLING
		testCategories();
		testUnavailable();
		testStubMethods();
#endif
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
