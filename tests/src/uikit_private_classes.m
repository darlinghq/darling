// CFLAGS: -Isrc/frameworks/UIKit/include -framework Foundation -framework CoreGraphics
/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/
/* The private UIKit classes that Apple's applications import: they exist, have the superclasses and show
 * the behaviour that macOS 26.7.3 has.  Needs no window server. */
#import <UIKit/UIKit.h>
#import <objc/message.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>

static int failures;
#define CHECK(condition) do { if (!(condition)) { printf("FAIL line %d: %s\n", __LINE__, #condition); failures++; } } while (0)

static const char *const chains[] = {
	"_UIContentUnavailableView UIView",
	"_UIPortalView UIView",
	"_UIVisualEffectBackdropView _UIVisualEffectSubview UIView",
	"_UICollectionViewListCell UICollectionViewListCell UICollectionViewCell UICollectionReusableView UIView",
	"_UINavigationBarPalette UIView",
	"_UINavigationBarTitleView UIView",
	"_UIFormSheetPresentationController _UISheetPresentationController UISheetPresentationController UIPresentationController NSObject",
	"_UISheetAnimationController NSObject",
	"_UITabElement _UITab UITab NSObject",
	"UITableViewCellLayoutManager NSObject",
	"UIContentSizeCategoryPreference NSObject",
	"UIOpenURLAction UISOpenURLAction BSAction NSObject",
	"UIApplicationRotationFollowingController UIViewController",
	"_UIBackdropView UIView",
	"_UIBackdropViewSettings NSObject",
	"_UIBackgroundExtensionView UIBackgroundExtensionView UIView",
	"_UIBackgroundViewConfiguration NSObject",
	"_UIBlurThroughEffect _UICoreUIEffect UIBlurEffect UIVisualEffect NSObject",
	"_UICellAccessoryConfigurationCheckmark _UICellAccessoryConfiguration NSObject",
	"_UICellAccessoryConfigurationCustomView _UICellAccessoryConfiguration NSObject",
	"_UICellAccessoryConfigurationInsert _UICellAccessoryConfiguration NSObject",
	"_UICellAccessoryConfigurationOutlineDisclosure _UICellAccessoryConfiguration NSObject",
	"_UICollectionViewListLayoutSection NSCollectionLayoutSection NSObject",
	"_UICollectionViewListLayoutSectionConfiguration NSObject",
	"_UIContextualMenuGestureRecognizer UIGestureRecognizer NSObject",
	"UICustomViewMenuElement UIMenuElement NSObject",
	"UIFocusRingManager NSObject",
	"_UIGrabber UIControl UIView",
	"_UIImageSymbolConfiguration UIImageSymbolConfiguration UIImageConfiguration NSObject",
	"UIKeyboard UIView",
	"_UIPageCurl NSObject",
	"_UIScrollPocketCollectorInteraction NSObject",
	"_UIScrollPocketContainerInteraction NSObject",
	"_UIScrollPocketInteraction NSObject",
	"UIScrollTestParameters NSObject",
	"_UIScrollViewScrollIndicator UIView",
	"_UISearchSuggestionItemGroup NSObject",
	"_UISheetDetent UISheetPresentationControllerDetent NSObject",
	"_UISheetPresentationControllerAppearance NSObject",
	"_UISliderFluidConfiguration NSObject",
	"_UITabElementGroup _UITabElement",
	"_UITabSearchElement _UITabElement",
	"UITextEffectsWindow UIAutoRotatingWindow UIApplicationRotationFollowingWindow UIWindow UIView",
	"UITextTapRecognizer UITapGestureRecognizer UIGestureRecognizer NSObject",
	"_UITraitGlassElevationLevel NSObject",
	"UITransitionView UIView",
	"_UIViewControllerOneToOneTransitionContext _UIViewControllerTransitionContext NSObject",
	"_UIViewControllerTransition NSObject",
	"_UIViewGlass NSObject",
	"UIWKTextInteractionAssistant UITextInteractionAssistant NSObject",
};

