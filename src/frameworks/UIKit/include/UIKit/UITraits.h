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
#ifndef UIKIT_UITRAITS_H
#define UIKIT_UITRAITS_H

#import <UIKit/UIInterface.h>
#import <UIKit/UITouch.h>
#import <UIKit/UITraitCollection.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UISceneCaptureState) {
	UISceneCaptureStateUnspecified = -1,
	UISceneCaptureStateInactive,
	UISceneCaptureStateActive,
};

typedef NS_ENUM(NSInteger, UIListEnvironment) {
	UIListEnvironmentUnspecified,
	UIListEnvironmentNone,
	UIListEnvironmentPlain,
	UIListEnvironmentGrouped,
	UIListEnvironmentInsetGrouped,
	UIListEnvironmentSidebar,
	UIListEnvironmentSidebarPlain,
};

typedef NS_ENUM(NSInteger, UITabAccessoryEnvironment) {
	UITabAccessoryEnvironmentUnspecified,
	UITabAccessoryEnvironmentNone,
	UITabAccessoryEnvironmentRegular,
	UITabAccessoryEnvironmentInline,
};

typedef NS_ENUM(NSInteger, UISplitViewControllerLayoutEnvironment) {
	UISplitViewControllerLayoutEnvironmentNone,
	UISplitViewControllerLayoutEnvironmentExpanded,
	UISplitViewControllerLayoutEnvironmentCollapsed,
};

/* The kinds of value a trait holds.  The identifier and name are optional; an
 * application's own trait class declares its defaultValue. */
@protocol UICGFloatTraitDefinition <UITraitDefinition>
@property (class, nonatomic, readonly) CGFloat defaultValue;
@end
typedef Class<UICGFloatTraitDefinition> UICGFloatTrait;

@protocol UINSIntegerTraitDefinition <UITraitDefinition>
@property (class, nonatomic, readonly) NSInteger defaultValue;
@end
typedef Class<UINSIntegerTraitDefinition> UINSIntegerTrait;

@protocol UIObjectTraitDefinition <UITraitDefinition>
@property (class, nonatomic, readonly, nullable) id<NSObject> defaultValue;
@end
typedef Class<UIObjectTraitDefinition> UIObjectTrait;

#define UIKIT_DECLARE_TRAIT(name, protocol) \
	__attribute__((visibility("default"))) @interface name : NSObject <protocol> @end
UIKIT_DECLARE_TRAIT(UITraitForceTouchCapability, UINSIntegerTraitDefinition)
UIKIT_DECLARE_TRAIT(UITraitLegibilityWeight, UINSIntegerTraitDefinition)
UIKIT_DECLARE_TRAIT(UITraitToolbarItemPresentationSize, UINSIntegerTraitDefinition)
UIKIT_DECLARE_TRAIT(UITraitImageDynamicRange, UINSIntegerTraitDefinition)
UIKIT_DECLARE_TRAIT(UITraitTypesettingLanguage, UIObjectTraitDefinition)
UIKIT_DECLARE_TRAIT(UITraitSceneCaptureState, UINSIntegerTraitDefinition)
UIKIT_DECLARE_TRAIT(UITraitHDRHeadroomUsageLimit, UINSIntegerTraitDefinition)
UIKIT_DECLARE_TRAIT(UITraitResolvesNaturalAlignmentWithBaseWritingDirection, UIObjectTraitDefinition)
UIKIT_DECLARE_TRAIT(UITraitListEnvironment, UINSIntegerTraitDefinition)
#undef UIKIT_DECLARE_TRAIT

