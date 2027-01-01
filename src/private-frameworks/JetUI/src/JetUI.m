/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <JetUI/JetUI.h>

#define CATEGORY(name, value) JUContentSizeCategory const JUContentSizeCategory##name = @"UICTContentSizeCategory" value;
CATEGORY(ExtraSmall, "XS")
CATEGORY(Small, "S")
CATEGORY(Medium, "M")
CATEGORY(Large, "L")
CATEGORY(ExtraLarge, "XL")
CATEGORY(ExtraExtraLarge, "XXL")
CATEGORY(ExtraExtraExtraLarge, "XXXL")
CATEGORY(AccessibilityMedium, "AccessibilityM")
CATEGORY(AccessibilityLarge, "AccessibilityL")
CATEGORY(AccessibilityExtraLarge, "AccessibilityXL")
CATEGORY(AccessibilityExtraExtraLarge, "AccessibilityXXL")
CATEGORY(AccessibilityExtraExtraExtraLarge, "AccessibilityXXXL")

const JUMeasurements JUMeasurementsZero = {{0, 0}, 0, 0};
const CGSize JUMeasuringSizeExpanded = {10000, 10000};

BOOL JUContentSizeCategoryIsAccessibilityCategory(JUContentSizeCategory category)
{
	return [category hasPrefix:@"UICTContentSizeCategoryAccessibility"];
}

BOOL JUMeasurementsEqual(JUMeasurements first, JUMeasurements second)
{
	return CGSizeEqualToSize(first.size, second.size) && first.firstBaseline == second.firstBaseline
		&& first.lastBaseline == second.lastBaseline;
}

@implementation JUTraitCollection {
	JUContentSizeCategory _category;
	JUTraitEnvironmentLayoutDirection _layoutDirection;
	JUUserInterfaceSizeClass _horizontalSizeClass;
}

- (instancetype)init
{
	if ((self = [super init]))
		_layoutDirection = JUTraitEnvironmentLayoutDirectionUnspecified;
	return self;
}

- (void)dealloc
{
	[_category release];
	[super dealloc];
}

- (JUContentSizeCategory)preferredContentSizeCategory
{
	return _category ?: JUContentSizeCategoryLarge;
}

- (JUTraitEnvironmentLayoutDirection)layoutDirection
{
	return _layoutDirection;
}

- (JUUserInterfaceSizeClass)horizontalSizeClass
{
	return _horizontalSizeClass;
}

+ (instancetype)traitCollectionWithPreferredContentSizeCategory:(JUContentSizeCategory)category
{
	JUTraitCollection *traits = [[[self alloc] init] autorelease];
	traits->_category = [category copy];
	return traits;
}

+ (instancetype)traitCollectionWithLayoutDirection:(JUTraitEnvironmentLayoutDirection)direction
{
	JUTraitCollection *traits = [[[self alloc] init] autorelease];
	traits->_layoutDirection = direction;
	return traits;
}

+ (instancetype)traitCollectionWithHorizontalSizeClass:(JUUserInterfaceSizeClass)sizeClass
{
	JUTraitCollection *traits = [[[self alloc] init] autorelease];
	traits->_horizontalSizeClass = sizeClass;
	return traits;
}

+ (instancetype)traitCollectionWithTraitsFromCollections:(NSArray<JUTraitCollection *> *)collections
{
	JUTraitCollection *traits = [[[self alloc] init] autorelease];
	for (JUTraitCollection *other in collections) {
		if (other->_category) {
			[traits->_category release];
			traits->_category = [other->_category copy];
		}
		if (other->_layoutDirection != JUTraitEnvironmentLayoutDirectionUnspecified)
			traits->_layoutDirection = other->_layoutDirection;
		if (other->_horizontalSizeClass != JUUserInterfaceSizeClassUnspecified)
			traits->_horizontalSizeClass = other->_horizontalSizeClass;
	}
	return traits;
}

@end

static JUTraitCollection *ju_traits_for_metrics(CGFloat width, BOOL rightToLeft)
{
	JUTraitEnvironmentLayoutDirection dir = rightToLeft
		? JUTraitEnvironmentLayoutDirectionRightToLeft
		: JUTraitEnvironmentLayoutDirectionLeftToRight;
	JUUserInterfaceSizeClass sizeClass = (width > 0 && width < 600)
		? JUUserInterfaceSizeClassCompact
		: JUUserInterfaceSizeClassRegular;
	return [JUTraitCollection traitCollectionWithTraitsFromCollections:@[
		[JUTraitCollection traitCollectionWithLayoutDirection:dir],
		[JUTraitCollection traitCollectionWithHorizontalSizeClass:sizeClass],
	]];
}

@implementation NSView (JetUI)

- (JUTraitCollection *)traitCollection
{
	// GUESS: the size class is the window's, so that a narrow view in a wide window is not compact.
	NSView *measured = self.window.contentView ?: self;
	return ju_traits_for_metrics(measured.bounds.size.width,
		self.userInterfaceLayoutDirection == NSUserInterfaceLayoutDirectionRightToLeft);
}

@end

@interface NSViewController (JetUI)
- (JUTraitCollection *)traitCollection;
@end

@implementation NSViewController (JetUI)

- (JUTraitCollection *)traitCollection
{
	if (self.isViewLoaded)
		return self.view.traitCollection;
	return ju_traits_for_metrics(0, NO);
}

@end

@implementation NSWindow (JetUI)

- (JUTraitCollection *)traitCollection
{
	if (self.contentView)
		return self.contentView.traitCollection;
	return ju_traits_for_metrics(self.frame.size.width, NO);
}

@end
