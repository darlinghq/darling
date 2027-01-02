// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <UIKit/UIKit.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

#pragma mark Functions

// The answer of a Mac to a Mac Catalyst program
EXPORT BOOL HUIsPhoneIdiom(void)
{
	return NO;
}

// Stub: there are no images. macOS also gives nil for an unknown name.
EXPORT UIImage *HUImageNamed(NSString *name)
{
	NSLog(@"STUB: HUImageNamed has no image %@", name);
	return nil;
}

// Stub: there are no translations. As on macOS an unknown key is its own text, and nil gives an empty one.
EXPORT NSString *HULocalizedString(NSString *key)
{
	NSLog(@"STUB: HULocalizedString has no translation for %@", key);
	return key ?: @"";
}

// The text is our own. The states are not known.
// GUESS: numbers above 7 have a text too, they were not measured.
EXPORT NSString *HUStringFromIncomingInvitationResponseControllerState(NSUInteger state)
{
	return [NSString stringWithFormat:@"invitation response state %lu", (unsigned long)state];
}

// Size classes of a view; what they are called is not known. No size gave 6.
// GUESS: the limits of the height include fractions like those of the width, only whole heights were measured.
EXPORT NSInteger HUViewSizeSubclassForViewSize(CGSize size)
{
	if (size.width <= 320) return 0;
	if (size.width <= 375) return 1;
	if (size.width <= 438) return 2;
	if (size.width <= 640) return 3;
	if (size.width <= 768) return 4;
	if (size.width < 1024) return 5;
	if (size.width <= 1112) return size.height <= 768 ? 7 : size.height <= 834 ? 8 : 9;
	return 10;
}


#pragma mark Texts

EXPORT NSString *const HUTileCellTappableAreaStateToggleButton = @"HUTileCellTappableAreaStateToggleButton";
EXPORT NSString *const HUViewControllerClassIdentifierServiceLikeItemDetails = @"serviceLikeItemDetails";
EXPORT NSString *const OnboardingDisplayOption_OnboardingFromUserInput = @"OnboardingDisplayOption_OnboardingFromUserInput";
EXPORT NSString *const OnboardingDisplayOption_ShowSwitchHomeScreen = @"OnboardingDisplayOption_ShowSwitchHomeScreen";

#pragma mark Classes

@interface HFItemManager : NSObject
@end

@interface HFItemProvider : NSObject
@end

@interface HFStaticItem : NSObject
@end

@interface OBTableWelcomeController : UIViewController
@end

@interface OBWelcomeController : UIViewController
@end

// Stubs: the methods are not known.
DARLING_STUB_CLASS_OF(HUAboutResidentDeviceViewController, UIViewController)
DARLING_STUB_CLASS_OF(HUItemTableOBWelcomeController, OBWelcomeController)
DARLING_STUB_SUBCLASS(HUAddGuestViewController, HUItemTableOBWelcomeController)
DARLING_STUB_CLASS_OF(HUAddPersonRoleViewController, OBTableWelcomeController)
DARLING_STUB_CLASS_OF(HUButtonCell, UITableViewCell)
DARLING_STUB_SUBCLASS(HUCCFavoriteActionSetItemProvider, HFItemProvider)
DARLING_STUB_CLASS_OF(HUCollectionViewController, UICollectionViewController)
DARLING_STUB_CLASS_OF(HUColoredButton, UIButton)
DARLING_STUB_SUBCLASS(HUItemCollectionViewController, HUCollectionViewController)
DARLING_STUB_SUBCLASS(HUControllableItemCollectionViewController, HUItemCollectionViewController)
DARLING_STUB_SUBCLASS(HUDashboardItemManager, HFItemManager)
DARLING_STUB_CLASS_OF(HUDashboardNavigationController, UINavigationController)
DARLING_STUB_SUBCLASS(HUDashboardViewController, HUControllableItemCollectionViewController)
DARLING_STUB_CLASS_OF(HUTableViewController, UITableViewController)
DARLING_STUB_SUBCLASS(HUItemTableViewController, HUTableViewController)
DARLING_STUB_SUBCLASS(HUEditLocationViewController, HUItemTableViewController)
DARLING_STUB_SUBCLASS(HUEditRoomViewController, HUItemCollectionViewController)
DARLING_STUB_CLASS_OF(HUEditableTextCell, UITableViewCell)
DARLING_STUB_CLASS(HUHomeEnergyWrapper)
DARLING_STUB_CLASS(HUHomeFeatureOnboardingUtilities)
DARLING_STUB_CLASS(HUHomeHubsAndBridgesHelper)
DARLING_STUB_CLASS(HUHomeUIServiceLaunchUserInfo)
DARLING_STUB_CLASS_OF(HUIconCell, UITableViewCell)
DARLING_STUB_CLASS(HUIncomingInvitationResponseController)
DARLING_STUB_CLASS_OF(HUIncomingInvitationTableViewCell, UITableViewCell)
DARLING_STUB_SUBCLASS(HUInstructionsItem, HFStaticItem)
DARLING_STUB_CLASS(HUInvitationHelper)
DARLING_STUB_CLASS(HUMenuToolbarManager)
DARLING_STUB_CLASS(HUNamedWallpaperFactory)
DARLING_STUB_CLASS(HUPocketButtonDescriptor)
DARLING_STUB_CLASS_OF(HUPocketButtonViewController, UIViewController)
DARLING_STUB_CLASS_OF(HUPocketedContainerViewController, UIViewController)
DARLING_STUB_CLASS(HUPreloadedTransitionController)
DARLING_STUB_CLASS(HUProcessedWallpaperFactory)
DARLING_STUB_SUBCLASS(HUSceneActionEditorViewController, HUItemTableViewController)
DARLING_STUB_CLASS(HUSceneUtilities)
DARLING_STUB_SUBCLASS(HUServiceDetailsViewController, HUItemTableViewController)
DARLING_STUB_CLASS(HUSideBarWindowToolbarController)
DARLING_STUB_CLASS(HUSideBarWindowToolbarManager)
DARLING_STUB_CLASS_OF(HUSwitchCell, UITableViewCell)
DARLING_STUB_CLASS_OF(HUTableViewDiffableDataSource, UITableViewDiffableDataSource)
DARLING_STUB_CLASS(HUTipsManager)
DARLING_STUB_SUBCLASS(HUTitleValueCell, HUIconCell)
DARLING_STUB_CLASS_OF(HUTopContentOBWelcomeController, OBWelcomeController)
DARLING_STUB_CLASS(HUTriggerBuilderContext)
DARLING_STUB_SUBCLASS(HUTriggerItemProvider, HFItemProvider)
DARLING_STUB_SUBCLASS(HUTriggerListViewController, HUItemTableViewController)
DARLING_STUB_SUBCLASS(HUTriggerSummaryViewController, HUItemTableViewController)
DARLING_STUB_CLASS(HUViewControllerRegistry)
DARLING_STUB_CLASS_OF(HUViewControllerTableViewCell, UITableViewCell)
DARLING_STUB_CLASS_OF(HUWallpaperEditingViewController, UIViewController)
DARLING_STUB_CLASS_OF(HUWallpaperPickerInlineViewController, UICollectionViewController)
DARLING_STUB_SUBCLASS(HUWallpaperPickerViewController, HUTableViewController)
DARLING_STUB_CLASS_OF(HUWallpaperThumbnailCell, UITableViewCell)
DARLING_STUB_CLASS_OF(HUWallpaperView, UIImageView)

