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
#ifndef UIKIT_UIBARSADDITIONS_H
#define UIKIT_UIBARSADDITIONS_H

#import <UIKit/UIBars.h>
#import <UIKit/UIGeometry.h>
#import <UIKit/UINavigationController.h>

NS_ASSUME_NONNULL_BEGIN

@class UIColor, UIFont, UIVisualEffect, UIBlurEffect, UIAction, UIMenu, UIMenuElement, UIGestureRecognizer;
@class UIBarButtonItemBadge;

typedef NS_ENUM(NSInteger, UIBarStyle) {
	UIBarStyleDefault = 0,
	UIBarStyleBlack = 1,
	UIBarStyleBlackOpaque = 1,
	UIBarStyleBlackTranslucent = 2,
};

typedef NS_ENUM(NSInteger, UIBehavioralStyle) {
	UIBehavioralStyleAutomatic = 0,
	UIBehavioralStylePad,
	UIBehavioralStyleMac,
};

typedef NS_ENUM(NSInteger, UIBarMetrics) {
	UIBarMetricsDefault,
	UIBarMetricsCompact,
	UIBarMetricsDefaultPrompt = 101,
	UIBarMetricsCompactPrompt,
	UIBarMetricsLandscapePhone = UIBarMetricsCompact,
	UIBarMetricsLandscapePhonePrompt = UIBarMetricsCompactPrompt,
};

typedef NS_ENUM(NSInteger, UIBarPosition) {
	UIBarPositionAny = 0,
	UIBarPositionBottom = 1,
	UIBarPositionTop = 2,
	UIBarPositionTopAttached = 3,
};

typedef NS_ENUM(NSInteger, UIToolbarPosition) {
	UIToolbarPositionAny = 0,
	UIToolbarPositionBottom = 1,
	UIToolbarPositionTop = 2,
};

@protocol UIBarPositioning <NSObject>
@property (nonatomic, readonly) UIBarPosition barPosition;
@end

@protocol UIBarPositioningDelegate <NSObject>
@optional
- (UIBarPosition)positionForBar:(id<UIBarPositioning>)bar;
@end

#pragma mark - Appearance

@interface UIBarAppearance (UIKitAdditions) <NSCoding>
- (instancetype)initWithIdiom:(NSInteger)idiom NS_SWIFT_NAME(init(idiom:));
- (instancetype)initWithBarAppearance:(UIBarAppearance *)barAppearance;
@property (nonatomic, readonly) NSInteger idiom;
@property (nullable, nonatomic, copy) UIBlurEffect *backgroundEffect;
@property (nonatomic) NSInteger backgroundImageContentMode;
@end

@interface UIBarButtonItemStateAppearance : NSObject
@property (nonatomic, copy) NSDictionary<NSAttributedStringKey, id> *titleTextAttributes;
@property (nonatomic) UIOffset titlePositionAdjustment;
@property (nullable, nonatomic, strong) UIImage *backgroundImage;
@property (nonatomic) UIOffset backgroundImagePositionAdjustment;
@end

@interface UIBarButtonItemAppearance : NSObject <NSCopying, NSCoding>
- (instancetype)initWithStyle:(UIBarButtonItemStyle)style;
- (void)configureWithDefaultForStyle:(UIBarButtonItemStyle)style;
@property (nonatomic, readonly) UIBarButtonItemStateAppearance *normal;
@property (nonatomic, readonly) UIBarButtonItemStateAppearance *highlighted;
@property (nonatomic, readonly) UIBarButtonItemStateAppearance *disabled;
@end

@interface UINavigationBarAppearance (UIKitAdditions)
@property (nonatomic) UIOffset titlePositionAdjustment;
@property (nonatomic, copy) NSDictionary<NSAttributedStringKey, id> *subtitleTextAttributes;
@property (nonatomic, copy) NSDictionary<NSAttributedStringKey, id> *largeSubtitleTextAttributes;
@property (nonatomic, copy) UIBarButtonItemAppearance *buttonAppearance;
@property (nonatomic, copy) UIBarButtonItemAppearance *prominentButtonAppearance;
@property (nonatomic, copy) UIBarButtonItemAppearance *doneButtonAppearance;
@property (nonatomic, copy) UIBarButtonItemAppearance *backButtonAppearance;
@property (nonatomic, readonly) UIImage *backIndicatorImage;
@property (nonatomic, readonly) UIImage *backIndicatorTransitionMaskImage;
- (void)setBackIndicatorImage:(nullable UIImage *)backIndicatorImage
          transitionMaskImage:(nullable UIImage *)backIndicatorTransitionMaskImage;