@protocol UIMutableTraits <NSObject>
- (void)setCGFloatValue:(CGFloat)value forTrait:(UICGFloatTrait)trait;
- (CGFloat)valueForCGFloatTrait:(UICGFloatTrait)trait;
- (void)setNSIntegerValue:(NSInteger)value forTrait:(UINSIntegerTrait)trait;
- (NSInteger)valueForNSIntegerTrait:(UINSIntegerTrait)trait;
- (void)setObject:(nullable id<NSObject>)object forTrait:(UIObjectTrait)trait;
- (nullable __kindof id<NSObject>)objectForTrait:(UIObjectTrait)trait;
@property (nonatomic) UIUserInterfaceIdiom userInterfaceIdiom;
@property (nonatomic) UIUserInterfaceStyle userInterfaceStyle;
@property (nonatomic) UITraitEnvironmentLayoutDirection layoutDirection;
@property (nonatomic) CGFloat displayScale;
@property (nonatomic) UIUserInterfaceSizeClass horizontalSizeClass;
@property (nonatomic) UIUserInterfaceSizeClass verticalSizeClass;
@property (nonatomic) UIForceTouchCapability forceTouchCapability;
@property (nonatomic, copy) UIContentSizeCategory preferredContentSizeCategory;
@property (nonatomic) UIDisplayGamut displayGamut;
@property (nonatomic) UIAccessibilityContrast accessibilityContrast;
@property (nonatomic) UIUserInterfaceLevel userInterfaceLevel;
@property (nonatomic) UILegibilityWeight legibilityWeight;
@property (nonatomic) UIUserInterfaceActiveAppearance activeAppearance;
@property (nonatomic) UINSToolbarItemPresentationSize toolbarItemPresentationSize;
@property (nonatomic) UIImageDynamicRange imageDynamicRange;
@property (nonatomic) UISceneCaptureState sceneCaptureState;
@property (nonatomic, copy) NSString *typesettingLanguage;
@property (nonatomic) UIListEnvironment listEnvironment;
@property (nonatomic) UITabAccessoryEnvironment tabAccessoryEnvironment;
@property (nonatomic) UISplitViewControllerLayoutEnvironment splitViewControllerLayoutEnvironment;
@property (nonatomic) BOOL resolvesNaturalAlignmentWithBaseWritingDirection;
@end

typedef void (^UITraitMutations)(id<UIMutableTraits> mutableTraits);

/* The traits a view or view controller sets for itself and what is below it. */
@protocol UITraitOverrides <UIMutableTraits>
- (BOOL)containsTrait:(UITrait)trait;
- (void)removeTrait:(UITrait)trait;
@end

@interface UITraitCollection (UIKitCoreTraits) <NSSecureCoding>
- (nullable instancetype)initWithCoder:(NSCoder *)coder;
+ (UITraitCollection *)traitCollectionWithForceTouchCapability:(UIForceTouchCapability)capability;
+ (UITraitCollection *)traitCollectionWithLegibilityWeight:(UILegibilityWeight)weight;
+ (UITraitCollection *)traitCollectionWithActiveAppearance:(UIUserInterfaceActiveAppearance)appearance;
+ (UITraitCollection *)traitCollectionWithToolbarItemPresentationSize:(UINSToolbarItemPresentationSize)size;
+ (UITraitCollection *)traitCollectionWithImageDynamicRange:(UIImageDynamicRange)range;
+ (UITraitCollection *)traitCollectionWithTypesettingLanguage:(NSString *)language;
+ (UITraitCollection *)traitCollectionWithSceneCaptureState:(UISceneCaptureState)state;
+ (UITraitCollection *)traitCollectionWithListEnvironment:(UIListEnvironment)environment;
+ (UITraitCollection *)traitCollectionWithTabAccessoryEnvironment:(UITabAccessoryEnvironment)environment;
+ (UITraitCollection *)traitCollectionWithHDRHeadroomUsageLimit:(UIHDRHeadroomUsageLimit)limit;
+ (UITraitCollection *)traitCollectionWithResolvesNaturalAlignmentWithBaseWritingDirection:(BOOL)resolves;
@property (nonatomic, readonly) UIForceTouchCapability forceTouchCapability;
@property (nonatomic, readonly) UILegibilityWeight legibilityWeight;
@property (nonatomic, readonly) UINSToolbarItemPresentationSize toolbarItemPresentationSize;
@property (nonatomic, readonly) UIImageDynamicRange imageDynamicRange;
@property (nonatomic, readonly) NSString *typesettingLanguage;
@property (nonatomic, readonly) UISceneCaptureState sceneCaptureState;
@property (nonatomic, readonly) UIListEnvironment listEnvironment;
@property (nonatomic, readonly) UITabAccessoryEnvironment tabAccessoryEnvironment;
@property (nonatomic, readonly) UISplitViewControllerLayoutEnvironment splitViewControllerLayoutEnvironment;
@property (nonatomic, readonly) UIHDRHeadroomUsageLimit hdrHeadroomUsageLimit;
@property (nonatomic, readonly) BOOL resolvesNaturalAlignmentWithBaseWritingDirection;

