// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import "NUIContainerView.h"

// All arranged views lie on top of each other.
EXPORT
@interface NUIContainerBoxView : NUIContainerView
@property (nonatomic) NSInteger horizontalAlignment;
@property (nonatomic) NSInteger verticalAlignment;
@end

@implementation NUIContainerBoxView

SETTER(setHorizontalAlignment, NSInteger, _horizontalAlignment)
SETTER(setVerticalAlignment, NSInteger, _verticalAlignment)

- (CGSize)calculateArrangedSizeFittingSize:(CGSize)size
{
	CGSize result = CGSizeZero;
	for (NUIPlatformView *view in [self _visibleArrangedSubviews]) {
		CGSize own = NUIOwnSize(view);
		own.height = NUIHeightIn(view, own, size);
		result = CGSizeMake(MAX(result.width, own.width), MAX(result.height, own.height));
	}
	return result;
}

- (void)layoutArrangedSubviewsInBounds:(CGRect)bounds
{
	for (NUIPlatformView *view in [self _visibleArrangedSubviews]) {
		CGSize own = NUIOwnSize(view);
		own.height = NUIHeightIn(view, own, bounds.size);
		NSInteger horizontal = [self alignmentForView:view inAxis:0], vertical = [self alignmentForView:view inAxis:1];
		if (horizontal == NUIAlignmentDefault) horizontal = _horizontalAlignment;
		if (vertical == NUIAlignmentDefault) vertical = _verticalAlignment;
		CGRect frame;
		frame.size.width = NUIAlign(horizontal, own.width, bounds.size.width, &frame.origin.x);
		frame.size.height = NUIAlign(vertical, own.height, bounds.size.height, &frame.origin.y);
		[self _place:view in:CGRectOffset(frame, bounds.origin.x, bounds.origin.y)];
	}
}

@end