@end

@interface UIToolbarAppearance (UIKitAdditions)
@property (nonatomic, copy) UIBarButtonItemAppearance *buttonAppearance;
@property (nonatomic, copy) UIBarButtonItemAppearance *prominentButtonAppearance;
@property (nonatomic, copy) UIBarButtonItemAppearance *doneButtonAppearance;
@end

typedef NS_ENUM(NSInteger, UITabBarItemAppearanceStyle) {
	UITabBarItemAppearanceStyleStacked,
	UITabBarItemAppearanceStyleInline,
	UITabBarItemAppearanceStyleCompactInline,
};

typedef NS_ENUM(NSInteger, UITabBarItemPositioning) {
	UITabBarItemPositioningAutomatic,
	UITabBarItemPositioningFill,
	UITabBarItemPositioningCentered,
};

@interface UITabBarItemStateAppearance : NSObject
@property (nonatomic, copy) NSDictionary<NSAttributedStringKey, id> *titleTextAttributes;
@property (nonatomic) UIOffset titlePositionAdjustment;
@property (nullable, nonatomic, copy) UIColor *iconColor;
@property (nonatomic) UIOffset badgePositionAdjustment;
@property (nullable, nonatomic, copy) UIColor *badgeBackgroundColor;
@property (nonatomic, copy) NSDictionary<NSAttributedStringKey, id> *badgeTextAttributes;
@property (nonatomic) UIOffset badgeTitlePositionAdjustment;
@end

@interface UITabBarItemAppearance : NSObject <NSCopying, NSCoding>
- (instancetype)initWithStyle:(UITabBarItemAppearanceStyle)style;
- (void)configureWithDefaultForStyle:(UITabBarItemAppearanceStyle)style;
@property (nonatomic, readonly) UITabBarItemStateAppearance *normal;
@property (nonatomic, readonly) UITabBarItemStateAppearance *selected;
@property (nonatomic, readonly) UITabBarItemStateAppearance *disabled;
@end

@interface UITabBarAppearance (UIKitAdditions)
@property (nonatomic, copy) UITabBarItemAppearance *stackedLayoutAppearance;
@property (nonatomic, copy) UITabBarItemAppearance *inlineLayoutAppearance;
@property (nonatomic, copy) UITabBarItemAppearance *compactInlineLayoutAppearance;
@property (nullable, nonatomic, copy) UIColor *selectionIndicatorTintColor;
@property (nullable, nonatomic, strong) UIImage *selectionIndicatorImage;
@property (nonatomic) UITabBarItemPositioning stackedItemPositioning;
@property (nonatomic) CGFloat stackedItemWidth;
@property (nonatomic) CGFloat stackedItemSpacing;
@end

#pragma mark - Bar items

@interface UIBarItem (UIKitAdditions)
@property (nullable, nonatomic, strong) UIImage *landscapeImagePhone;
@property (nullable, nonatomic, strong) UIImage *largeContentSizeImage;
@property (nonatomic) UIEdgeInsets imageInsets;
@property (nonatomic) UIEdgeInsets landscapeImagePhoneInsets;
@property (nonatomic) UIEdgeInsets largeContentSizeImageInsets;
@end

static const UIBarButtonItemStyle UIBarButtonItemStyleProminent = (UIBarButtonItemStyle)2;
static const UIBarButtonSystemItem UIBarButtonSystemItemWritingTools = (UIBarButtonSystemItem)25;

@interface UIBarButtonItemBadge : NSObject <NSCopying>
+ (instancetype)badgeWithCount:(NSUInteger)count;
+ (instancetype)badgeWithString:(NSString *)stringValue;
+ (instancetype)indicatorBadge;
@property (nonatomic, readonly, nullable, copy) NSString *stringValue;
@property (nullable, nonatomic, copy) UIColor *backgroundColor;
@property (nonatomic, copy) UIColor *foregroundColor;
@property (nullable, nonatomic, strong) UIFont *font;
@end

