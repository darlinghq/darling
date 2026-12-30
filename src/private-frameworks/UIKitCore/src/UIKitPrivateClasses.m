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
// Private classes of UIKit that Apple's applications import. Some are superclasses there or have categories, and
// without those the application does not load.
//
// The superclasses and the behaviour below were read with public API (class_getSuperclass, conformsToProtocol: and the
// properties of a new instance) on macOS 26.7.3. The classes' other methods are not known: a call to one raises, naming
// the method. Exceptions are the methods under Tabs, which News calls; they were measured by calling them. Test: tests/src/uikit_private_classes.m
//
// Only the name and superclass are known of _UICoreUIEffect, _UIRemoteViewController, _UISheetPresentationController, _UIVisualEffectSubview,
// UISOpenURLAction, UITextInteractionAssistant, UITextEffectsWindow and the two window classes above it; what
// _UICellAccessoryConfiguration does was measured on its subclasses.
//
// The initializer of _UIScrollPocketInteraction is another method that News calls.
//
// Known differences from macOS:
// - _UISheetAnimationController and _UIViewControllerTransitionContext adopt UIKit's transition protocols there.
// - _UITabElementGroup has a selectedChild, nil in a new one, and the getters _allowsReordering and _sidebarAppearance.
//   The sidebar has _delegate and _isEditable.
// - A tab bar controller's selectedTab is the element its selected controller had when viewControllers was set (for a
//   group, its child), or a generated tab without one. A tab bar item set later with setTabBarItem: is filled from the
//   element at once. A controller that had the search element ends up with a new item.
// - The sidebar of a new tab bar controller is not hidden there. Darling shows no sidebar.
// - Two new objects of the _UITab classes or of _UISheetDetent are equal there, and two new
//   _UICollectionViewListLayoutSection objects are not.
// - The effect, symbol configuration, detent and gesture recognizers support secure coding there.
// - _UICollectionViewListCell, _UIBackdropView, _UIGrabber and _UIScrollViewScrollIndicator have subviews of their own
//   there, _UIBackdropView has its own layer class, and an empty _UICollectionViewListCell fits any size.
// - The title of a new UICustomViewMenuElement is nil there.
#import "UIKitPrivate.h"
#import <BaseBoard/BSAction.h>
#import <objc/runtime.h>

#define DEFINE_CLASS(name, superclass) \
	@interface name : superclass \
	@end \
	@implementation name \
	@end

// A class without known state: any two objects are equal, unless a subclass says otherwise.
#define EQUAL_OBJECTS \
	- (BOOL)isEqual:(id)object { return object != nil && [object class] == [self class]; } \
	- (NSUInteger)hash { return [[self class] hash]; }
#define COPY_OBJECTS \
	- (id)copyWithZone:(NSZone *)zone { return [[[self class] allocWithZone:zone] init]; }
#define CODE_OBJECTS \
	+ (BOOL)supportsSecureCoding { return YES; } \
	- (instancetype)initWithCoder:(NSCoder *)coder { return [self init]; } \
	- (void)encodeWithCoder:(NSCoder *)coder {}

#define DEFINE_COPYABLE_CLASS(name) \
	@interface name : NSObject <NSCopying> \
	@end \
	@implementation name \
	COPY_OBJECTS \
	@end

// For -init, or -initWithFrame:, of a class that cannot be created with it.
#define RAISE_FOR_INIT(exception) \
	[NSException raise:exception format:@"%@ cannot be created with %@", [self class], NSStringFromSelector(_cmd)]

// Private classes of QuartzCore.
@interface CABackdropLayer : CALayer
@end

@interface CAPortalLayer : CALayer
@end

#pragma mark - Views and windows

DEFINE_CLASS(_UIBackgroundExtensionView, UIBackgroundExtensionView)
DEFINE_CLASS(_UICollectionViewListCell, UICollectionViewListCell)
DEFINE_CLASS(_UINavigationBarPalette, UIView)
DEFINE_CLASS(_UINavigationBarTitleView, UIView)
DEFINE_CLASS(_UIScrollViewScrollIndicator, UIView)
DEFINE_CLASS(_UIVisualEffectSubview, UIView)
DEFINE_CLASS(UIApplicationRotationFollowingWindow, UIWindow)
DEFINE_CLASS(UIAutoRotatingWindow, UIApplicationRotationFollowingWindow)
DEFINE_CLASS(UITextEffectsWindow, UIAutoRotatingWindow)

@interface _UIBackdropView : UIView
@end

@implementation _UIBackdropView
- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame])) {
		[self setUserInteractionEnabled:NO];
		[self setOpaque:NO];
	}
	return self;
}
@end

@interface _UIContentUnavailableView : UIView
@end

