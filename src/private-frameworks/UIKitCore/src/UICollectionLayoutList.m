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
/* List layout: the list configuration, its separators and the compositional
 * sections built from it. */
#import "UIKitListsPrivate.h"
#import <objc/runtime.h>
#import <QuartzCore/QuartzCore.h>

const NSDirectionalEdgeInsets UIListSeparatorAutomaticInsets = { CGFLOAT_MAX, CGFLOAT_MAX, CGFLOAT_MAX, CGFLOAT_MAX };

@implementation UIListSeparatorConfiguration

@synthesize topSeparatorVisibility = _topSeparatorVisibility, bottomSeparatorVisibility = _bottomSeparatorVisibility;
@synthesize topSeparatorInsets = _topSeparatorInsets, bottomSeparatorInsets = _bottomSeparatorInsets;
@synthesize color = _color, multipleSelectionColor = _multipleSelectionColor, visualEffect = _visualEffect;

- (instancetype)initWithListAppearance:(UICollectionLayoutListAppearance)appearance
{
	if ((self = [super init])) {
		_topSeparatorInsets = _bottomSeparatorInsets = UIListSeparatorAutomaticInsets;
		_color = [UIColor colorWithWhite:0.78 alpha:1];
		_multipleSelectionColor = [UIColor colorWithWhite:0.78 alpha:1];
	}
	return self;
}

- (id)copyWithZone:(NSZone *)zone
{
	UIListSeparatorConfiguration *copy = [[[self class] allocWithZone:zone] initWithListAppearance:0];
	copy.topSeparatorVisibility = _topSeparatorVisibility;
	copy.bottomSeparatorVisibility = _bottomSeparatorVisibility;
	copy.topSeparatorInsets = _topSeparatorInsets;
	copy.bottomSeparatorInsets = _bottomSeparatorInsets;
	copy.color = _color;
	copy.multipleSelectionColor = _multipleSelectionColor;
	copy.visualEffect = _visualEffect;
	return copy;
}

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [self initWithListAppearance:0])) {
		_topSeparatorVisibility = [coder decodeIntegerForKey:@"top"];
		_bottomSeparatorVisibility = [coder decodeIntegerForKey:@"bottom"];
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeInteger:_topSeparatorVisibility forKey:@"top"];
	[coder encodeInteger:_bottomSeparatorVisibility forKey:@"bottom"];
}

@end

@implementation UICollectionLayoutListConfiguration {
	UICollectionLayoutListAppearance _appearance;
}

@synthesize showsSeparators = _showsSeparators, separatorConfiguration = _separatorConfiguration;
@synthesize itemSeparatorHandler = _itemSeparatorHandler, backgroundColor = _backgroundColor;
@synthesize leadingSwipeActionsConfigurationProvider = _leadingSwipeActionsConfigurationProvider;
@synthesize trailingSwipeActionsConfigurationProvider = _trailingSwipeActionsConfigurationProvider;
@synthesize headerMode = _headerMode, footerMode = _footerMode, headerTopPadding = _headerTopPadding;
@synthesize contentHuggingElements = _contentHuggingElements;

- (instancetype)initWithAppearance:(UICollectionLayoutListAppearance)appearance
{
	if ((self = [super init])) {
		_appearance = appearance;
		_showsSeparators = appearance != UICollectionLayoutListAppearanceSidebar;
		_separatorConfiguration = [[UIListSeparatorConfiguration alloc] initWithListAppearance:appearance];
		_headerTopPadding = UITableViewAutomaticDimension;
	}
	return self;
}

- (UICollectionLayoutListAppearance)appearance { return _appearance; }

- (id)copyWithZone:(NSZone *)zone
{
	UICollectionLayoutListConfiguration *copy = [[[self class] allocWithZone:zone] initWithAppearance:_appearance];
	copy.showsSeparators = _showsSeparators;
	copy.separatorConfiguration = _separatorConfiguration;
	copy.itemSeparatorHandler = _itemSeparatorHandler;
	copy.backgroundColor = _backgroundColor;
	copy.leadingSwipeActionsConfigurationProvider = _leadingSwipeActionsConfigurationProvider;
	copy.trailingSwipeActionsConfigurationProvider = _trailingSwipeActionsConfigurationProvider;
	copy.headerMode = _headerMode;
	copy.footerMode = _footerMode;
	copy.headerTopPadding = _headerTopPadding;
	copy.contentHuggingElements = _contentHuggingElements;
	return copy;
}

@end

static char listKey;

UICollectionLayoutListConfiguration *_UIKitListConfigurationOfSection(NSCollectionLayoutSection *section)
{
	return objc_getAssociatedObject(section, &listKey);
}

static NSCollectionLayoutBoundarySupplementaryItem *boundary(NSString *kind, NSRectAlignment alignment, CGFloat height)
{
	NSCollectionLayoutSize *size = [NSCollectionLayoutSize
		sizeWithWidthDimension:[NSCollectionLayoutDimension fractionalWidthDimension:1]
		       heightDimension:[NSCollectionLayoutDimension estimatedDimension:height]];
	return [NSCollectionLayoutBoundarySupplementaryItem boundarySupplementaryItemWithLayoutSize:size
	                                                                                elementKind:kind alignment:alignment];
}

@implementation NSCollectionLayoutSection (UICollectionLayoutListSection)