// Home sends this initializer when it starts, and its window was black while the answer was nil. That this view is
// what should cover the black one is inferred from that and from its name, not seen. Without HomeKit there is
// nothing to put on it, so it says so. The argument types are a GUESS from the selector's name.
@implementation HUWallpaperView (DarlingUnavailable)

- (instancetype)initWithFrame:(CGRect)frame parentViewController:(UIViewController *)parent
{
	if ((self = [self initWithFrame:frame])) {
		self.backgroundColor = [UIColor systemBackgroundColor];
		self.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
		UILabel *label = [[UILabel alloc] initWithFrame:self.bounds];
		label.text = @"Home is not available in Darling.";
		label.textColor = [UIColor labelColor];
		label.textAlignment = NSTextAlignmentCenter;
		label.numberOfLines = 0;
		label.autoresizingMask = self.autoresizingMask;
		[self addSubview:label];
		[label release];
	}
	return self;
}

@end

/* QUIRK: private +[UIColor hf_keyColor] returns systemOrangeColor.
 * Evidence: Darling arm64 runtime observation (macOS 26 binary, no shared cache;
 * not yet directly measured on macOS 26). Category placement (HomeUI vs Home) and
 * color value are GUESS; tested by homeui_framework (testCategories). */
@implementation UIColor (HFAdditions)

+ (UIColor *)hf_keyColor
{
	return [UIColor systemOrangeColor];
}

@end

#pragma mark Methods

// Stubs for class methods and initializers that the Home application sends. There is no home data and no
// toolbar here.

#define LOG_STUB_ONCE(what) do { \
	static dispatch_once_t once; \
	const char *method = __func__; \
	dispatch_once(&once, ^{ NSLog(@"STUB: %s %s", method, what); }); \
} while (0)

// The one object of the class. It answers every other message like its class does.
#define SHARED_OBJECT(class, selector) \
	@implementation class (Shared) \
	+ (instancetype)selector \
	{ \
		LOG_STUB_ONCE("gives an object that does nothing"); \
		return DarlingStubSharedObject(self); \
	} \
	@end

SHARED_OBJECT(HUSideBarWindowToolbarManager, sharedToolbarManager)
SHARED_OBJECT(HUTipsManager, sharedManager)
SHARED_OBJECT(HUViewControllerRegistry, sharedInstance)

@implementation HUDashboardViewController (Methods)
// GUESS: a class method. nil and not void, so that a caller that reads a result gets none.
+ (id)prefetchState
{
	LOG_STUB_ONCE("fetches nothing");
	return nil;
}
@end

@implementation HUMenuToolbarManager (Methods)
// The argument is not kept and no menu or toolbar is changed.
- (instancetype)initWithAppNavigator:(id)navigator
{
	LOG_STUB_ONCE("manages nothing");
	return [super init];
}
@end

@implementation HUSideBarWindowToolbarController (Methods)
// The arguments are not kept and no toolbar is installed.
- (instancetype)initWithWindowTitleBar:(id)titleBar appNavigator:(id)navigator windowScene:(id)scene
{
	LOG_STUB_ONCE("installs no toolbar");
	return [super init];
}
@end