@interface UIBarButtonItem (UIKitAdditions)
- (instancetype)initWithImage:(nullable UIImage *)image landscapeImagePhone:(nullable UIImage *)landscapeImagePhone
                        style:(UIBarButtonItemStyle)style target:(nullable id)target action:(nullable SEL)action;
- (instancetype)initWithPrimaryAction:(nullable UIAction *)primaryAction;
- (instancetype)initWithPrimaryAction:(nullable UIAction *)primaryAction menu:(nullable UIMenu *)menu;
- (instancetype)initWithBarButtonSystemItem:(UIBarButtonSystemItem)systemItem primaryAction:(nullable UIAction *)primaryAction;
- (instancetype)initWithBarButtonSystemItem:(UIBarButtonSystemItem)systemItem menu:(nullable UIMenu *)menu;
- (instancetype)initWithBarButtonSystemItem:(UIBarButtonSystemItem)systemItem primaryAction:(nullable UIAction *)primaryAction
                                       menu:(nullable UIMenu *)menu;
- (instancetype)initWithTitle:(nullable NSString *)title menu:(nullable UIMenu *)menu;
- (instancetype)initWithImage:(nullable UIImage *)image menu:(nullable UIMenu *)menu;
- (instancetype)initWithTitle:(nullable NSString *)title image:(nullable UIImage *)image target:(nullable id)target
                       action:(nullable SEL)action menu:(nullable UIMenu *)menu;
@property (class, nonatomic, readonly) UIBarButtonItem *fixedSpaceItem;
- (UIBarButtonItemGroup *)creatingFixedGroup;
- (UIBarButtonItemGroup *)creatingMovableGroupWithCustomizationIdentifier:(NSString *)customizationIdentifier;
- (UIBarButtonItemGroup *)creatingOptionalGroupWithCustomizationIdentifier:(NSString *)customizationIdentifier
                                                    inDefaultCustomization:(BOOL)inDefaultCustomization;
@property (nullable, nonatomic, readonly, weak) UIBarButtonItemGroup *buttonGroup;
@property (nullable, nonatomic, copy) UIAction *primaryAction;
@property (nullable, nonatomic, copy) UIMenu *menu;
@property (nonatomic) NSInteger preferredMenuElementOrder;
@property (nonatomic) BOOL changesSelectionAsPrimaryAction;
@property (nonatomic, getter=isSelected) BOOL selected;
@property (nonatomic, getter=isHidden) BOOL hidden;
@property (nonatomic, getter=isSymbolAnimationEnabled) BOOL symbolAnimationEnabled;
@property (nullable, nonatomic, strong) UIMenuElement *menuRepresentation;
@property (nonatomic) BOOL hidesSharedBackground;
@property (nonatomic) BOOL sharesBackground;
@property (nullable, nonatomic, copy) NSString *identifier;
@property (nullable, nonatomic, copy) NSSet<NSString *> *possibleTitles;
@property (nullable, nonatomic, copy) UIBarButtonItemBadge *badge;

- (void)addSymbolEffect:(id)effect;
- (void)addSymbolEffect:(id)effect options:(id)options;
- (void)addSymbolEffect:(id)effect options:(id)options animated:(BOOL)animated;
- (void)removeSymbolEffectOfType:(id)effect;
- (void)removeSymbolEffectOfType:(id)effect options:(id)options;
- (void)removeSymbolEffectOfType:(id)effect options:(id)options animated:(BOOL)animated;
- (void)removeAllSymbolEffects;
- (void)removeAllSymbolEffectsWithOptions:(id)options;
- (void)removeAllSymbolEffectsWithOptions:(id)options animated:(BOOL)animated;
- (void)setSymbolImage:(UIImage *)symbolImage withContentTransition:(id)transition;
- (void)setSymbolImage:(UIImage *)symbolImage withContentTransition:(id)transition options:(id)options;

- (void)setBackgroundImage:(nullable UIImage *)image forState:(NSUInteger)state barMetrics:(UIBarMetrics)barMetrics;
- (nullable UIImage *)backgroundImageForState:(NSUInteger)state barMetrics:(UIBarMetrics)barMetrics;
- (void)setBackgroundImage:(nullable UIImage *)image forState:(NSUInteger)state style:(UIBarButtonItemStyle)style
                barMetrics:(UIBarMetrics)barMetrics;
