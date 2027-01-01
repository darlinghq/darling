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
#ifndef UIKIT_UIBARS_H
#define UIKIT_UIBARS_H

#import <UIKit/UIView.h>
#import <UIKit/UIControl.h>
#import <UIKit/UIImage.h>
#import <UIKit/UIAppearance.h>

NS_ASSUME_NONNULL_BEGIN

@class UIColor, UIViewController, UINavigationBar, UINavigationItem, UIToolbar, UITabBar, UITabBarItem, UIBarButtonItem;

typedef NS_ENUM(NSInteger, UIBarButtonItemStyle) {
	UIBarButtonItemStylePlain,
	UIBarButtonItemStyleBordered,
	UIBarButtonItemStyleDone,
};

typedef NS_ENUM(NSInteger, UIBarButtonSystemItem) {
	UIBarButtonSystemItemDone,
	UIBarButtonSystemItemCancel,
	UIBarButtonSystemItemEdit,
	UIBarButtonSystemItemSave,
	UIBarButtonSystemItemAdd,
	UIBarButtonSystemItemFlexibleSpace,
	UIBarButtonSystemItemFixedSpace,
	UIBarButtonSystemItemCompose,
	UIBarButtonSystemItemReply,
	UIBarButtonSystemItemAction,
	UIBarButtonSystemItemOrganize,
	UIBarButtonSystemItemBookmarks,
	UIBarButtonSystemItemSearch,
	UIBarButtonSystemItemRefresh,
	UIBarButtonSystemItemStop,
	UIBarButtonSystemItemCamera,
	UIBarButtonSystemItemTrash,
	UIBarButtonSystemItemPlay,
	UIBarButtonSystemItemPause,
	UIBarButtonSystemItemRewind,
	UIBarButtonSystemItemFastForward,
	UIBarButtonSystemItemUndo,
	UIBarButtonSystemItemRedo,
	UIBarButtonSystemItemPageCurl,
	UIBarButtonSystemItemClose,
};

@interface UIBarItem : NSObject
@property (nonatomic, getter=isEnabled) BOOL enabled;
@property (nullable, nonatomic, copy) NSString *title;
@property (nullable, nonatomic, strong) UIImage *image;
@property (nonatomic) NSInteger tag;
@property (nullable, nonatomic, copy) NSString *accessibilityIdentifier;
@property (nullable, nonatomic, copy) NSString *accessibilityLabel;
@property (nullable, nonatomic, copy) NSString *accessibilityHint;
- (void)setTitleTextAttributes:(nullable NSDictionary<NSAttributedStringKey, id> *)attributes forState:(UIControlState)state NS_SWIFT_NAME(setTitleTextAttributes(_:for:));
- (nullable NSDictionary<NSAttributedStringKey, id> *)titleTextAttributesForState:(UIControlState)state NS_SWIFT_NAME(titleTextAttributes(for:));
@end

@interface UIBarItem (UIAppearance) <UIAppearance>
@end

@interface UIBarButtonItem : UIBarItem
- (instancetype)initWithImage:(nullable UIImage *)image style:(UIBarButtonItemStyle)style target:(nullable id)target action:(nullable SEL)action;
- (instancetype)initWithTitle:(nullable NSString *)title style:(UIBarButtonItemStyle)style target:(nullable id)target action:(nullable SEL)action;
- (instancetype)initWithBarButtonSystemItem:(UIBarButtonSystemItem)systemItem target:(nullable id)target action:(nullable SEL)action;
- (instancetype)initWithCustomView:(UIView *)customView;
+ (instancetype)flexibleSpaceItem;
+ (instancetype)fixedSpaceItemOfWidth:(CGFloat)width;
@property (nonatomic) UIBarButtonItemStyle style;
@property (nonatomic) CGFloat width;
@property (nullable, nonatomic, strong) __kindof UIView *customView;
@property (nullable, nonatomic) SEL action;
@property (nullable, nonatomic, weak) id target;
@property (nullable, nonatomic, strong) UIColor *tintColor;
@property (nullable, nonatomic, copy) NSString *accessibilityIdentifier;
@property (nullable, nonatomic, copy) NSString *accessibilityLabel;
@property (nullable, nonatomic, copy) NSString *accessibilityHint;
@end

