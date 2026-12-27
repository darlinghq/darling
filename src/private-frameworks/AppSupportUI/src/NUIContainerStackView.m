// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import "NUIContainerView.h"

// The values of UIStackView.
enum { DistributionFill, DistributionFillEqually, DistributionFillProportionally, DistributionEqualSpacing, DistributionEqualCentering };

extern const CGFloat NUIContainerViewLengthUseDefault;

EXPORT
@interface NUIContainerStackView : NUIContainerView
@property (nonatomic) NSInteger axis; // 0 horizontal, 1 vertical
@property (nonatomic) NSInteger distribution;
@property (nonatomic) NSInteger alignment;
@property (nonatomic) CGFloat spacing;
@end

@implementation NUIContainerStackView {
	NSMapTable<NUIPlatformView *, NSNumber *> *_customSpacing;
}

SETTER(setAxis, NSInteger, _axis)
SETTER(setDistribution, NSInteger, _distribution)
SETTER(setAlignment, NSInteger, _alignment)
SETTER(setSpacing, CGFloat, _spacing)

- (void)setCustomSpacing:(CGFloat)spacing afterView:(NUIPlatformView *)view
{
	if (!_customSpacing) _customSpacing = [NSMapTable weakToStrongObjectsMapTable];
	if (spacing == NUIContainerViewLengthUseDefault) [_customSpacing removeObjectForKey:view];
	else [_customSpacing setObject:@(spacing) forKey:view];
	[self _arrangementDidChange];
}

- (CGFloat)customSpacingAfterView:(NUIPlatformView *)view
{
	NSNumber *spacing = [_customSpacing objectForKey:view];
	return spacing ? spacing.doubleValue : NUIContainerViewLengthUseDefault;
}

- (CGFloat)_spacingAfter:(NUIPlatformView *)view
{
	CGFloat spacing = [self customSpacingAfterView:view];
	return spacing == NUIContainerViewLengthUseDefault ? _spacing : spacing;
}

- (CGFloat)_length:(CGSize)size
{
	return _axis ? size.height : size.width;
}

- (CGFloat)_thickness:(CGSize)size
{
	return _axis ? size.width : size.height;
}

- (CGFloat)_totalSpacing:(NSArray<NUIPlatformView *> *)views
{
	CGFloat total = 0;
	for (NUIPlatformView *view in views)
		if (view != views.lastObject) total += [self _spacingAfter:view];
	return total;
}

// The sizes that VIEWS want in SIZE.
- (void)_getSizes:(CGSize *)sizes ofViews:(NSArray<NUIPlatformView *> *)views inSize:(CGSize)size
{
	NSUInteger count = views.count;
	CGFloat available = size.width - [self _totalSpacing:views], sum = 0;
	for (NSUInteger i = 0; i < count; i++) {
		sizes[i] = NUIOwnSize(views[i]);
		sum += sizes[i].width;
	}
	for (NSUInteger i = 0; i < count; i++) {
		CGFloat width = size.width;
		if (!_axis) width = _distribution == DistributionFillEqually ? available / count : sizes[i].width + MIN(available - sum, 0) / count;
		sizes[i].height = NUIHeightIn(views[i], sizes[i], CGSizeMake(width, size.height));
	}
}

- (CGSize)calculateArrangedSizeFittingSize:(CGSize)size
{
	NSArray<NUIPlatformView *> *views = [self _visibleArrangedSubviews];
	CGFloat sum = 0, longest = 0, thickness = 0;
	CGSize sizes[views.count + 1];
	[self _getSizes:sizes ofViews:views inSize:size];
	for (NSUInteger i = 0; i < views.count; i++) {
		sum += [self _length:sizes[i]];
		longest = MAX(longest, [self _length:sizes[i]]);
		thickness = MAX(thickness, [self _thickness:sizes[i]]);
	}
	if (_distribution == DistributionFillEqually) sum = longest * views.count;
	sum += [self _totalSpacing:views];
	return _axis ? CGSizeMake(thickness, sum) : CGSizeMake(sum, thickness);
}

- (void)layoutArrangedSubviewsInBounds:(CGRect)bounds
{
	NSArray<NUIPlatformView *> *views = [self _visibleArrangedSubviews];
	NSUInteger count = views.count;
	if (!count) return;

	CGSize sizes[count];
	[self _getSizes:sizes ofViews:views inSize:bounds.size];
	CGFloat sum = 0, spacing = [self _totalSpacing:views], available = [self _length:bounds.size], thickness = [self _thickness:bounds.size];
	for (NSUInteger i = 0; i < count; i++) sum += [self _length:sizes[i]];
	CGFloat first = [self _length:sizes[0]], last = [self _length:sizes[count - 1]];

	// QUIRK: macOS 26.7.3 does not move the views when there is nothing to scale (run 52027940890 in PROVENANCE.md,
	// tests/src/appsupportui_layout.m).
	if (_distribution == DistributionFillProportionally && sum <= 0) return;

	// Without free space, and with one view, the spacing distributions fill as well.
	CGFloat free = available - sum - spacing;
	NSInteger distribution = _distribution;
	if (distribution >= DistributionEqualSpacing && (free < 0 || count == 1)) distribution = DistributionFill;

	CGFloat position = 0, end = available;
	CGFloat origins[count];
	if (distribution == DistributionEqualCentering) {
		// The centers are at equal distances, but no view covers another one.
		for (NSUInteger i = 0; i < count; i++) {
			CGFloat length = [self _length:sizes[i]], center = first / 2 + (available - first / 2 - last / 2) * i / (count - 1);
			origins[i] = MAX(center - length / 2, position);
			position = origins[i] + length + [self _spacingAfter:views[i]];
		}
		for (NSUInteger i = count; i-- > 0;) {
			if (i < count - 1) end -= [self _spacingAfter:views[i]];
			origins[i] = MIN(origins[i], end - [self _length:sizes[i]]);
			end = origins[i];
		}
	}
	for (NSUInteger i = 0; i < count; i++) {
		CGSize own = sizes[i];
		CGFloat length = [self _length:own], origin = position;
		switch (distribution) {
			case DistributionFillEqually:
				length = (available - spacing) / count;
				break;
			case DistributionFillProportionally:
				length = length * (available - spacing) / sum;
				break;
			case DistributionEqualSpacing:
				position += (available - sum) / (count - 1) - [self _spacingAfter:views[i]];
				break;
			case DistributionEqualCentering:
				origin = origins[i];
				break;
			default:
				length += free / count;
		}
		length = MAX(length, 0);
		position += length + [self _spacingAfter:views[i]];

		NSInteger alignment = [self alignmentForView:views[i] inAxis:!_axis];
		if (alignment == NUIAlignmentDefault) alignment = _alignment;
		CGFloat across, breadth = NUIAlign(alignment, [self _thickness:own], thickness, &across);
		CGRect frame = _axis ? CGRectMake(across, origin, breadth, length) : CGRectMake(origin, across, length, breadth);
		[self _place:views[i] in:CGRectOffset(frame, bounds.origin.x, bounds.origin.y)];
	}
}

@end
