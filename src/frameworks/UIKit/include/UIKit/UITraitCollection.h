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
#ifndef UIKIT_UITRAITCOLLECTION_H
#define UIKIT_UITRAITCOLLECTION_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <UIKit/UIKitDefines.h>
#import <UIKit/UIDevice.h>
#import <UIKit/UIContentSizeCategory.h>
#import <UIKit/UIColor.h>
#import <UIKit/UIView.h>
#import <UIKit/UIViewController.h>
#import <UIKit/UIScreen.h>
#import <UIKit/UIWindowScene.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UIUserInterfaceStyle) {
	UIUserInterfaceStyleUnspecified,
	UIUserInterfaceStyleLight,
	UIUserInterfaceStyleDark,
};

typedef NS_ENUM(NSInteger, UIUserInterfaceSizeClass) {
	UIUserInterfaceSizeClassUnspecified,
	UIUserInterfaceSizeClassCompact,
	UIUserInterfaceSizeClassRegular,
};

typedef NS_ENUM(NSInteger, UIUserInterfaceLevel) {
	UIUserInterfaceLevelUnspecified = -1,
	UIUserInterfaceLevelBase,
	UIUserInterfaceLevelElevated,
};

typedef NS_ENUM(NSInteger, UIAccessibilityContrast) {
	UIAccessibilityContrastUnspecified = -1,
	UIAccessibilityContrastNormal,
	UIAccessibilityContrastHigh,
};

typedef NS_ENUM(NSInteger, UITraitEnvironmentLayoutDirection) {
	UITraitEnvironmentLayoutDirectionUnspecified = -1,
	UITraitEnvironmentLayoutDirectionLeftToRight,
	UITraitEnvironmentLayoutDirectionRightToLeft,
};

typedef NS_ENUM(NSInteger, UIDisplayGamut) {
	UIDisplayGamutUnspecified = -1,
	UIDisplayGamutSRGB,
	UIDisplayGamutP3,
};

typedef NS_ENUM(NSInteger, UIUserInterfaceActiveAppearance) {
	UIUserInterfaceActiveAppearanceUnspecified = -1,
	UIUserInterfaceActiveAppearanceInactive,
	UIUserInterfaceActiveAppearanceActive,
};

@class UITraitCollection;

/* The traits an application can register for. */
@protocol UITraitDefinition <NSObject>
@end
typedef Class UITrait;

#define UIKIT_DECLARE_TRAIT(name) UIKIT_EXTERN_CLASS @interface name : NSObject <UITraitDefinition> @end
#define UIKIT_EXTERN_CLASS __attribute__((visibility("default")))
UIKIT_DECLARE_TRAIT(UITraitUserInterfaceIdiom)
UIKIT_DECLARE_TRAIT(UITraitUserInterfaceStyle)
UIKIT_DECLARE_TRAIT(UITraitUserInterfaceLevel)
UIKIT_DECLARE_TRAIT(UITraitActiveAppearance)
UIKIT_DECLARE_TRAIT(UITraitHorizontalSizeClass)
UIKIT_DECLARE_TRAIT(UITraitVerticalSizeClass)
UIKIT_DECLARE_TRAIT(UITraitDisplayScale)
UIKIT_DECLARE_TRAIT(UITraitDisplayGamut)
UIKIT_DECLARE_TRAIT(UITraitAccessibilityContrast)
UIKIT_DECLARE_TRAIT(UITraitPreferredContentSizeCategory)
UIKIT_DECLARE_TRAIT(UITraitLayoutDirection)
#undef UIKIT_DECLARE_TRAIT

@interface UITraitCollection : NSObject <NSCopying>

@property (class, nonatomic, strong) UITraitCollection *currentTraitCollection;