- (nullable UIImage *)backgroundImageForState:(NSUInteger)state style:(UIBarButtonItemStyle)style barMetrics:(UIBarMetrics)barMetrics;
- (void)setBackgroundVerticalPositionAdjustment:(CGFloat)adjustment forBarMetrics:(UIBarMetrics)barMetrics;
- (CGFloat)backgroundVerticalPositionAdjustmentForBarMetrics:(UIBarMetrics)barMetrics;
- (void)setTitlePositionAdjustment:(UIOffset)adjustment forBarMetrics:(UIBarMetrics)barMetrics;
- (UIOffset)titlePositionAdjustmentForBarMetrics:(UIBarMetrics)barMetrics;
- (void)setBackButtonBackgroundImage:(nullable UIImage *)image forState:(NSUInteger)state barMetrics:(UIBarMetrics)barMetrics;
- (nullable UIImage *)backButtonBackgroundImageForState:(NSUInteger)state barMetrics:(UIBarMetrics)barMetrics;
- (void)setBackButtonTitlePositionAdjustment:(UIOffset)adjustment forBarMetrics:(UIBarMetrics)barMetrics;
- (UIOffset)backButtonTitlePositionAdjustmentForBarMetrics:(UIBarMetrics)barMetrics;
- (void)setBackButtonBackgroundVerticalPositionAdjustment:(CGFloat)adjustment forBarMetrics:(UIBarMetrics)barMetrics;
- (CGFloat)backButtonBackgroundVerticalPositionAdjustmentForBarMetrics:(UIBarMetrics)barMetrics;
@end

@interface UIBarButtonItemGroup (UIKitAdditions)
+ (instancetype)fixedGroupWithRepresentativeItem:(nullable UIBarButtonItem *)representativeItem
                                           items:(NSArray<UIBarButtonItem *> *)items;
+ (instancetype)movableGroupWithCustomizationIdentifier:(NSString *)customizationIdentifier
                                     representativeItem:(nullable UIBarButtonItem *)representativeItem
                                                  items:(NSArray<UIBarButtonItem *> *)items;
+ (instancetype)optionalGroupWithCustomizationIdentifier:(NSString *)customizationIdentifier
                                  inDefaultCustomization:(BOOL)inDefaultCustomization
                                      representativeItem:(nullable UIBarButtonItem *)representativeItem
                                                   items:(NSArray<UIBarButtonItem *> *)items;
+ (instancetype)groupWithFixedSpace;
@property (nonatomic, getter=isAlwaysAvailable) BOOL alwaysAvailable;
@property (nullable, nonatomic, strong) UIMenuElement *menuRepresentation;
@property (nonatomic, getter=isHidden) BOOL hidden;
@end

@interface UITabBarItem (UIKitAdditions)
- (void)setFinishedSelectedImage:(nullable UIImage *)selectedImage withFinishedUnselectedImage:(nullable UIImage *)unselectedImage;
- (nullable UIImage *)finishedSelectedImage;
- (nullable UIImage *)finishedUnselectedImage;
- (void)setBadgeTextAttributes:(nullable NSDictionary<NSAttributedStringKey, id> *)textAttributes forState:(NSUInteger)state;
- (nullable NSDictionary<NSAttributedStringKey, id> *)badgeTextAttributesForState:(NSUInteger)state;
@property (nonatomic) UIOffset titlePositionAdjustment;
@property (nullable, nonatomic, copy) UITabBarAppearance *standardAppearance;
@property (nullable, nonatomic, copy) UITabBarAppearance *scrollEdgeAppearance;
@end

#pragma mark - Navigation item

typedef NS_ENUM(NSInteger, UINavigationItemBackButtonDisplayMode) {
	UINavigationItemBackButtonDisplayModeDefault = 0,
	UINavigationItemBackButtonDisplayModeGeneric = 1,
	UINavigationItemBackButtonDisplayModeMinimal = 2,
};

typedef NS_ENUM(NSInteger, UINavigationItemSearchBarPlacement) {
	UINavigationItemSearchBarPlacementAutomatic,
	UINavigationItemSearchBarPlacementIntegrated,
	UINavigationItemSearchBarPlacementStacked,
	UINavigationItemSearchBarPlacementIntegratedCentered,
	UINavigationItemSearchBarPlacementIntegratedButton,
	UINavigationItemSearchBarPlacementInline = UINavigationItemSearchBarPlacementIntegrated,
};