@implementation _UIContentUnavailableView
- (instancetype)initWithFrame:(CGRect)frame
{
	RAISE_FOR_INIT(NSInternalInconsistencyException);
	return [super initWithFrame:frame];
}
@end

@interface _UIGrabber : UIControl
@end

@implementation _UIGrabber
- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame]))
		[self setClipsToBounds:YES];
	return self;
}
- (CGSize)intrinsicContentSize { return CGSizeMake(36, 5); }
- (CGSize)sizeThatFits:(CGSize)size { return [self intrinsicContentSize]; }
@end

@interface _UIPortalView : UIView
@end

@implementation _UIPortalView
+ (Class)layerClass { return [CAPortalLayer class]; }
@end

@interface _UIVisualEffectBackdropView : _UIVisualEffectSubview
/* GUESS: NSInteger renderMode (defaults to 0) and strong nullable id captureGroup
 * (defaults to nil); not yet measured on macOS. Darling stores both without
 * altering backdrop rendering. */
@property (nonatomic) NSInteger renderMode;
@property (nonatomic, strong, nullable) id captureGroup;
@end

@implementation _UIVisualEffectBackdropView
// On macOS the layer is a UICABackdropLayer, a subclass that Darling does not have.
+ (Class)layerClass { return [CABackdropLayer class]; }

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame]))
		[self setUserInteractionEnabled:NO];
	return self;
}
@end

@interface UIKeyboard : UIView
@end

@implementation UIKeyboard
- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame]))
		[self setOpaque:NO];
	return self;
}
- (CGSize)intrinsicContentSize { return [self bounds].size; }
@end

@interface UITransitionView : UIView
@end

@implementation UITransitionView
- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame]))
		[self setClipsToBounds:YES];
	return self;
}
@end

#pragma mark - Controllers, transitions and sheets

DEFINE_CLASS(UIApplicationRotationFollowingController, UIViewController)
DEFINE_CLASS(_UIRemoteViewController, UIViewController)
DEFINE_CLASS(_UISheetPresentationController, UISheetPresentationController)
DEFINE_CLASS(_UISheetAnimationController, NSObject)
DEFINE_CLASS(_UISheetDetent, UISheetPresentationControllerDetent)
DEFINE_CLASS(_UIViewControllerTransitionContext, NSObject)
DEFINE_CLASS(_UIViewControllerOneToOneTransitionContext, _UIViewControllerTransitionContext)
DEFINE_COPYABLE_CLASS(_UIViewControllerTransition)

@interface _UIFormSheetPresentationController : _UISheetPresentationController
@end

@implementation _UIFormSheetPresentationController
- (instancetype)init
{
	RAISE_FOR_INIT(NSInvalidArgumentException);
	return nil;
}
@end

@interface _UISheetPresentationControllerAppearance : NSObject <NSSecureCoding>
@end

@implementation _UISheetPresentationControllerAppearance
EQUAL_OBJECTS
CODE_OBJECTS
@end

#pragma mark - Tabs

// The placements of _tabBarPlacement: 0 to 5, and -1 for UITabPlacementAutomatic and unknown values.
static const UITabPlacement tab_bar_placements[] = {
	UITabPlacementDefault, UITabPlacementPinned, UITabPlacementFixed,
	UITabPlacementMovable, UITabPlacementSidebarOnly, UITabPlacementOptional,
};
#define TAB_BAR_PLACEMENTS ((NSInteger)(sizeof(tab_bar_placements) / sizeof(tab_bar_placements[0])))

@interface _UITab : UITab
@property (nonatomic, weak) UIViewController *elementController;
@end

// Each change goes to the tab bar item of the last controller this was set on by _uip_setTabElement:.
@implementation _UITab
- (void)setElementController:(UIViewController *)controller
{
	_elementController = controller;
	controller.tabBarItem.title = self.title;
	controller.tabBarItem.image = self.image;
	controller.tabBarItem.badgeValue = self.badgeValue;
	controller.tabBarItem.enabled = self.enabled;
}
- (void)setTitle:(NSString *)title
{
	[super setTitle:title];
	_elementController.tabBarItem.title = title;
}
- (void)setImage:(UIImage *)image
{
	[super setImage:image];
	_elementController.tabBarItem.image = image;
}
- (void)setBadgeValue:(NSString *)value
{
	[super setBadgeValue:value];
	_elementController.tabBarItem.badgeValue = value;
}
- (void)setEnabled:(BOOL)enabled
{
	[super setEnabled:enabled];
	_elementController.tabBarItem.enabled = enabled;
}
- (NSString *)_identifier { return self.identifier; }
- (NSInteger)_tabBarPlacement
{
	for (NSInteger i = 0; i < TAB_BAR_PLACEMENTS; i++) {
		if (tab_bar_placements[i] == self.preferredPlacement)
			return i;
	}
	return -1;
}
- (void)_setTabBarPlacement:(NSInteger)placement
{
	BOOL known = placement >= 0 && placement < TAB_BAR_PLACEMENTS;
	self.preferredPlacement = known ? tab_bar_placements[placement] : UITabPlacementAutomatic;
}
@end