@property (nonatomic, readonly) UIUserInterfaceIdiom userInterfaceIdiom;
@property (nonatomic, readonly) UIUserInterfaceStyle userInterfaceStyle;
@property (nonatomic, readonly) UIUserInterfaceLevel userInterfaceLevel;
@property (nonatomic, readonly) UIUserInterfaceSizeClass horizontalSizeClass;
@property (nonatomic, readonly) UIUserInterfaceSizeClass verticalSizeClass;
@property (nonatomic, readonly) CGFloat displayScale;
@property (nonatomic, readonly) UIDisplayGamut displayGamut;
@property (nonatomic, readonly) UIAccessibilityContrast accessibilityContrast;
@property (nonatomic, readonly) UIContentSizeCategory preferredContentSizeCategory;
@property (nonatomic, readonly) UITraitEnvironmentLayoutDirection layoutDirection;
@property (nonatomic, readonly) UIUserInterfaceActiveAppearance activeAppearance;

+ (UITraitCollection *)traitCollectionWithUserInterfaceIdiom:(UIUserInterfaceIdiom)idiom;
+ (UITraitCollection *)traitCollectionWithUserInterfaceStyle:(UIUserInterfaceStyle)userInterfaceStyle;
+ (UITraitCollection *)traitCollectionWithUserInterfaceLevel:(UIUserInterfaceLevel)userInterfaceLevel;
+ (UITraitCollection *)traitCollectionWithHorizontalSizeClass:(UIUserInterfaceSizeClass)horizontalSizeClass;
+ (UITraitCollection *)traitCollectionWithVerticalSizeClass:(UIUserInterfaceSizeClass)verticalSizeClass;
+ (UITraitCollection *)traitCollectionWithDisplayScale:(CGFloat)scale;
+ (UITraitCollection *)traitCollectionWithDisplayGamut:(UIDisplayGamut)displayGamut;
+ (UITraitCollection *)traitCollectionWithAccessibilityContrast:(UIAccessibilityContrast)accessibilityContrast;
+ (UITraitCollection *)traitCollectionWithPreferredContentSizeCategory:(UIContentSizeCategory)preferredContentSizeCategory;
+ (UITraitCollection *)traitCollectionWithLayoutDirection:(UITraitEnvironmentLayoutDirection)layoutDirection;
+ (UITraitCollection *)traitCollectionWithTraitsFromCollections:(NSArray<UITraitCollection *> *)traitCollections;

- (BOOL)containsTraitsInCollection:(nullable UITraitCollection *)trait;
- (BOOL)hasDifferentColorAppearanceComparedToTraitCollection:(nullable UITraitCollection *)traitCollection NS_SWIFT_NAME(hasDifferentColorAppearance(comparedTo:));
- (void)performAsCurrentTraitCollection:(void (NS_NOESCAPE ^)(void))actions;

@end

@protocol UITraitChangeRegistration <NSObject, NSCopying>
@end

typedef void (^UITraitChangeHandler)(id traitEnvironment, UITraitCollection *previousCollection);

@protocol UITraitChangeObservable <NSObject>
- (id<UITraitChangeRegistration>)registerForTraitChanges:(NSArray<UITrait> *)traits withHandler:(UITraitChangeHandler)handler;
- (id<UITraitChangeRegistration>)registerForTraitChanges:(NSArray<UITrait> *)traits withTarget:(id)target action:(SEL)action;
- (id<UITraitChangeRegistration>)registerForTraitChanges:(NSArray<UITrait> *)traits withAction:(SEL)action;
- (void)unregisterForTraitChanges:(id<UITraitChangeRegistration>)registration;
@end

@protocol UITraitEnvironment <NSObject>
@property (nonatomic, readonly) UITraitCollection *traitCollection;
- (void)traitCollectionDidChange:(nullable UITraitCollection *)previousTraitCollection;
@end

@interface UIView (UITraitEnvironment) <UITraitEnvironment, UITraitChangeObservable>
@property (nonatomic) UIUserInterfaceStyle overrideUserInterfaceStyle;
@end

@interface UIViewController (UITraitEnvironment) <UITraitEnvironment, UITraitChangeObservable>
@property (nonatomic) UIUserInterfaceStyle overrideUserInterfaceStyle;
@end

@interface UIScreen (UITraitEnvironment) <UITraitEnvironment>
@end

@interface UIWindowScene (UITraitEnvironment) <UITraitEnvironment, UITraitChangeObservable>
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UITRAITCOLLECTION_H */