typedef NS_ENUM(NSInteger, UINavigationItemStyle) {
	UINavigationItemStyleNavigator,
	UINavigationItemStyleBrowser,
	UINavigationItemStyleEditor,
};

static const UINavigationItemLargeTitleDisplayMode UINavigationItemLargeTitleDisplayModeInline =
	(UINavigationItemLargeTitleDisplayMode)3;

@protocol UINavigationItemRenameDelegate <NSObject>
- (void)navigationItem:(UINavigationItem *)navigationItem didEndRenamingWithTitle:(NSString *)title;
@optional
- (BOOL)navigationItemShouldBeginRenaming:(UINavigationItem *)navigationItem;
- (NSString *)navigationItem:(UINavigationItem *)navigationItem willBeginRenamingWithSuggestedTitle:(NSString *)title
               selectedRange:(NSRange *)selectedRange;
- (BOOL)navigationItem:(UINavigationItem *)navigationItem shouldEndRenamingWithTitle:(NSString *)title;
@end

@interface UINavigationItem (UIKitAdditions)
@property (nullable, nonatomic, copy) NSAttributedString *attributedTitle;
@property (nullable, nonatomic, copy) NSString *subtitle;
@property (nullable, nonatomic, copy) NSAttributedString *attributedSubtitle;
@property (nullable, nonatomic, strong) UIView *subtitleView;
@property (nullable, nonatomic, copy) NSString *largeTitle;
@property (nullable, nonatomic, copy) NSString *largeSubtitle;
@property (nullable, nonatomic, copy) NSAttributedString *largeAttributedSubtitle;
@property (nullable, nonatomic, strong) UIView *largeSubtitleView;
@property (nonatomic) UINavigationItemBackButtonDisplayMode backButtonDisplayMode;
@property (nullable, nonatomic, copy) UIAction *backAction;
@property (nullable, nonatomic, copy) UIMenu * _Nullable (^titleMenuProvider)(NSArray<UIMenuElement *> *suggestedActions);
@property (nullable, nonatomic, weak) id<UINavigationItemRenameDelegate> renameDelegate;
@property (nullable, nonatomic, copy) NSString *customizationIdentifier;
@property (nonatomic, copy) NSArray<UIBarButtonItemGroup *> *leadingItemGroups;
@property (nonatomic, copy) NSArray<UIBarButtonItemGroup *> *centerItemGroups;
@property (nonatomic, copy) NSArray<UIBarButtonItemGroup *> *trailingItemGroups;
@property (nullable, nonatomic, strong) UIBarButtonItemGroup *pinnedTrailingGroup;
@property (nullable, nonatomic, strong) UIMenuElement *additionalOverflowItems;
@property (nonatomic, readonly, nullable) id overflowPresentationSource;
@property (nonatomic) UINavigationItemStyle style;
@property (nonatomic) UINavigationItemSearchBarPlacement preferredSearchBarPlacement;
@property (nonatomic, readonly) UINavigationItemSearchBarPlacement searchBarPlacement;
@property (nonatomic, readonly) UIBarButtonItem *searchBarPlacementBarButtonItem;
@property (nonatomic) BOOL searchBarPlacementAllowsToolbarIntegration;
@property (nonatomic) BOOL searchBarPlacementAllowsExternalIntegration;
@property (nullable, nonatomic, copy) UINavigationBarAppearance *compactScrollEdgeAppearance;
@end

#pragma mark - Bars

typedef NS_ENUM(NSInteger, UINavigationBarNSToolbarSection) {
	UINavigationBarNSToolbarSectionNone,
	UINavigationBarNSToolbarSectionSidebar,
	UINavigationBarNSToolbarSectionSupplementary,
	UINavigationBarNSToolbarSectionContent,
};