@interface UIBarButtonItemGroup : NSObject
- (instancetype)initWithBarButtonItems:(NSArray<UIBarButtonItem *> *)barButtonItems representativeItem:(nullable UIBarButtonItem *)representativeItem;
@property (nonatomic, copy) NSArray<UIBarButtonItem *> *barButtonItems;
@property (nullable, nonatomic, strong) UIBarButtonItem *representativeItem;
@property (nonatomic, readonly, getter=isDisplayingRepresentativeItem) BOOL displayingRepresentativeItem;
@end

typedef NS_ENUM(NSInteger, UITabBarSystemItem) {
	UITabBarSystemItemMore,
	UITabBarSystemItemFavorites,
	UITabBarSystemItemFeatured,
	UITabBarSystemItemTopRated,
	UITabBarSystemItemRecents,
	UITabBarSystemItemContacts,
	UITabBarSystemItemHistory,
	UITabBarSystemItemBookmarks,
	UITabBarSystemItemSearch,
	UITabBarSystemItemDownloads,
	UITabBarSystemItemMostRecent,
	UITabBarSystemItemMostViewed,
};

@interface UITabBarItem : UIBarItem
- (instancetype)initWithTitle:(nullable NSString *)title image:(nullable UIImage *)image tag:(NSInteger)tag;
- (instancetype)initWithTitle:(nullable NSString *)title image:(nullable UIImage *)image selectedImage:(nullable UIImage *)selectedImage;
- (instancetype)initWithTabBarSystemItem:(UITabBarSystemItem)systemItem tag:(NSInteger)tag;
@property (nullable, nonatomic, strong) UIImage *selectedImage;
@property (nullable, nonatomic, copy) NSString *badgeValue;
@property (nullable, nonatomic, copy) UIColor *badgeColor;
@end

typedef NS_ENUM(NSInteger, UINavigationItemLargeTitleDisplayMode) {
	UINavigationItemLargeTitleDisplayModeAutomatic,
	UINavigationItemLargeTitleDisplayModeAlways,
	UINavigationItemLargeTitleDisplayModeNever,
};

@class UINavigationBarAppearance;

@interface UINavigationItem : NSObject
- (instancetype)initWithTitle:(NSString *)title;
@property (nullable, nonatomic, copy) NSString *title;
@property (nullable, nonatomic, copy) NSString *prompt;
@property (nullable, nonatomic, strong) UIView *titleView;
@property (nonatomic) BOOL hidesBackButton;
@property (nonatomic) BOOL leftItemsSupplementBackButton;
@property (nullable, nonatomic, strong) UIBarButtonItem *backBarButtonItem;
@property (nullable, nonatomic, copy) NSString *backButtonTitle;
@property (nullable, nonatomic, copy) NSArray<UIBarButtonItem *> *leftBarButtonItems;
@property (nullable, nonatomic, copy) NSArray<UIBarButtonItem *> *rightBarButtonItems;
@property (nullable, nonatomic, strong) UIBarButtonItem *leftBarButtonItem;
@property (nullable, nonatomic, strong) UIBarButtonItem *rightBarButtonItem;
@property (nonatomic) UINavigationItemLargeTitleDisplayMode largeTitleDisplayMode;
@property (nullable, nonatomic, copy) UINavigationBarAppearance *standardAppearance;
@property (nullable, nonatomic, copy) UINavigationBarAppearance *compactAppearance;
@property (nullable, nonatomic, copy) UINavigationBarAppearance *scrollEdgeAppearance;
- (void)setLeftBarButtonItem:(nullable UIBarButtonItem *)item animated:(BOOL)animated;
- (void)setRightBarButtonItem:(nullable UIBarButtonItem *)item animated:(BOOL)animated;
- (void)setLeftBarButtonItems:(nullable NSArray<UIBarButtonItem *> *)items animated:(BOOL)animated;
- (void)setRightBarButtonItems:(nullable NSArray<UIBarButtonItem *> *)items animated:(BOOL)animated;
- (void)setHidesBackButton:(BOOL)hidesBackButton animated:(BOOL)animated;
@end

