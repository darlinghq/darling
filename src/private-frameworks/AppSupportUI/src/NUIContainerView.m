// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import "NUIContainerView.h"
#include <float.h>

#if !NUI_UIKIT
@interface NSView (DarlingInternal)
- (void)_didChangeHiddenStateOfSubview:(NSView *)view;
- (void)_subviewIntrinsicContentSizeDidChange:(NSView *)view;
@end
#endif

EXPORT const CGFloat NUIContainerViewLengthUseDefault = DBL_MAX;
EXPORT const CGFloat NUIContainerViewLengthNoBaseline = DBL_MIN;
EXPORT const CGSize NUIContainerViewSizeUseDefault = { DBL_MAX, DBL_MAX };
EXPORT const CGSize NUIContainerViewSizeUnbounded = { DBL_MAX, DBL_MAX };

// QUIRK: on macOS 26.7.3 the UIKit copy asks its views with sizeThatFits:, the AppKit copy with intrinsicContentSize
// (run 52023808839 in PROVENANCE.md, tests/src/appsupportui_layout.m).
CGSize NUIOwnSize(NUIPlatformView *view)
{
#if NUI_UIKIT
	CGSize size = [view sizeThatFits:CGSizeMake(10000, 10000)];
#else
	CGSize size = view.intrinsicContentSize;
#endif
	return CGSizeMake(MAX(size.width, 0), MAX(size.height, 0));
}

CGFloat NUIHeightIn(NUIPlatformView *view, CGSize own, CGSize limit)
{
#if NUI_UIKIT
	if (limit.width > 0 && limit.width < own.width) return [view sizeThatFits:limit].height;
#endif
	return own.height;
}

@implementation NUIContainerView {
	NSMutableArray<NUIPlatformView *> *_arranged;
	NSMapTable<NUIPlatformView *, NSNumber *> *_alignments[2];
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame])) _arranged = [NSMutableArray new];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder])) _arranged = [NSMutableArray new];
	return self;
}

- (instancetype)initWithArrangedSubviews:(NSArray<NUIPlatformView *> *)views
{
	if ((self = [self initWithFrame:CGRectZero])) self.arrangedSubviews = views;
	return self;
}

#pragma mark Arranged views

- (NSArray<NUIPlatformView *> *)arrangedSubviews
{
	return [_arranged copy];
}

- (void)setArrangedSubviews:(NSArray<NUIPlatformView *> *)views
{
	// A view that is no longer arranged leaves this view, unlike in removeArrangedSubview:.
	for (NUIPlatformView *view in [_arranged copy])
		if (!views || [views indexOfObjectIdenticalTo:view] == NSNotFound) [view removeFromSuperview];
	for (NUIPlatformView *view in views) [self addArrangedSubview:view];
	[self _arrangementDidChange];
}

- (void)addArrangedSubview:(NUIPlatformView *)view
{
	[self insertArrangedSubview:view atIndex:_arranged.count];
}

- (void)insertArrangedSubview:(NUIPlatformView *)view atIndex:(NSInteger)index
{
	// First the subview: when it comes from another place in this view, that removes it from the arranged views.
	if (view.superview != self) [self addSubview:view];
	NSUInteger place = index;
	if ([_arranged indexOfObjectIdenticalTo:view] != NSNotFound) {
		// QUIRK: on macOS 26.7.3 a view that is arranged already goes to the end for any index that is too large or negative
		// (tests/src/appsupportui_layout.m).
		[_arranged removeObjectIdenticalTo:view];
		place = MIN(place, _arranged.count);
	}
	[_arranged insertObject:view atIndex:place];
	[self _arrangementDidChange];
}

// The view stays a subview.
- (void)removeArrangedSubview:(NUIPlatformView *)view
{
	[_arranged removeObjectIdenticalTo:view];
	[self _arrangementDidChange];
}

- (void)willRemoveSubview:(NUIPlatformView *)view
{
	[super willRemoveSubview:view];
	if ([_arranged indexOfObjectIdenticalTo:view] != NSNotFound) [self removeArrangedSubview:view];
}

- (NSArray<NUIPlatformView *> *)_visibleArrangedSubviews
{
	return [_arranged filteredArrayUsingPredicate:[NSPredicate predicateWithBlock:^BOOL(NUIPlatformView *view, NSDictionary *bindings) {
		return !view.isHidden;
	}]];
}

- (void)setAlignment:(NSInteger)alignment forView:(NUIPlatformView *)view inAxis:(NSInteger)axis
{
	if (!_alignments[axis != 0]) _alignments[axis != 0] = [NSMapTable weakToStrongObjectsMapTable];
	[_alignments[axis != 0] setObject:@(alignment) forKey:view];
	[self _arrangementDidChange];
}

- (NSInteger)alignmentForView:(NUIPlatformView *)view inAxis:(NSInteger)axis
{
	NSNumber *alignment = [_alignments[axis != 0] objectForKey:view];
	return alignment ? alignment.integerValue : NUIAlignmentDefault;
}

#pragma mark Margins

- (void)setLayoutMarginsRelativeArrangement:(BOOL)relative
{
	_layoutMarginsRelativeArrangement = relative;
	[self _arrangementDidChange];
}