@interface _UITabElement : _UITab
- (instancetype)initWithIdentifier:(NSString *)identifier title:(NSString *)title image:(UIImage *)image;
@end

@interface _UITabSearchElement : _UITabElement
- (instancetype)init;
@end

@implementation _UITabElement
- (instancetype)initWithIdentifier:(NSString *)identifier title:(NSString *)title image:(UIImage *)image
{
	return [super initWithTitle:title image:image identifier:identifier viewControllerProvider:nil];
}
+ (_UITabElement *)_searchElement { return [[_UITabSearchElement alloc] init]; }
@end

@implementation _UITabSearchElement
- (instancetype)init
{
	if ((self = [super initWithIdentifier:@"com.apple.UIKit.Search" title:@"Search"
	                                image:[UIImage systemImageNamed:@"magnifyingglass"]]))
		self.preferredPlacement = UITabPlacementPinned;
	return self;
}
@end

@interface _UITabElementGroup : _UITabElement
@property (nonatomic, setter=_setAllowsReordering:) BOOL allowsReordering;
@property (nonatomic, setter=_setSidebarAppearance:) NSUInteger sidebarAppearance;
@property (nonatomic, weak, setter=_setDelegate:) id _delegate;
@end

// Unlike those of a UITabGroup, the children have no parent.
@implementation _UITabElementGroup {
	NSArray<UITab *> *_children;
}
- (instancetype)initWithIdentifier:(NSString *)identifier title:(NSString *)title image:(UIImage *)image
                          children:(NSArray<UITab *> *)children
{
	NSParameterAssert(children);
	if ((self = [super initWithIdentifier:identifier title:title image:image]))
		_children = [children copy];
	return self;
}
- (NSArray<UITab *> *)children { return _children ?: @[]; }
- (void)_setChildren:(NSArray<UITab *> *)children
{
	NSParameterAssert(children);
	_children = [children copy];
}
@end

@implementation UITabBarController (PrivateSidebar)
- (UITabBarControllerSidebar *)_uip_sidebar { return self.sidebar; }
// The modes are those of UITabBarControllerMode; an unknown one is automatic.
- (void)_uip_setPreferredSidebarMode:(NSInteger)mode
{
	BOOL known = mode == UITabBarControllerModeTabBar || mode == UITabBarControllerModeTabSidebar;
	self.mode = known ? (UITabBarControllerMode)mode : UITabBarControllerModeAutomatic;
}
@end

@implementation UITabBarControllerSidebar (PrivateSidebar)
- (void)_setDelegate:(id<UITabBarControllerSidebarDelegate>)delegate { self.delegate = delegate; }
// Darling shows no sidebar that could be edited. On macOS a sidebar without a window does not become editable either.
- (void)_setEditable:(BOOL)editable {}
@end

