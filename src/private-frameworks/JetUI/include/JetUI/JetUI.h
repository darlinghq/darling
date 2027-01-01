/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef DARLING_JETUI_H
#define DARLING_JETUI_H

/* The C and Objective-C types that the Swift API of JetUI names. */
#import <AppKit/AppKit.h>

NS_ASSUME_NONNULL_BEGIN

typedef NSString *JUContentSizeCategory __attribute__((swift_newtype(enum)));

extern JUContentSizeCategory const JUContentSizeCategoryExtraSmall;
extern JUContentSizeCategory const JUContentSizeCategorySmall;
extern JUContentSizeCategory const JUContentSizeCategoryMedium;
extern JUContentSizeCategory const JUContentSizeCategoryLarge;
extern JUContentSizeCategory const JUContentSizeCategoryExtraLarge;
extern JUContentSizeCategory const JUContentSizeCategoryExtraExtraLarge;
extern JUContentSizeCategory const JUContentSizeCategoryExtraExtraExtraLarge;
extern JUContentSizeCategory const JUContentSizeCategoryAccessibilityMedium;
extern JUContentSizeCategory const JUContentSizeCategoryAccessibilityLarge;
extern JUContentSizeCategory const JUContentSizeCategoryAccessibilityExtraLarge;
extern JUContentSizeCategory const JUContentSizeCategoryAccessibilityExtraExtraLarge;
extern JUContentSizeCategory const JUContentSizeCategoryAccessibilityExtraExtraExtraLarge;

BOOL JUContentSizeCategoryIsAccessibilityCategory(JUContentSizeCategory category);

typedef NS_ENUM(NSInteger, JUTraitEnvironmentLayoutDirection) {
	JUTraitEnvironmentLayoutDirectionUnspecified = -1,
	JUTraitEnvironmentLayoutDirectionLeftToRight = 0,
	JUTraitEnvironmentLayoutDirectionRightToLeft = 1,
};

typedef NS_ENUM(NSInteger, JUUserInterfaceSizeClass) {
	JUUserInterfaceSizeClassUnspecified = 0,
	JUUserInterfaceSizeClassCompact = 1,
	JUUserInterfaceSizeClassRegular = 2,
};

typedef struct JUMeasurements {
	CGSize size;
	/* Both are distances from the top edge. */
	CGFloat firstBaseline;
	CGFloat lastBaseline;
} JUMeasurements;

extern const JUMeasurements JUMeasurementsZero;
BOOL JUMeasurementsEqual(JUMeasurements first, JUMeasurements second);
/* The size to measure with when the content may take all the room it wants. */
extern const CGSize JUMeasuringSizeExpanded;

@interface JUTraitCollection : NSObject
@property (nonatomic, readonly, copy) JUContentSizeCategory preferredContentSizeCategory;
@property (nonatomic, readonly) JUTraitEnvironmentLayoutDirection layoutDirection;
@property (nonatomic, readonly) JUUserInterfaceSizeClass horizontalSizeClass;
+ (instancetype)traitCollectionWithPreferredContentSizeCategory:(JUContentSizeCategory)category;
+ (instancetype)traitCollectionWithLayoutDirection:(JUTraitEnvironmentLayoutDirection)direction;
+ (instancetype)traitCollectionWithHorizontalSizeClass:(JUUserInterfaceSizeClass)sizeClass;
/* For each trait, the last collection that specifies it wins. */
+ (instancetype)traitCollectionWithTraitsFromCollections:(NSArray<JUTraitCollection *> *)collections;
@end

/* NSViewController answers traitCollection too, undeclared here: JetTraitsViewController declares its own in Swift. */
@interface NSView (JetUI)
@property (nonatomic, readonly) JUTraitCollection *traitCollection;
@end

@interface NSWindow (JetUI)
@property (nonatomic, readonly) JUTraitCollection *traitCollection;
@end

NS_ASSUME_NONNULL_END

#endif
