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
#import "UIKitPrivate.h"

@implementation UIStackView {
	NSMutableArray<UIView *> *_arrangedSubviews;
	UILayoutConstraintAxis _axis;
	UIStackViewDistribution _distribution;
	UIStackViewAlignment _alignment;
	CGFloat _spacing;
	BOOL _marginsRelative;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame]))
		_arrangedSubviews = [[NSMutableArray alloc] init];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		_arrangedSubviews = [[NSMutableArray alloc] init];
	return self;
}

- (instancetype)initWithArrangedSubviews:(NSArray<UIView *> *)views
{
	if ((self = [self initWithFrame:CGRectZero]))
		for (UIView *view in views)
			[self addArrangedSubview:view];
	return self;
}

- (NSArray<UIView *> *)arrangedSubviews { return [_arrangedSubviews copy]; }

- (void)addArrangedSubview:(UIView *)view
{
	[self insertArrangedSubview:view atIndex:[_arrangedSubviews count]];
}

/* An arranged subview is also a subview. */
- (void)insertArrangedSubview:(UIView *)view atIndex:(NSUInteger)index
{
	if (view == nil)
		return;
	[_arrangedSubviews removeObjectIdenticalTo:view];
	[_arrangedSubviews insertObject:view atIndex:MIN(index, [_arrangedSubviews count])];
	if ([view superview] != self)
		[self addSubview:view];
	[self setNeedsLayout];
	[self invalidateIntrinsicContentSize];
}

/* Removing an arranged subview leaves it a subview. */
- (void)removeArrangedSubview:(UIView *)view
{
	[_arrangedSubviews removeObjectIdenticalTo:view];
	[self setNeedsLayout];
	[self invalidateIntrinsicContentSize];
}

- (void)willRemoveSubview:(UIView *)subview
{
	[super willRemoveSubview:subview];
	[_arrangedSubviews removeObjectIdenticalTo:subview];
	[self setNeedsLayout];
}

- (UILayoutConstraintAxis)axis { return _axis; }
- (void)setAxis:(UILayoutConstraintAxis)axis { _axis = axis; [self setNeedsLayout]; [self invalidateIntrinsicContentSize]; }
- (UIStackViewDistribution)distribution { return _distribution; }
- (void)setDistribution:(UIStackViewDistribution)d { _distribution = d; [self setNeedsLayout]; }
- (UIStackViewAlignment)alignment { return _alignment; }
- (void)setAlignment:(UIStackViewAlignment)a { _alignment = a; [self setNeedsLayout]; }
- (CGFloat)spacing { return _spacing; }
- (void)setSpacing:(CGFloat)spacing { _spacing = spacing; [self setNeedsLayout]; [self invalidateIntrinsicContentSize]; }
- (BOOL)isLayoutMarginsRelativeArrangement { return _marginsRelative; }
- (void)setLayoutMarginsRelativeArrangement:(BOOL)value { _marginsRelative = value; [self setNeedsLayout]; }

- (NSArray<UIView *> *)_visibleArranged
{
	NSMutableArray *views = [NSMutableArray array];
	for (UIView *view in _arrangedSubviews)
		if (![view isHidden])
			[views addObject:view];
	return views;
}

/* A view's natural size: its intrinsic size, or its current size where it
 * has none (UIViewNoIntrinsicMetric). */
static CGSize naturalSize(UIView *view)
{
	CGSize intrinsic = [view intrinsicContentSize];
	CGSize current = [view bounds].size;
	return CGSizeMake(intrinsic.width >= 0 ? intrinsic.width : current.width,
	                  intrinsic.height >= 0 ? intrinsic.height : current.height);
}

- (CGSize)intrinsicContentSize
{
	BOOL horizontal = _axis == UILayoutConstraintAxisHorizontal;
	NSArray<UIView *> *views = [self _visibleArranged];
	CGFloat along = 0, across = 0;
	for (UIView *view in views) {
		CGSize size = naturalSize(view);
		along += horizontal ? size.width : size.height;
		across = MAX(across, horizontal ? size.height : size.width);
	}
	if ([views count] > 1)
		along += _spacing * ([views count] - 1);
	return horizontal ? CGSizeMake(along, across) : CGSizeMake(across, along);
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	BOOL horizontal = _axis == UILayoutConstraintAxisHorizontal;
	CGRect area = [self bounds];
	if (_marginsRelative) {
		UIEdgeInsets m = [self layoutMargins];
		area = CGRectMake(area.origin.x + m.left, area.origin.y + m.top,
		                  MAX(0, area.size.width - m.left - m.right), MAX(0, area.size.height - m.top - m.bottom));
	}
	NSArray<UIView *> *views = [self _visibleArranged];
	NSUInteger count = [views count];
	if (count == 0)
		return;
	CGFloat available = horizontal ? area.size.width : area.size.height;
	CGFloat crossSize = horizontal ? area.size.height : area.size.width;
	CGFloat spacing = _spacing;
	CGFloat lengths[count];
	CGFloat total = 0;
	for (NSUInteger i = 0; i < count; i++) {
		CGSize size = naturalSize(views[i]);
		lengths[i] = horizontal ? size.width : size.height;
		total += lengths[i];
	}
	CGFloat free = available - total - spacing * (count - 1);
	switch (_distribution) {
	case UIStackViewDistributionFillEqually: {
		CGFloat each = MAX(0, (available - spacing * (count - 1)) / count);
		for (NSUInteger i = 0; i < count; i++)
			lengths[i] = each;
		break;
	}
	case UIStackViewDistributionFillProportionally:
		if (total > 0)
			for (NSUInteger i = 0; i < count; i++)
				lengths[i] = MAX(0, lengths[i] + free * lengths[i] / total);
		break;
	case UIStackViewDistributionEqualSpacing:
	case UIStackViewDistributionEqualCentering:
		if (count > 1 && free > 0)
			spacing += free / (count - 1);
		break;
	default:
		/* Fill: the last view takes up (or gives back) the difference. */
		lengths[count - 1] = MAX(0, lengths[count - 1] + free);
		break;
	}
	CGFloat position = horizontal ? area.origin.x : area.origin.y;
	for (NSUInteger i = 0; i < count; i++) {
		UIView *view = views[i];
		CGSize natural = naturalSize(view);
		CGFloat cross = horizontal ? natural.height : natural.width;
		CGFloat crossOrigin = horizontal ? area.origin.y : area.origin.x;
		switch (_alignment) {
		case UIStackViewAlignmentFill:
			cross = crossSize;
			break;
		case UIStackViewAlignmentCenter:
			crossOrigin += (crossSize - cross) / 2;
			break;
		case UIStackViewAlignmentTrailing:
		case UIStackViewAlignmentLastBaseline:
			crossOrigin += crossSize - cross;
			break;
		default:
			break;
		}
		CGRect frame = horizontal ? CGRectMake(position, crossOrigin, lengths[i], cross)
		                          : CGRectMake(crossOrigin, position, cross, lengths[i]);
		[view setFrame:frame];
		position += lengths[i] + spacing;
	}
}

@end