@implementation UIViewController (PrivateTabElement)
- (_UITab *)_uip_tabElement { return objc_getAssociatedObject(self, @selector(_uip_tabElement)); }
- (void)_uip_setTabElement:(_UITab *)element
{
	_UITab *old = [self _uip_tabElement];
	if (old.elementController == self)
		old.elementController = nil;
	objc_setAssociatedObject(self, @selector(_uip_tabElement), element, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	element.elementController = self;
}
@end

// Only remembered: interactivePopGestureRecognizer does not depend on the bar in Darling.
@implementation UINavigationController (PrivateInteractivePop)
- (BOOL)_allowsInteractivePopWhenNavigationBarHidden
{
	return [objc_getAssociatedObject(self, @selector(_allowsInteractivePopWhenNavigationBarHidden)) boolValue];
}
- (void)_setAllowsInteractivePopWhenNavigationBarHidden:(BOOL)allows
{
	objc_setAssociatedObject(self, @selector(_allowsInteractivePopWhenNavigationBarHidden), @(allows),
	                         OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
@end

#pragma mark - Configurations, effects and traits

DEFINE_CLASS(_UIBackdropViewSettings, NSObject)
DEFINE_CLASS(_UICollectionViewListLayoutSection, NSCollectionLayoutSection)
DEFINE_CLASS(_UICoreUIEffect, UIBlurEffect)
DEFINE_CLASS(_UIImageSymbolConfiguration, UIImageSymbolConfiguration)
DEFINE_COPYABLE_CLASS(_UICollectionViewListLayoutSectionConfiguration)
DEFINE_COPYABLE_CLASS(_UISliderFluidConfiguration)
DEFINE_COPYABLE_CLASS(UIScrollTestParameters)

@interface _UIBackgroundViewConfiguration : NSObject <NSCopying, NSSecureCoding>
@end

@implementation _UIBackgroundViewConfiguration
EQUAL_OBJECTS
COPY_OBJECTS
CODE_OBJECTS
@end

@interface _UICellAccessoryConfiguration : NSObject <NSCopying, NSSecureCoding>
@end

@implementation _UICellAccessoryConfiguration
EQUAL_OBJECTS
COPY_OBJECTS
CODE_OBJECTS
@end

DEFINE_CLASS(_UICellAccessoryConfigurationCheckmark, _UICellAccessoryConfiguration)
DEFINE_CLASS(_UICellAccessoryConfigurationCustomView, _UICellAccessoryConfiguration)
DEFINE_CLASS(_UICellAccessoryConfigurationInsert, _UICellAccessoryConfiguration)
DEFINE_CLASS(_UICellAccessoryConfigurationOutlineDisclosure, _UICellAccessoryConfiguration)

@interface _UIBlurThroughEffect : _UICoreUIEffect
@end

@implementation _UIBlurThroughEffect
EQUAL_OBJECTS
@end

@interface _UITraitGlassElevationLevel : NSObject <UINSIntegerTraitDefinition>
@end

@implementation _UITraitGlassElevationLevel
+ (NSInteger)defaultValue { return -1; }
+ (NSString *)identifier { return @"_UITraitGlassElevationLevel"; }
+ (NSString *)name { return @"GlassElevationLevel"; }
@end

@interface _UIViewGlass : NSObject
@end

@implementation _UIViewGlass
EQUAL_OBJECTS
@end

#pragma mark - Interactions and gestures

DEFINE_CLASS(_UIContextualMenuGestureRecognizer, UIGestureRecognizer)
DEFINE_CLASS(UITextTapRecognizer, UITapGestureRecognizer)
DEFINE_CLASS(UITextInteractionAssistant, NSObject)
DEFINE_CLASS(UIWKTextInteractionAssistant, UITextInteractionAssistant)

#define DEFINE_INTERACTION(name, ...) \
	@interface name : NSObject <UIInteraction> \
	@end \
	@implementation name \
	@synthesize view = _view; \
	- (void)willMoveToView:(UIView *)view {} \
	- (void)didMoveToView:(UIView *)view { _view = view; } \
	__VA_ARGS__ \
	@end
// On macOS -init of these two ends the process.
#define NO_INIT - (instancetype)init { RAISE_FOR_INIT(NSInternalInconsistencyException); return nil; }

DEFINE_INTERACTION(_UIScrollPocketCollectorInteraction)
// Scroll pocket container interaction initialized for a scroll view edge. Test: tests/src/uikit_private_methods.m
DEFINE_INTERACTION(_UIScrollPocketContainerInteraction, NO_INIT
	- (instancetype)initWithScrollView:(UIScrollView *)scrollView edge:(UIRectEdge)edge { return [super init]; })
// News makes one with this initializer. Test: tests/src/uikit_private_methods.m
DEFINE_INTERACTION(_UIScrollPocketInteraction, NO_INIT
	- (instancetype)initWithScrollView:(UIScrollView *)scrollView edge:(UIRectEdge)edge style:(NSInteger)style { return [super init]; })

@implementation UIViewController (PrivateBars)
- (UINavigationBar *)_hostingNavigationBar { return nil; }
/* On macOS 26.7.3 it does not load a plain controller's view and moves nothing, not even a tab bar that is out of place. */
- (void)_updateTabBarLayout {}
@end

#pragma mark - Other classes

DEFINE_CLASS(_UIPageCurl, NSObject)
DEFINE_CLASS(_UISearchSuggestionItemGroup, NSObject)
DEFINE_CLASS(UICustomViewMenuElement, UIMenuElement)
DEFINE_CLASS(UIFocusRingManager, NSObject)
DEFINE_CLASS(UITableViewCellLayoutManager, NSObject)

@interface UIContentSizeCategoryPreference : NSObject
@end

@implementation UIContentSizeCategoryPreference
- (instancetype)init { return nil; }
@end

@interface UISOpenURLAction : BSAction
@end

@implementation UISOpenURLAction
// BSAction logs unknown methods and returns zero; here they raise.
- (void)forwardInvocation:(NSInvocation *)invocation { [self doesNotRecognizeSelector:[invocation selector]]; }
+ (void)forwardInvocation:(NSInvocation *)invocation { [self doesNotRecognizeSelector:[invocation selector]]; }
@end

@interface UIOpenURLAction : UISOpenURLAction
@end

@implementation UIOpenURLAction
- (instancetype)init
{
	RAISE_FOR_INIT(NSInternalInconsistencyException);
	return nil;
}
@end
