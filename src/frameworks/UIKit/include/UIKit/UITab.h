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
#ifndef UIKIT_UITAB_H
#define UIKIT_UITAB_H

#import <UIKit/UIContainerControllers.h>
#import <UIKit/UITraitCollection.h>
#import <UIKit/UITraits.h>
#import <UIKit/UIGeometry.h>

NS_ASSUME_NONNULL_BEGIN

@class UITab, UITabGroup, UITabBarControllerSidebar, UITabAccessory, UIAction, UIMenu, UITabSidebarItem;

typedef NS_ENUM(NSInteger, UITabPlacement) {
	UITabPlacementAutomatic = 0,
	UITabPlacementDefault = 1,
	UITabPlacementOptional = 2,
	UITabPlacementMovable = 3,
	UITabPlacementPinned = 4,
	UITabPlacementFixed = 5,
	UITabPlacementSidebarOnly = 6,
};

typedef NS_ENUM(NSInteger, UITabGroupSidebarAppearance) {
	UITabGroupSidebarAppearanceAutomatic,
	UITabGroupSidebarAppearanceInline,
	UITabGroupSidebarAppearanceRootSection,
};

typedef NS_ENUM(NSInteger, UITabBarControllerMode) {
	UITabBarControllerModeAutomatic = 0,
	UITabBarControllerModeTabBar = 1,
	UITabBarControllerModeTabSidebar = 2,
};

typedef NS_ENUM(NSInteger, UITabBarMinimizeBehavior) {
	UITabBarMinimizeBehaviorAutomatic = 0,
	UITabBarMinimizeBehaviorNever,
	UITabBarMinimizeBehaviorOnScrollDown,
	UITabBarMinimizeBehaviorOnScrollUp,
};

typedef NS_ENUM(NSInteger, UITabBarControllerSidebarLayout) {
	UITabBarControllerSidebarLayoutAutomatic = 0,
	UITabBarControllerSidebarLayoutOverlap = 1,
	UITabBarControllerSidebarLayoutTile = 2,
};

UIKIT_EXTERN @interface UITraitTabAccessoryEnvironment : NSObject <UITraitDefinition>
@end

typedef UIViewController * _Nonnull (^UITabViewControllerProvider)(__kindof UITab *tab);

@interface UITab : NSObject
- (instancetype)initWithTitle:(NSString *)title image:(nullable UIImage *)image identifier:(NSString *)identifier
       viewControllerProvider:(nullable UIViewController * (^)(__kindof UITab *tab))viewControllerProvider;
- (instancetype)init NS_UNAVAILABLE;
@property (nonatomic, readonly) NSString *identifier;
@property (nonatomic, getter=isEnabled) BOOL enabled;
@property (nonatomic, copy) NSString *title;
@property (nullable, nonatomic, copy) UIImage *image;
@property (nullable, nonatomic, copy) NSString *subtitle;
@property (nullable, nonatomic, copy) NSString *badgeValue;
@property (nonatomic) UITabPlacement preferredPlacement;
@property (nullable, nonatomic, strong) id userInfo;
@property (nullable, nonatomic, readonly, weak) UITabGroup *parent;
@property (nullable, nonatomic, readonly, weak) UITabBarController *tabBarController;
@property (nullable, nonatomic, readonly, strong) __kindof UIViewController *viewController;
@property (nullable, nonatomic, readonly, weak) UITabGroup *managingTabGroup;
@property (nonatomic, getter=isHidden) BOOL hidden;
@property (nonatomic, getter=isHiddenByDefault) BOOL hiddenByDefault;
@property (nonatomic) BOOL allowsHiding;
@property (nonatomic, readonly) BOOL hasVisiblePlacement;
@end

@interface UITabGroup : UITab
- (instancetype)initWithTitle:(NSString *)title image:(nullable UIImage *)image identifier:(NSString *)identifier
                     children:(NSArray<UITab *> *)children
       viewControllerProvider:(nullable UIViewController * (^)(__kindof UITab *tab))viewControllerProvider;
- (nullable UITab *)tabForIdentifier:(NSString *)identifier;
@property (nullable, nonatomic, strong) UITab *selectedChild;
@property (nullable, nonatomic, copy) NSString *defaultChildIdentifier;
@property (nonatomic, copy) NSArray<UITab *> *children;
@property (nonatomic, copy) NSArray<NSString *> *displayOrderIdentifiers;
@property (nonatomic, readonly) NSArray<UITab *> *displayOrder;
@property (nonatomic) BOOL allowsReordering;
@property (nullable, nonatomic, strong) UINavigationController *managingNavigationController;
@property (nonatomic, copy) NSArray<UIAction *> *sidebarActions;
@property (nonatomic) UITabGroupSidebarAppearance sidebarAppearance;
@property (nonatomic) BOOL isSidebarDestination;
@end

@interface UISearchTab : UITab
- (instancetype)initWithViewControllerProvider:(nullable UIViewController * (^)(__kindof UITab *tab))viewControllerProvider;
@property (nonatomic) BOOL automaticallyActivatesSearch;
@end