- (void)setBaselineRelativeArrangement:(BOOL)relative
{
	if (relative && !_baselineRelativeArrangement) NSLog(@"%@: baselines are not used for the layout yet", self.class);
	_baselineRelativeArrangement = relative;
}

#if !NUI_UIKIT
- (void)setLayoutMargins:(NSEdgeInsets)margins
{
	_layoutMargins = margins;
	[self _arrangementDidChange];
}
#endif

- (NUIEdgeInsets)_usedMargins
{
	return _layoutMarginsRelativeArrangement ? self.layoutMargins : (NUIEdgeInsets){ 0 };
}

#pragma mark Size and layout

- (CGSize)calculateArrangedSizeFittingSize:(CGSize)size
{
	[NSException raise:NSInternalInconsistencyException format:@"%@ has to override %@.", self.class, NSStringFromSelector(_cmd)];
	return CGSizeZero;
}

- (void)layoutArrangedSubviewsInBounds:(CGRect)bounds
{
	[NSException raise:NSInternalInconsistencyException format:@"%@ has to override %@.", self.class, NSStringFromSelector(_cmd)];
}

// Without a limit the size is asked for in 10000 x 10000, as on macOS (runs 52021445621 and 52023808839 in PROVENANCE.md).
- (CGSize)intrinsicContentSize
{
	return [self sizeThatFits:CGSizeZero];
}

// 0 means no limit.
- (CGSize)sizeThatFits:(CGSize)limit
{
	NUIEdgeInsets margins = [self _usedMargins];
	CGFloat width = margins.left + margins.right, height = margins.top + margins.bottom;
	CGSize inside = CGSizeMake(limit.width > 0 ? MAX(limit.width - width, 0) : 10000, limit.height > 0 ? MAX(limit.height - height, 0) : 10000);
	CGSize size = [self calculateArrangedSizeFittingSize:inside];
	size.width += width;
	size.height += height;
	if (limit.width > 0) size.width = MIN(size.width, limit.width);
	if (limit.height > 0) size.height = MIN(size.height, limit.height);
	return size;
}

- (void)_layoutArrangement
{
	NUIEdgeInsets margins = [self _usedMargins];
	CGRect bounds = self.bounds;
	bounds.origin.x += margins.left;
	bounds.origin.y += margins.top;
	bounds.size.width = MAX(bounds.size.width - margins.left - margins.right, 0);
	bounds.size.height = MAX(bounds.size.height - margins.top - margins.bottom, 0);
	[self layoutArrangedSubviewsInBounds:bounds];
}

#if NUI_UIKIT
- (void)layoutSubviews
{
	[super layoutSubviews];
	[self _layoutArrangement];
}
#else
- (BOOL)isFlipped
{
	return YES;
}

- (void)layout
{
	[super layout];
	[self _layoutArrangement];
}

// NSView of Darling sends this to the superview; UIView has its superview laid out by itself.
- (void)_didChangeHiddenStateOfSubview:(NSView *)view
{
	[super _didChangeHiddenStateOfSubview:view];
	[self _arrangementDidChange];
}
#endif

// Both NSView and UIView of Darling send this to the superview of a view whose intrinsic size changed.
- (void)_subviewIntrinsicContentSizeDidChange:(NUIPlatformView *)view
{
	// Not super as well: this tells the superview already, and each nested container would double the calls.
	[self _arrangementDidChange];
}

- (void)_arrangementDidChange
{
	[self invalidateIntrinsicContentSize];
#if NUI_UIKIT
	[self setNeedsLayout];
#else
	self.needsLayout = YES;
#endif
}

// Origins are rounded down and sizes up, each on its own.
- (void)_place:(NUIPlatformView *)view in:(CGRect)frame
{
#if NUI_UIKIT
	// QUIRK: macOS 26.7.3 uses the scale of the screen, also where contentScaleFactor is 1 because there is no window
	// (run 52023808839 in PROVENANCE.md, tests/src/appsupportui_layout.m).
	CGFloat scale = (self.window.screen ?: UIScreen.mainScreen).scale;
#else
	CGFloat scale = self.window ? self.window.backingScaleFactor : 1;
#endif
	// Sums of fractions miss whole pixels by a tiny amount.
	const CGFloat tolerance = 1e-6;
	view.frame = CGRectMake(floor(frame.origin.x * scale + tolerance) / scale, floor(frame.origin.y * scale + tolerance) / scale,
		ceil(frame.size.width * scale - tolerance) / scale, ceil(frame.size.height * scale - tolerance) / scale);
}

@end

// The length of a view within LENGTH, which it fills or keeps its own, and where it begins.
CGFloat NUIAlign(NSInteger alignment, CGFloat own, CGFloat length, CGFloat *origin)
{
	*origin = 0;
	if (alignment == NUIAlignmentFill) return length;

	own = MIN(own, length);
	if (alignment == NUIAlignmentCenter) *origin = (length - own) / 2;
	if (alignment == NUIAlignmentTrailing || alignment == NUIAlignmentLast) *origin = length - own;
	return own;
}