@interface UINavigationBar (UIKitAdditions) <UIBarPositioning>
@property (nonatomic) UIBarStyle barStyle;
@property (nonatomic, readonly) UINavigationBarNSToolbarSection currentNSToolbarSection;
@property (nonatomic) UIBehavioralStyle preferredBehavioralStyle;
@property (nonatomic, readonly) UIBehavioralStyle behavioralStyle;
@property (nullable, nonatomic, strong) UIImage *shadowImage;
@property (nullable, nonatomic, copy) NSDictionary<NSAttributedStringKey, id> *largeTitleTextAttributes;
@property (nullable, nonatomic, strong) UIImage *backIndicatorImage;
@property (nullable, nonatomic, strong) UIImage *backIndicatorTransitionMaskImage;
@property (nullable, nonatomic, copy) UINavigationBarAppearance *compactScrollEdgeAppearance;
- (void)setBackgroundImage:(nullable UIImage *)backgroundImage forBarPosition:(UIBarPosition)barPosition
                barMetrics:(UIBarMetrics)barMetrics;
- (nullable UIImage *)backgroundImageForBarPosition:(UIBarPosition)barPosition barMetrics:(UIBarMetrics)barMetrics;
- (void)setBackgroundImage:(nullable UIImage *)backgroundImage forBarMetrics:(UIBarMetrics)barMetrics;
- (nullable UIImage *)backgroundImageForBarMetrics:(UIBarMetrics)barMetrics;
- (void)setTitleVerticalPositionAdjustment:(CGFloat)adjustment forBarMetrics:(UIBarMetrics)barMetrics;
- (CGFloat)titleVerticalPositionAdjustmentForBarMetrics:(UIBarMetrics)barMetrics;
@end

@protocol UIToolbarDelegate <UIBarPositioningDelegate>
@end

@interface UIToolbar (UIKitAdditions) <UIBarPositioning>
@property (nonatomic) UIBarStyle barStyle;
@property (nullable, nonatomic, weak) id<UIToolbarDelegate> delegate;
@property (nullable, nonatomic, copy) UIToolbarAppearance *compactAppearance;
@property (nullable, nonatomic, copy) UIToolbarAppearance *compactScrollEdgeAppearance;
- (void)setBackgroundImage:(nullable UIImage *)backgroundImage forToolbarPosition:(UIToolbarPosition)position
                barMetrics:(UIBarMetrics)barMetrics;
- (nullable UIImage *)backgroundImageForToolbarPosition:(UIToolbarPosition)position barMetrics:(UIBarMetrics)barMetrics;
- (void)setShadowImage:(nullable UIImage *)shadowImage forToolbarPosition:(UIToolbarPosition)position;
- (nullable UIImage *)shadowImageForToolbarPosition:(UIToolbarPosition)position;
@end

@interface UITabBar (UIKitAdditions)
- (void)beginCustomizingItems:(NSArray<UITabBarItem *> *)items;
- (BOOL)endCustomizingAnimated:(BOOL)animated;
@property (nonatomic, readonly, getter=isCustomizing) BOOL customizing;
@property (nullable, nonatomic, strong) UIColor *selectedImageTintColor;
@property (nullable, nonatomic, strong) UIImage *backgroundImage;
@property (nullable, nonatomic, strong) UIImage *selectionIndicatorImage;
@property (nullable, nonatomic, strong) UIImage *shadowImage;
@property (nonatomic) UITabBarItemPositioning itemPositioning;
@property (nonatomic) CGFloat itemWidth;
@property (nonatomic) CGFloat itemSpacing;
@property (nonatomic) UIBarStyle barStyle;
@end

@interface UINavigationController (UIKitAdditions)
- (instancetype)initWithNavigationBarClass:(nullable Class)navigationBarClass toolbarClass:(nullable Class)toolbarClass;
@property (nullable, nonatomic, readonly) UIGestureRecognizer *interactivePopGestureRecognizer;
@property (nullable, nonatomic, readonly) UIGestureRecognizer *interactiveContentPopGestureRecognizer;
@property (nonatomic) BOOL hidesBarsWhenKeyboardAppears;
@property (nonatomic) BOOL hidesBarsOnSwipe;
@property (nonatomic, readonly) UIGestureRecognizer *barHideOnSwipeGestureRecognizer;
@property (nonatomic) BOOL hidesBarsWhenVerticallyCompact;
@property (nonatomic) BOOL hidesBarsOnTap;
@property (nonatomic, readonly) UIGestureRecognizer *barHideOnTapGestureRecognizer;
@end

NS_ASSUME_NONNULL_END

#endif