@interface UITabAccessory : NSObject
- (instancetype)initWithContentView:(UIView *)contentView;
@property (nonatomic, readonly) UIView *contentView;
@end

@interface UIViewController (UITab)
@property (nullable, nonatomic, readonly, weak) UITab *tab;
@end

@interface UITabSidebarScrollTarget : NSObject
+ (instancetype)targetForHeader;
+ (instancetype)targetForFooter;
+ (instancetype)targetForTab:(UITab *)tab;
@end

@interface UITabSidebarItemRequest : NSObject
@property (nonatomic, readonly, nullable) UITab *tab;
@property (nonatomic, readonly, nullable) UIAction *action;
@end

@interface UITabSidebarItem : NSObject <NSCopying>
+ (nullable instancetype)itemFromRequest:(UITabSidebarItemRequest *)request NS_SWIFT_NAME(init(request:));
@property (nonatomic, readonly, nullable) id defaultContentConfiguration NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly, nullable) id defaultBackgroundConfiguration NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly, nullable) UITab *tab NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly, nullable) UIAction *action NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly, nullable) id configurationState NS_REFINED_FOR_SWIFT;
@property (nonatomic, copy, nullable) id contentConfiguration NS_REFINED_FOR_SWIFT;
@property (nonatomic, copy, nullable) id backgroundConfiguration NS_REFINED_FOR_SWIFT;
@property (nonatomic, copy) NSArray *accessories NS_REFINED_FOR_SWIFT;
@end

@protocol UITabBarControllerSidebarAnimating <NSObject>
- (void)addAnimations:(void (^)(void))animations;
- (void)addCompletion:(void (^)(void))completion;
@end

@protocol UITabBarControllerSidebarDelegate <NSObject>
@optional
- (void)tabBarController:(UITabBarController *)tabBarController
   sidebarVisibilityWillChange:(UITabBarControllerSidebar *)sidebar animator:(id<UITabBarControllerSidebarAnimating>)animator;
- (UITabSidebarItem *)tabBarController:(UITabBarController *)tabBarController sidebar:(UITabBarControllerSidebar *)sidebar
                        itemForRequest:(UITabSidebarItemRequest *)request;
- (void)tabBarController:(UITabBarController *)tabBarController sidebar:(UITabBarControllerSidebar *)sidebar
              updateItem:(UITabSidebarItem *)item;
- (void)tabBarController:(UITabBarController *)tabBarController sidebar:(UITabBarControllerSidebar *)sidebar
  willBeginDisplayingTab:(__kindof UITab *)tab;
- (void)tabBarController:(UITabBarController *)tabBarController sidebar:(UITabBarControllerSidebar *)sidebar
     didEndDisplayingTab:(__kindof UITab *)tab;
@end

/* Shown by a controller in the sidebar mode of an application with the Mac idiom; the
 * header and footer are kept as configuration only. */
@interface UITabBarControllerSidebar : NSObject
@property (nullable, nonatomic, weak) id<UITabBarControllerSidebarDelegate> delegate;
@property (nonatomic, getter=isHidden) BOOL hidden;
@property (nonatomic) UITabBarControllerSidebarLayout preferredLayout;
@property (nullable, nonatomic, copy) UIMenu *navigationOverflowItems;
@property (nullable, nonatomic, copy) id headerContentConfiguration;
@property (nullable, nonatomic, copy) id footerContentConfiguration;
@property (nullable, nonatomic, strong) UIView *bottomBarView;
- (void)scrollToTarget:(UITabSidebarScrollTarget *)target animated:(BOOL)animated;
- (void)reconfigureItemForTab:(UITab *)tab;
@end

@interface UITabBarController (UITab)
- (instancetype)initWithTabs:(NSArray<UITab *> *)tabs;
@property (nonatomic, copy) NSArray<__kindof UITab *> *tabs;
- (void)setTabs:(NSArray<__kindof UITab *> *)tabs animated:(BOOL)animated;
@property (nullable, nonatomic, strong) __kindof UITab *selectedTab;
- (nullable __kindof UITab *)tabForIdentifier:(NSString *)identifier;
@property (nonatomic) UITabBarControllerMode mode;
@property (nonatomic, readonly) UITabBarControllerSidebar *sidebar;
@property (nullable, nonatomic, copy) NSString *customizationIdentifier;
@property (nonatomic, copy) NSArray<NSString *> *compactTabIdentifiers;
@property (nonatomic) UITabBarMinimizeBehavior tabBarMinimizeBehavior;
@property (nonatomic, getter=isTabBarHidden) BOOL tabBarHidden;
- (void)setTabBarHidden:(BOOL)hidden animated:(BOOL)animated;
@property (nullable, nonatomic, strong) UITabAccessory *bottomAccessory;
- (void)setBottomAccessory:(nullable UITabAccessory *)bottomAccessory animated:(BOOL)animated;
@property (nonatomic, readonly) UINavigationController *moreNavigationController;
@property (nullable, nonatomic, copy) NSArray<__kindof UIViewController *> *customizableViewControllers;
@end

NS_ASSUME_NONNULL_END

#endif