/* What an application's own subclass needs at load time: the superclass, by name, and a working realization. */
static void checkChain(NSArray<NSString *> *names)
{
	Class cls = NSClassFromString(names[0]);
	if (cls == Nil) {
		printf("FAIL: no class %s\n", [names[0] UTF8String]);
		failures++;
		return;
	}
	for (NSUInteger i = 1; i < [names count]; i++) {
		cls = class_getSuperclass(cls);
		if (cls == Nil || strcmp(class_getName(cls), [names[i] UTF8String]) != 0) {
			printf("FAIL: %s: superclass %lu is %s, not %s\n", [names[0] UTF8String], (unsigned long)i,
			       cls != Nil ? class_getName(cls) : "none", [names[i] UTF8String]);
			failures++;
			return;
		}
	}
}

@interface NSObject (PrivateTab)
- (id)initWithIdentifier:(NSString *)identifier title:(NSString *)title image:(UIImage *)image;
- (NSInteger)_tabBarPlacement;
- (void)_setTabBarPlacement:(NSInteger)placement;
- (id)initWithIdentifier:(NSString *)identifier title:(NSString *)title image:(UIImage *)image children:(NSArray *)children;
+ (UITab *)_searchElement;
- (UITabBarControllerSidebar *)_uip_sidebar;
- (void)_uip_setPreferredSidebarMode:(NSInteger)mode;
- (NSString *)_identifier;
- (BOOL)allowsReordering;
- (void)_setAllowsReordering:(BOOL)allows;
- (NSInteger)sidebarAppearance;
- (void)_setSidebarAppearance:(NSInteger)appearance;
- (void)_setChildren:(NSArray *)children;
- (id)_delegate;
- (void)_setDelegate:(id)delegate;
- (void)_setEditable:(BOOL)editable;
- (id)_uip_tabElement;
- (void)_uip_setTabElement:(id)element;
- (BOOL)_allowsInteractivePopWhenNavigationBarHidden;
- (void)_setAllowsInteractivePopWhenNavigationBarHidden:(BOOL)allows;
@end

static BOOL raises(NSString *expected, void (^block)(void))
{
	@try {
		block();
	} @catch (NSException *exception) {
		return [[exception name] isEqualToString:expected];
	}
	return NO;
}

static UIView *view(NSString *name)
{
	return [[NSClassFromString(name) alloc] initWithFrame:CGRectMake(0, 0, 100, 50)];
}