/* For Swift: the trait is unspecified in the result. */
- (UITraitCollection *)darlingTraitsWithoutTrait:(Class)trait;
+ (UITraitCollection *)traitCollectionWithTraits:(NS_NOESCAPE UITraitMutations)mutations;
- (UITraitCollection *)traitCollectionByModifyingTraits:(NS_NOESCAPE UITraitMutations)mutations NS_REFINED_FOR_SWIFT;
+ (UITraitCollection *)traitCollectionWithCGFloatValue:(CGFloat)value forTrait:(UICGFloatTrait)trait;
- (UITraitCollection *)traitCollectionByReplacingCGFloatValue:(CGFloat)value forTrait:(UICGFloatTrait)trait;
- (CGFloat)valueForCGFloatTrait:(UICGFloatTrait)trait;
+ (UITraitCollection *)traitCollectionWithNSIntegerValue:(NSInteger)value forTrait:(UINSIntegerTrait)trait;
- (UITraitCollection *)traitCollectionByReplacingNSIntegerValue:(NSInteger)value forTrait:(UINSIntegerTrait)trait;
- (NSInteger)valueForNSIntegerTrait:(UINSIntegerTrait)trait;
+ (UITraitCollection *)traitCollectionWithObject:(nullable id<NSObject>)object forTrait:(UIObjectTrait)trait;
- (UITraitCollection *)traitCollectionByReplacingObject:(nullable id<NSObject>)object forTrait:(UIObjectTrait)trait;
- (nullable __kindof id<NSObject>)objectForTrait:(UIObjectTrait)trait;
- (NSSet<UITrait> *)changedTraitsFromTraitCollection:(nullable UITraitCollection *)traitCollection NS_REFINED_FOR_SWIFT;
@property (class, nonatomic, readonly) NSArray<UITrait> *systemTraitsAffectingColorAppearance NS_REFINED_FOR_SWIFT;
@property (class, nonatomic, readonly) NSArray<UITrait> *systemTraitsAffectingImageLookup;
@end

@interface UIView (UITraitOverrides)
@property (nonatomic, readonly) id<UITraitOverrides> traitOverrides NS_REFINED_FOR_SWIFT;
- (void)updateTraitsIfNeeded;
@end

@interface UIViewController (UITraitOverrides)
@property (nonatomic, readonly) id<UITraitOverrides> traitOverrides NS_REFINED_FOR_SWIFT;
- (void)updateTraitsIfNeeded;
@end

@class UIWindowScene, UIPresentationController;

@interface UIWindowScene (UITraitOverrides)
@property (nonatomic, readonly) id<UITraitOverrides> traitOverrides NS_REFINED_FOR_SWIFT;
@end

@interface UIPresentationController (UITraitOverrides)
@property (nonatomic, readonly) UITraitCollection *traitCollection;
@property (nonatomic, readonly) id<UITraitOverrides> traitOverrides NS_REFINED_FOR_SWIFT;
@end

NS_ASSUME_NONNULL_END

#endif