@interface UIBarAppearance : NSObject <NSCopying>
- (void)configureWithDefaultBackground;
- (void)configureWithOpaqueBackground;
- (void)configureWithTransparentBackground;
@property (nullable, nonatomic, copy) UIColor *backgroundColor;
@property (nullable, nonatomic, strong) UIImage *backgroundImage;
@property (nullable, nonatomic, copy) UIColor *shadowColor;
@property (nullable, nonatomic, strong) UIImage *shadowImage;
@end

@interface UINavigationBarAppearance : UIBarAppearance
@property (nonatomic, copy) NSDictionary<NSAttributedStringKey, id> *titleTextAttributes;
@property (nonatomic, copy) NSDictionary<NSAttributedStringKey, id> *largeTitleTextAttributes;
@end

@interface UIToolbarAppearance : UIBarAppearance
@end

@interface UITabBarAppearance : UIBarAppearance
@end

@protocol UINavigationBarDelegate <NSObject>
@optional
- (BOOL)navigationBar:(UINavigationBar *)navigationBar shouldPushItem:(UINavigationItem *)item;
- (void)navigationBar:(UINavigationBar *)navigationBar didPushItem:(UINavigationItem *)item;
- (BOOL)navigationBar:(UINavigationBar *)navigationBar shouldPopItem:(UINavigationItem *)item;
- (void)navigationBar:(UINavigationBar *)navigationBar didPopItem:(UINavigationItem *)item;
@end

@interface UINavigationBar : UIView
@property (nullable, nonatomic, weak) id<UINavigationBarDelegate> delegate;
@property (nullable, nonatomic, copy) NSArray<UINavigationItem *> *items;
@property (nullable, nonatomic, readonly, strong) UINavigationItem *topItem;
@property (nullable, nonatomic, readonly, strong) UINavigationItem *backItem;
- (void)setItems:(nullable NSArray<UINavigationItem *> *)items animated:(BOOL)animated;
- (void)pushNavigationItem:(UINavigationItem *)item animated:(BOOL)animated;
- (nullable UINavigationItem *)popNavigationItemAnimated:(BOOL)animated;
@property (nonatomic, getter=isTranslucent) BOOL translucent;
@property (nonatomic) BOOL prefersLargeTitles;
@property (nullable, nonatomic, strong) UIColor *barTintColor;
@property (nullable, nonatomic, copy) NSDictionary<NSAttributedStringKey, id> *titleTextAttributes;
@property (nonatomic, copy) UINavigationBarAppearance *standardAppearance;
@property (nullable, nonatomic, copy) UINavigationBarAppearance *compactAppearance;
@property (nullable, nonatomic, copy) UINavigationBarAppearance *scrollEdgeAppearance;
@end

@interface UIToolbar : UIView
@property (nullable, nonatomic, copy) NSArray<UIBarButtonItem *> *items;
- (void)setItems:(nullable NSArray<UIBarButtonItem *> *)items animated:(BOOL)animated;
@property (nonatomic, getter=isTranslucent) BOOL translucent;
@property (nullable, nonatomic, strong) UIColor *barTintColor;
@property (nonatomic, copy) UIToolbarAppearance *standardAppearance;
@property (nullable, nonatomic, copy) UIToolbarAppearance *scrollEdgeAppearance;
@end

@protocol UITabBarDelegate <NSObject>
@optional
- (void)tabBar:(UITabBar *)tabBar didSelectItem:(UITabBarItem *)item;
@end

@interface UITabBar : UIView
@property (nullable, nonatomic, weak) id<UITabBarDelegate> delegate;
@property (nullable, nonatomic, copy) NSArray<UITabBarItem *> *items;
- (void)setItems:(nullable NSArray<UITabBarItem *> *)items animated:(BOOL)animated;
@property (nullable, nonatomic, weak) UITabBarItem *selectedItem;
@property (nonatomic, getter=isTranslucent) BOOL translucent;
@property (nullable, nonatomic, strong) UIColor *barTintColor;
@property (nullable, nonatomic, copy) UIColor *unselectedItemTintColor;
@property (nonatomic, copy) UITabBarAppearance *standardAppearance;
@property (nullable, nonatomic, copy) UITabBarAppearance *scrollEdgeAppearance;
@end

NS_ASSUME_NONNULL_END

#endif