int main(void)
{
	@autoreleasepool {
		/* UIKit is an iOSSupport framework, so it is not linked by default. */
		if (!dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW | RTLD_GLOBAL)) {
			printf("FAIL: dlopen: %s\n", dlerror());
			return 1;
		}
		for (size_t i = 0; i < sizeof(chains) / sizeof(chains[0]); i++)
			checkChain([@(chains[i]) componentsSeparatedByString:@" "]);

		for (NSString *name in @[@"_UIPortalView", @"_UIVisualEffectBackdropView", @"_UINavigationBarPalette",
		                         @"_UINavigationBarTitleView"]) {
			UIView *made = view(name);
			CHECK(made != nil && CGRectEqualToRect([made frame], CGRectMake(0, 0, 100, 50)));
			CHECK([made isUserInteractionEnabled] == ![name isEqualToString:@"_UIVisualEffectBackdropView"]);
			CHECK([[made subviews] count] == 0 && [made backgroundColor] == nil);
		}
		CHECK(view(@"_UICollectionViewListCell") != nil);
		CHECK([[view(@"_UIPortalView") layer] isKindOfClass:NSClassFromString(@"CAPortalLayer")]);
		CHECK([[view(@"_UIVisualEffectBackdropView") layer] isKindOfClass:NSClassFromString(@"CABackdropLayer")]);
		CHECK(raises(NSInternalInconsistencyException, ^{ view(@"_UIContentUnavailableView"); }));

		CHECK([[NSClassFromString(@"UITableViewCellLayoutManager") alloc] init] != nil);
		CHECK([[NSClassFromString(@"_UISheetAnimationController") alloc] init] != nil);
		CHECK([[NSClassFromString(@"_UITabElement") alloc] init] != nil);
		for (NSString *name in @[@"_UITabElement", @"_UITabElementGroup"]) {
			UIImage *image = [[NSClassFromString(@"UIImage") alloc] init];
			UITab *tab = [[NSClassFromString(name) alloc] initWithIdentifier:@"id" title:@"Title" image:image];
			CHECK([tab.identifier isEqual:@"id"] && [tab.title isEqual:@"Title"] && tab.image == image);
			CHECK(tab.viewController == nil && tab.parent == nil && !tab.isHidden);
			CHECK([[NSClassFromString(name) alloc] initWithIdentifier:nil title:nil image:nil] != nil);
			CHECK([tab _tabBarPlacement] == -1 && tab.preferredPlacement == UITabPlacementAutomatic);
			UITabPlacement placements[] = {UITabPlacementDefault, UITabPlacementPinned, UITabPlacementFixed,
			                               UITabPlacementMovable, UITabPlacementSidebarOnly, UITabPlacementOptional};
			for (NSInteger i = 0; i < 6; i++) {
				[tab _setTabBarPlacement:i];
				CHECK([tab _tabBarPlacement] == i && tab.preferredPlacement == placements[i]);
				tab.preferredPlacement = UITabPlacementAutomatic;
				CHECK([tab _tabBarPlacement] == -1);
				tab.preferredPlacement = placements[i];
				CHECK([tab _tabBarPlacement] == i);
			}
			for (NSNumber *other in @[@(-1), @6]) {
				tab.preferredPlacement = UITabPlacementPinned;
				[tab _setTabBarPlacement:other.integerValue];
				CHECK([tab _tabBarPlacement] == -1 && tab.preferredPlacement == UITabPlacementAutomatic);
			}
		}
		Class element = NSClassFromString(@"_UITabElement"), elementGroup = NSClassFromString(@"_UITabElementGroup");
		UITab *child = [[element alloc] initWithIdentifier:@"child" title:@"Child" image:nil];
		NSMutableArray *children = [NSMutableArray arrayWithObject:child];
		UITabGroup *group = [[elementGroup alloc] initWithIdentifier:@"id" title:@"Title" image:nil children:children];
		[children removeAllObjects];
		CHECK([group.identifier isEqual:@"id"] && [group.title isEqual:@"Title"] && group.preferredPlacement == UITabPlacementAutomatic);
		CHECK([group.children isEqual:@[child]] && child.parent == nil);
		CHECK([[(UITabGroup *)[[elementGroup alloc] initWithIdentifier:@"id" title:@"Title" image:nil] children] isEqual:@[]]);
		CHECK(raises(NSInternalInconsistencyException, ^{
			(void)[[elementGroup alloc] initWithIdentifier:@"id" title:@"Title" image:nil children:nil];
		}));
		CHECK([[group _identifier] isEqual:@"id"]);
		CHECK(![group allowsReordering] && [group sidebarAppearance] == 0 && [group _delegate] == nil);
		[group _setAllowsReordering:YES];
		[group _setSidebarAppearance:2];
		CHECK([group allowsReordering] && [group sidebarAppearance] == 2);
		UITab *second = [[element alloc] initWithIdentifier:@"second" title:@"Second" image:nil];
		children = [NSMutableArray arrayWithObjects:second, child, nil];
		[group _setChildren:children];
		[children removeAllObjects];
		CHECK([group.children count] == 2 && group.children[0] == second && second.parent == nil);
		CHECK(raises(NSInternalInconsistencyException, ^{ [group _setChildren:nil]; }));
		__weak id gone;
		@autoreleasepool {
			NSObject *delegate = [NSObject new];
			gone = delegate;
			[group _setDelegate:delegate];
			CHECK([group _delegate] == delegate);
		}
		CHECK(gone == nil && [group _delegate] == nil);
		UITab *search = [element _searchElement];
		CHECK([search isMemberOfClass:NSClassFromString(@"_UITabSearchElement")] && [element _searchElement] != search);
		CHECK([[elementGroup _searchElement] isMemberOfClass:[search class]]);
		CHECK([search.identifier isEqual:@"com.apple.UIKit.Search"] && [search.title isEqual:@"Search"]);
		CHECK(search.image != nil && search.image.isSymbolImage && search.viewController == nil);
		CHECK(search.preferredPlacement == UITabPlacementPinned);
		UITabBarController *tabs = [[NSClassFromString(@"UITabBarController") alloc] init];
		CHECK([tabs _uip_sidebar] != nil && [tabs _uip_sidebar] == tabs.sidebar);
		NSObject *sidebarDelegate = [NSObject new];
		[[tabs _uip_sidebar] _setDelegate:sidebarDelegate];
		CHECK((id)tabs.sidebar.delegate == sidebarDelegate);
		[[tabs _uip_sidebar] _setEditable:YES];
		UINavigationController *navigation = [[NSClassFromString(@"UINavigationController") alloc] init];
		CHECK(![navigation _allowsInteractivePopWhenNavigationBarHidden] && [navigation _uip_tabElement] == nil);
		[navigation _setAllowsInteractivePopWhenNavigationBarHidden:YES];
		CHECK([navigation _allowsInteractivePopWhenNavigationBarHidden]);
		UITabBarItem *item = navigation.tabBarItem;
		[navigation _uip_setTabElement:child];
		CHECK([navigation _uip_tabElement] == child && navigation.tab == nil && child.viewController == nil);
		CHECK(navigation.tabBarItem == item && [item.title isEqual:@"Child"] && item.image == nil);
		child.title = @"Changed";
		child.badgeValue = @"7";
		child.enabled = NO;
		child.image = search.image;
		CHECK([item.title isEqual:@"Changed"] && [item.badgeValue isEqual:@"7"] && !item.enabled && item.image != nil);
		item.badgeValue = @"5";
		child.title = @"Child";
		CHECK([item.title isEqual:@"Child"] && [item.badgeValue isEqual:@"5"] && [child.badgeValue isEqual:@"7"]);
		[navigation _uip_setTabElement:search];
		child.title = @"Old";
		item = navigation.tabBarItem;
		CHECK([item.title isEqual:@"Search"] && item.image != nil && item.badgeValue == nil && item.enabled);
		UINavigationController *other = [[NSClassFromString(@"UINavigationController") alloc] init];
		[other _uip_setTabElement:search];
		search.title = @"Find";
		CHECK([navigation.tabBarItem.title isEqual:@"Search"] && [other.tabBarItem.title isEqual:@"Find"]);
		[navigation _uip_setTabElement:nil];
		search.title = @"Look";
		CHECK([navigation _uip_tabElement] == nil && [other.tabBarItem.title isEqual:@"Look"]);
		[other _uip_setTabElement:nil];
		search.title = @"Hidden";
		CHECK([other _uip_tabElement] == nil && [other.tabBarItem.title isEqual:@"Look"]);
		CHECK([navigation.tabBarItem.title isEqual:@"Search"]);
		for (NSNumber *other in @[@0, @(-1), @3]) {
			[tabs _uip_setPreferredSidebarMode:1];
			CHECK(tabs.mode == UITabBarControllerModeTabBar);
			[tabs _uip_setPreferredSidebarMode:other.integerValue];
			CHECK(tabs.mode == UITabBarControllerModeAutomatic);
			[tabs _uip_setPreferredSidebarMode:2];
			CHECK(tabs.mode == UITabBarControllerModeTabSidebar);
		}
		Class preference = NSClassFromString(@"UIContentSizeCategoryPreference");
		CHECK(preference != Nil && [[preference alloc] init] == nil);
		CHECK(raises(NSInternalInconsistencyException, ^{ (void)[[NSClassFromString(@"UIOpenURLAction") alloc] init]; }));
		CHECK(raises(NSInvalidArgumentException, ^{
			(void)[[NSClassFromString(@"_UIFormSheetPresentationController") alloc] init];
		}));

		CHECK(![view(@"_UIBackdropView") isUserInteractionEnabled] && ![view(@"_UIBackdropView") isOpaque]);
		CHECK(CGSizeEqualToSize([view(@"_UIGrabber") intrinsicContentSize], CGSizeMake(36, 5)));
		CHECK(CGSizeEqualToSize([view(@"_UIGrabber") sizeThatFits:CGSizeMake(10, 2)], CGSizeMake(36, 5)));
		CHECK([view(@"_UIGrabber") clipsToBounds] && [view(@"UITransitionView") clipsToBounds]);
		CHECK(CGSizeEqualToSize([view(@"UIKeyboard") intrinsicContentSize], CGSizeMake(100, 50)));
		CHECK(![view(@"UIKeyboard") isOpaque]);
		CHECK(view(@"_UIBackgroundExtensionView") != nil && view(@"_UIScrollViewScrollIndicator") != nil);

		for (NSString *name in @[@"_UIBackgroundViewConfiguration", @"_UICellAccessoryConfigurationCheckmark",
		                         @"_UICellAccessoryConfigurationInsert", @"_UISheetPresentationControllerAppearance"]) {
			id made = [[NSClassFromString(name) alloc] init], other = [[NSClassFromString(name) alloc] init];
			CHECK(made != nil && [other isEqual:made]);
			/* On macOS equal appearances have different hashes. */
			CHECK([other hash] == [made hash] || [name isEqualToString:@"_UISheetPresentationControllerAppearance"]);
			id copy = [made conformsToProtocol:@protocol(NSCopying)] ? [made copy] : nil;
			CHECK(copy == nil || (copy != made && [copy isEqual:made]));
			NSData *data = [NSKeyedArchiver archivedDataWithRootObject:made requiringSecureCoding:YES error:NULL];
			CHECK(data != nil && [[NSKeyedUnarchiver unarchivedObjectOfClass:[made class] fromData:data error:NULL] isEqual:made]);
		}
		CHECK(![[[NSClassFromString(@"_UICellAccessoryConfigurationInsert") alloc] init]
			isEqual:[[NSClassFromString(@"_UICellAccessoryConfigurationCheckmark") alloc] init]]);
		for (NSString *name in @[@"_UICollectionViewListLayoutSectionConfiguration", @"UIScrollTestParameters",
		                         @"_UISliderFluidConfiguration", @"_UIViewControllerTransition"]) {
			id made = [[NSClassFromString(name) alloc] init], copy = [made copy];
			CHECK(copy != nil && copy != made && ![copy isEqual:made]);
		}
		id effect = [[NSClassFromString(@"_UIBlurThroughEffect") alloc] init];
		CHECK(effect != nil && [effect copy] == effect);
		Class trait = NSClassFromString(@"_UITraitGlassElevationLevel");
		CHECK([trait conformsToProtocol:@protocol(UINSIntegerTraitDefinition)]);
		CHECK([(Class<UINSIntegerTraitDefinition>)trait defaultValue] == -1);
		CHECK([[trait identifier] isEqual:@"_UITraitGlassElevationLevel"] && [[trait name] isEqual:@"GlassElevationLevel"]);
		CHECK([NSClassFromString(@"_UIScrollPocketInteraction") conformsToProtocol:@protocol(UIInteraction)]);
		id glass = [[NSClassFromString(@"_UIViewGlass") alloc] init];
		CHECK(glass != nil && [glass isEqual:[[NSClassFromString(@"_UIViewGlass") alloc] init]]);
		id<UIInteraction> interaction = [[NSClassFromString(@"_UIScrollPocketCollectorInteraction") alloc] init];
		UIView *owner = view(@"UITransitionView");
		[owner addInteraction:interaction];
		CHECK(interaction != nil && [interaction view] == owner);
		[owner removeInteraction:interaction];
		CHECK([interaction view] == nil);

		/* A method that Darling does not have must not look as if it worked. */
		SEL unknown = NSSelectorFromString(@"darlingUnknownMethod");
		void (*call)(id, SEL) = (void (*)(id, SEL))objc_msgSend;
		CHECK(raises(NSInvalidArgumentException, ^{ call(view(@"_UINavigationBarPalette"), unknown); }));
		CHECK(raises(NSInvalidArgumentException, ^{ call(NSClassFromString(@"UIOpenURLAction"), unknown); }));
		CHECK(raises(NSInvalidArgumentException, ^{ call([NSClassFromString(@"UIOpenURLAction") alloc], unknown); }));
	}
	printf(failures == 0 ? "PASS\n" : "%d checks failed\n", failures);
	return failures != 0;
}