+ (instancetype)sectionWithListConfiguration:(UICollectionLayoutListConfiguration *)configuration
                           layoutEnvironment:(id<NSCollectionLayoutEnvironment>)environment
{
	NSCollectionLayoutSize *size = [NSCollectionLayoutSize
		sizeWithWidthDimension:[NSCollectionLayoutDimension fractionalWidthDimension:1]
		       heightDimension:[NSCollectionLayoutDimension estimatedDimension:44]];
	NSCollectionLayoutItem *item = [NSCollectionLayoutItem itemWithLayoutSize:size];
	NSCollectionLayoutGroup *group = [NSCollectionLayoutGroup verticalGroupWithLayoutSize:size subitems:@[item]];
	NSCollectionLayoutSection *section = [NSCollectionLayoutSection sectionWithGroup:group];
	UICollectionLayoutListAppearance appearance = configuration.appearance;
	BOOL grouped = appearance == UICollectionLayoutListAppearanceGrouped
		|| appearance == UICollectionLayoutListAppearanceInsetGrouped;
	CGFloat side = appearance == UICollectionLayoutListAppearanceInsetGrouped ? 16 : 0;
	CGFloat top = grouped ? (configuration.headerMode == UICollectionLayoutListHeaderModeSupplementary ? 0 : 35) : 0;
	[section setContentInsets:NSDirectionalEdgeInsetsMake(top, side, grouped ? 0 : 0, side)];
	NSMutableArray *items = [NSMutableArray array];
	if (configuration.headerMode == UICollectionLayoutListHeaderModeSupplementary)
		[items addObject:boundary(UICollectionElementKindSectionHeader, NSRectAlignmentTop, grouped ? 38 : 28)];
	if (configuration.footerMode == UICollectionLayoutListFooterModeSupplementary)
		[items addObject:boundary(UICollectionElementKindSectionFooter, NSRectAlignmentBottom, 28)];
	if (appearance == UICollectionLayoutListAppearancePlain && [items count] > 0
	    && configuration.headerMode == UICollectionLayoutListHeaderModeSupplementary)
		[(NSCollectionLayoutBoundarySupplementaryItem *)items[0] setPinToVisibleBounds:YES];
	[section setBoundarySupplementaryItems:items];
	objc_setAssociatedObject(section, &listKey, [configuration copy], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	return section;
}

@end

@implementation UICollectionViewCompositionalLayout (UICollectionLayoutListSection)

+ (instancetype)layoutWithListConfiguration:(UICollectionLayoutListConfiguration *)configuration
{
	UICollectionLayoutListConfiguration *copy = [configuration copy];
	return [[self alloc] initWithSectionProvider:^NSCollectionLayoutSection *(NSInteger section, id<NSCollectionLayoutEnvironment> environment) {
		return [NSCollectionLayoutSection sectionWithListConfiguration:copy layoutEnvironment:environment];
	}];
}

@end

static char topSeparatorKey, bottomSeparatorKey;

static void line(UIView *cell, const void *key, BOOL shown, UIColor *color, CGRect frame)
{
	CALayer *layer = objc_getAssociatedObject(cell, key);
	if (!shown) {
		[layer removeFromSuperlayer];
		objc_setAssociatedObject(cell, key, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
		return;
	}
	if (layer == nil) {
		layer = [CALayer layer];
		[layer setZPosition:1];
		[[cell layer] addSublayer:layer];
		objc_setAssociatedObject(cell, key, layer, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	[layer setBackgroundColor:[color CGColor]];
	[layer setFrame:frame];
}

/* Draws a list cell's separators; a list shows a separator below each row
 * except, in the grouped appearances, the last one's inset is zero. */
void _UIKitApplyListSeparators(UIView *cell, UICollectionLayoutListConfiguration *list, NSIndexPath *path,
                               NSInteger itemsInSection)
{
	if (list == nil) {
		line(cell, &topSeparatorKey, NO, nil, CGRectZero);
		line(cell, &bottomSeparatorKey, NO, nil, CGRectZero);
		return;
	}
	UIListSeparatorConfiguration *separator = list.separatorConfiguration;
	if (list.itemSeparatorHandler != nil)
		separator = list.itemSeparatorHandler(path, [separator copy]);
	BOOL last = [path item] == itemsInSection - 1;
	BOOL bottom = separator.bottomSeparatorVisibility == UIListSeparatorVisibilityVisible
		|| (separator.bottomSeparatorVisibility == UIListSeparatorVisibilityAutomatic && list.showsSeparators
		    && !(last && list.appearance == UICollectionLayoutListAppearanceInsetGrouped));
	BOOL top = separator.topSeparatorVisibility == UIListSeparatorVisibilityVisible;
	CGSize size = [cell bounds].size;
	NSDirectionalEdgeInsets insets = separator.bottomSeparatorInsets;
	CGFloat leading = insets.leading == CGFLOAT_MAX ? 16 : insets.leading;
	CGFloat trailing = insets.trailing == CGFLOAT_MAX ? 0 : insets.trailing;
	line(cell, &bottomSeparatorKey, bottom, separator.color,
	     CGRectMake(leading, size.height - 0.5, MAX(0, size.width - leading - trailing), 0.5));
	insets = separator.topSeparatorInsets;
	leading = insets.leading == CGFLOAT_MAX ? 16 : insets.leading;
	trailing = insets.trailing == CGFLOAT_MAX ? 0 : insets.trailing;
	line(cell, &topSeparatorKey, top, separator.color, CGRectMake(leading, 0, MAX(0, size.width - leading - trailing), 0.5));
}
