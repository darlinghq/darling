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
#import "UIKitScrolling.h"
#import <QuartzCore/QuartzCore.h>
#import "UIKitNibCoding.h"

// The documented names; the values are observed on macOS (Mac Catalyst).
const UIScrollViewDecelerationRate UIScrollViewDecelerationRateNormal = 0.998;
const UIScrollViewDecelerationRate UIScrollViewDecelerationRateFast = 0.99;

static const CGFloat indicatorThickness = 3;
static const CGFloat indicatorMargin = 2;
static const CGFloat indicatorMinimumLength = 20;
/* Without a momentum phase, a gesture counts as flicked above this speed
 * (points per second), and momentum must arrive within this time. */
static const CGFloat flickSpeed = 250;
static const NSTimeInterval momentumWait = 0.1;
static const CGFloat refreshHeight = 44;

@implementation UIScrollView {
	UILayoutGuide *_contentGuide, *_frameGuide;
	NSLayoutConstraint *_frameGuideLeading, *_frameGuideTop;
	CGSize _contentSize;
	UIEdgeInsets _contentInset;
	__weak id<UIScrollViewDelegate> _delegate;
	CALayer *_verticalIndicator;
	CALayer *_horizontalIndicator;
	UIRefreshControl *_refreshControl;
	BOOL _scrollDisabled;
	BOOL _dragging;
	BOOL _decelerating;
	BOOL _awaitingMomentum;
	BOOL _zooming;
	NSUInteger _generation;       /* of the gesture or indicator timers */
	CGPoint _velocity;
	NSTimeInterval _lastScrollTime;
	CGFloat _minimumZoomScale, _maximumZoomScale, _zoomScale;
}

@synthesize directionalLockEnabled = _directionalLockEnabled;
@synthesize contentInsetAdjustmentBehavior = _contentInsetAdjustmentBehavior;
@synthesize bounces = _bounces;
@synthesize alwaysBounceVertical = _alwaysBounceVertical;
@synthesize alwaysBounceHorizontal = _alwaysBounceHorizontal;
@synthesize pagingEnabled = _pagingEnabled;
@synthesize showsHorizontalScrollIndicator = _showsHorizontalScrollIndicator;
@synthesize showsVerticalScrollIndicator = _showsVerticalScrollIndicator;
@synthesize indicatorStyle = _indicatorStyle;
@synthesize verticalScrollIndicatorInsets = _verticalScrollIndicatorInsets;
@synthesize horizontalScrollIndicatorInsets = _horizontalScrollIndicatorInsets;
@synthesize decelerationRate = _decelerationRate;
@synthesize keyboardDismissMode = _keyboardDismissMode;
@synthesize scrollsToTop = _scrollsToTop;
@synthesize delaysContentTouches = _delaysContentTouches;
@synthesize canCancelContentTouches = _canCancelContentTouches;
@synthesize bouncesZoom = _bouncesZoom;

/* The content offset is the bounds origin, but constraints place the subviews
 * in the content's own coordinates, so Auto Layout must leave it out. */
- (BOOL)_layoutIgnoresBoundsOrigin
{
	return YES;
}

- (void)_scrollInit
{
	_bounces = _bouncesZoom = YES;
	_showsHorizontalScrollIndicator = _showsVerticalScrollIndicator = YES;
	_decelerationRate = UIScrollViewDecelerationRateNormal;
	_scrollsToTop = _delaysContentTouches = _canCancelContentTouches = YES;
	_minimumZoomScale = _maximumZoomScale = _zoomScale = 1;
	[self setClipsToBounds:YES];
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame]))
		[self _scrollInit];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		[self _scrollInit];
	if (self != nil)
		UINibDecodeScrollView(self, coder);
	return self;
}

- (id<UIScrollViewDelegate>)delegate { return _delegate; }
- (void)setDelegate:(id<UIScrollViewDelegate>)delegate { _delegate = delegate; }

- (BOOL)isScrollEnabled { return !_scrollDisabled; }
- (void)setScrollEnabled:(BOOL)enabled { _scrollDisabled = !enabled; }
- (BOOL)isTracking { return _dragging; }
- (BOOL)isDragging { return _dragging; }
- (BOOL)isDecelerating { return _decelerating; }
- (BOOL)isZooming { return _zooming; }

- (UIEdgeInsets)scrollIndicatorInsets { return _verticalScrollIndicatorInsets; }

- (void)setScrollIndicatorInsets:(UIEdgeInsets)insets
{
	_verticalScrollIndicatorInsets = _horizontalScrollIndicatorInsets = insets;
}

#pragma mark - Offsets

- (UIEdgeInsets)adjustedContentInset
{
	UIEdgeInsets inset = _contentInset;
	if (_refreshControl != nil && [_refreshControl isRefreshing])
		inset.top += refreshHeight;
	return inset;
}

- (CGPoint)_minimumOffset
{
	UIEdgeInsets inset = [self adjustedContentInset];
	return CGPointMake(-inset.left, -inset.top);
}

- (CGPoint)_maximumOffset
{
	UIEdgeInsets inset = [self adjustedContentInset];
	CGSize size = [self bounds].size;
	CGPoint minimum = [self _minimumOffset];
	return CGPointMake(MAX(minimum.x, _contentSize.width + inset.right - size.width),
	                   MAX(minimum.y, _contentSize.height + inset.bottom - size.height));
}

- (CGPoint)_clampOffset:(CGPoint)offset
{
	CGPoint minimum = [self _minimumOffset], maximum = [self _maximumOffset];
	return CGPointMake(MIN(MAX(offset.x, minimum.x), maximum.x), MIN(MAX(offset.y, minimum.y), maximum.y));
}

- (CGPoint)contentOffset
{
	return [self bounds].origin;
}

/* The content offset is the bounds origin, so subviews move with it.  Any
 * value is accepted, as UIKit accepts one. */
- (void)setContentOffset:(CGPoint)offset
{
	CGRect bounds = [self bounds];
	if (CGPointEqualToPoint(bounds.origin, offset))
		return;
	bounds.origin = offset;
	/* Through -setBounds:, which subclasses override. */
	[self setBounds:bounds];
}

- (void)setBounds:(CGRect)bounds
{
	CGRect old = [self bounds];
	[super setBounds:bounds];
	if (!CGPointEqualToPoint(old.origin, bounds.origin))
		[self _didScroll];
}

- (void)_didScroll
{
	[self _layoutIndicators];
	/* The frame guide stays with the visible part of the content. */
	[_frameGuideLeading setConstant:[self bounds].origin.x];
	[_frameGuideTop setConstant:[self bounds].origin.y];
	[self setNeedsLayout];
	if ([_delegate respondsToSelector:@selector(scrollViewDidScroll:)])
		[_delegate scrollViewDidScroll:self];
}

- (void)setContentOffset:(CGPoint)offset animated:(BOOL)animated
{
	BOOL moved = !CGPointEqualToPoint([self contentOffset], offset);
	[self setContentOffset:offset];
	/* Animations apply immediately here; the delegate still hears the end. */
	if (animated && moved)
		dispatch_async(dispatch_get_main_queue(), ^{
			id<UIScrollViewDelegate> delegate = [self delegate];
			if ([delegate respondsToSelector:@selector(scrollViewDidEndScrollingAnimation:)])
				[delegate scrollViewDidEndScrollingAnimation:self];
		});
}

- (CGSize)contentSize { return _contentSize; }

- (void)setContentSize:(CGSize)size
{
	if (CGSizeEqualToSize(size, _contentSize))
		return;
	_contentSize = size;
	[self setNeedsLayout];
	/* Content that shrank below the offset pulls the offset back. */
	if (!_dragging) {
		CGPoint offset = [self contentOffset], maximum = [self _maximumOffset];
		offset.x = MIN(offset.x, maximum.x);
		offset.y = MIN(offset.y, maximum.y);
		[self setContentOffset:offset];
	}
	[self _layoutIndicators];
}

- (UIEdgeInsets)contentInset { return _contentInset; }

- (void)setContentInset:(UIEdgeInsets)inset
{
	if (UIEdgeInsetsEqualToEdgeInsets(inset, _contentInset))
		return;
	CGPoint minimum = [self _minimumOffset];
	CGPoint offset = [self contentOffset];
	BOOL atTop = offset.y == minimum.y, atLeft = offset.x == minimum.x;
	_contentInset = inset;
	/* Content at its start edge stays there. */
	minimum = [self _minimumOffset];
	if (atTop)
		offset.y = minimum.y;
	if (atLeft)
		offset.x = minimum.x;
	[self setContentOffset:[self _clampOffset:offset]];
	if ([_delegate respondsToSelector:@selector(scrollViewDidChangeAdjustedContentInset:)])
		[_delegate scrollViewDidChangeAdjustedContentInset:self];
}

- (void)scrollRectToVisible:(CGRect)rect animated:(BOOL)animated
{
	CGPoint offset = [self contentOffset];
	CGSize size = [self bounds].size;
	UIEdgeInsets inset = [self adjustedContentInset];
	CGFloat left = offset.x + inset.left, right = offset.x + size.width - inset.right;
	CGFloat top = offset.y + inset.top, bottom = offset.y + size.height - inset.bottom;
	if (CGRectGetMaxX(rect) > right)
		offset.x += CGRectGetMaxX(rect) - right;
	if (CGRectGetMinX(rect) < left + (offset.x - [self contentOffset].x))
		offset.x = CGRectGetMinX(rect) - inset.left;
	if (CGRectGetMaxY(rect) > bottom)
		offset.y += CGRectGetMaxY(rect) - bottom;
	if (CGRectGetMinY(rect) < top + (offset.y - [self contentOffset].y))
		offset.y = CGRectGetMinY(rect) - inset.top;
	[self setContentOffset:[self _clampOffset:offset] animated:animated];
}

#pragma mark - Indicators

- (CALayer *)_newIndicator
{
	CALayer *layer = [CALayer layer];
	CGFloat white = _indicatorStyle == UIScrollViewIndicatorStyleWhite ? 1 : 0;
	[layer setBackgroundColor:[[UIColor colorWithWhite:white alpha:0.35] CGColor]];
	[layer setCornerRadius:indicatorThickness / 2];
	[layer setZPosition:1000];
	[layer setHidden:YES];
	[[self layer] addSublayer:layer];
	return layer;
}

- (void)_layoutIndicators
{
	CGRect bounds = [self bounds];
	CGPoint minimum = [self _minimumOffset], maximum = [self _maximumOffset];
	[CATransaction begin];
	[CATransaction setDisableActions:YES];
	if (_verticalIndicator != nil) {
		UIEdgeInsets inset = _verticalScrollIndicatorInsets;
		CGFloat track = bounds.size.height - inset.top - inset.bottom - 2 * indicatorMargin;
		CGFloat total = MAX(maximum.y - minimum.y + bounds.size.height, 1);
		CGFloat length = MAX(indicatorMinimumLength, track * bounds.size.height / total);
		CGFloat fraction = maximum.y > minimum.y ? (bounds.origin.y - minimum.y) / (maximum.y - minimum.y) : 0;
		fraction = MIN(MAX(fraction, 0), 1);
		[_verticalIndicator setFrame:CGRectMake(CGRectGetMaxX(bounds) - inset.right - indicatorMargin - indicatorThickness,
		                                        bounds.origin.y + inset.top + indicatorMargin + fraction * MAX(track - length, 0),
		                                        indicatorThickness, MIN(length, MAX(track, 0)))];
	}
	if (_horizontalIndicator != nil) {
		UIEdgeInsets inset = _horizontalScrollIndicatorInsets;
		CGFloat track = bounds.size.width - inset.left - inset.right - 2 * indicatorMargin;
		CGFloat total = MAX(maximum.x - minimum.x + bounds.size.width, 1);
		CGFloat length = MAX(indicatorMinimumLength, track * bounds.size.width / total);
		CGFloat fraction = maximum.x > minimum.x ? (bounds.origin.x - minimum.x) / (maximum.x - minimum.x) : 0;
		fraction = MIN(MAX(fraction, 0), 1);
		[_horizontalIndicator setFrame:CGRectMake(bounds.origin.x + inset.left + indicatorMargin + fraction * MAX(track - length, 0),
		                                          CGRectGetMaxY(bounds) - inset.bottom - indicatorMargin - indicatorThickness,
		                                          MIN(length, MAX(track, 0)), indicatorThickness)];
	}
	[CATransaction commit];
}

- (void)_showIndicators
{
	CGPoint minimum = [self _minimumOffset], maximum = [self _maximumOffset];
	if (_showsVerticalScrollIndicator && maximum.y > minimum.y) {
		if (_verticalIndicator == nil)
			_verticalIndicator = [self _newIndicator];
		[_verticalIndicator setHidden:NO];
	}
	if (_showsHorizontalScrollIndicator && maximum.x > minimum.x) {
		if (_horizontalIndicator == nil)
			_horizontalIndicator = [self _newIndicator];
		[_horizontalIndicator setHidden:NO];
	}
	[self _layoutIndicators];
}

- (void)_hideIndicators
{
	[_verticalIndicator setHidden:YES];
	[_horizontalIndicator setHidden:YES];
}

- (void)_hideIndicatorsLater
{
	NSUInteger generation = ++_generation;
	__weak UIScrollView *weakSelf = self;
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{
		UIScrollView *view = weakSelf;
		if (view != nil && view->_generation == generation && !view->_dragging)
			[view _hideIndicators];
	});
}

- (void)flashScrollIndicators
{
	[self _showIndicators];
	[self _hideIndicatorsLater];
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	/* Constraints on the content guide give the size of the content. */
	CGSize content = [_contentGuide layoutFrame].size;
	if (content.width > 0 || content.height > 0)
		[self setContentSize:content];
	if (_refreshControl != nil) {
		CGRect bounds = [self bounds];
		[_refreshControl setFrame:CGRectMake(bounds.origin.x, -refreshHeight, bounds.size.width, refreshHeight)];
	}
	[self _layoutIndicators];
}

#pragma mark - Layout guides

- (UILayoutGuide *)contentLayoutGuide
{
	if (_contentGuide == nil) {
		_contentGuide = [[UILayoutGuide alloc] init];
		[_contentGuide setIdentifier:@"UIScrollViewContentLayoutGuide"];
		[self addLayoutGuide:_contentGuide];
		[NSLayoutConstraint activateConstraints:@[
			[[_contentGuide leftAnchor] constraintEqualToAnchor:[self leftAnchor]],
			[[_contentGuide topAnchor] constraintEqualToAnchor:[self topAnchor]],
		]];
	}
	return _contentGuide;
}

- (UILayoutGuide *)frameLayoutGuide
{
	if (_frameGuide == nil) {
		_frameGuide = [[UILayoutGuide alloc] init];
		[_frameGuide setIdentifier:@"UIScrollViewFrameLayoutGuide"];
		[self addLayoutGuide:_frameGuide];
		_frameGuideLeading = [[_frameGuide leftAnchor] constraintEqualToAnchor:[self leftAnchor]
		                                                             constant:[self bounds].origin.x];
		_frameGuideTop = [[_frameGuide topAnchor] constraintEqualToAnchor:[self topAnchor]
		                                                         constant:[self bounds].origin.y];
		[NSLayoutConstraint activateConstraints:@[
			_frameGuideLeading, _frameGuideTop,
			[[_frameGuide widthAnchor] constraintEqualToAnchor:[self widthAnchor]],
			[[_frameGuide heightAnchor] constraintEqualToAnchor:[self heightAnchor]],
		]];
	}
	return _frameGuide;
}

#pragma mark - Refresh control

- (UIRefreshControl *)refreshControl { return _refreshControl; }

- (void)setRefreshControl:(UIRefreshControl *)control
{
	[_refreshControl removeFromSuperview];
	_refreshControl = control;
	if (control != nil)
		[self addSubview:control];
	[self setNeedsLayout];
}

/* The refresh control started or stopped: the top inset follows. */
- (void)_refreshStateChanged
{
	CGPoint offset = [self contentOffset];
	if ([_refreshControl isRefreshing]) {
		if (offset.y <= -_contentInset.top)
			offset.y = -[self adjustedContentInset].top;
	} else if (offset.y < [self _minimumOffset].y) {
		offset.y = [self _minimumOffset].y;
	}
	[self setContentOffset:offset];
}

#pragma mark - Scroll events

- (BOOL)_canScrollAlongX:(BOOL)horizontal
{
	CGPoint minimum = [self _minimumOffset], maximum = [self _maximumOffset];
	if (horizontal)
		return maximum.x > minimum.x || _alwaysBounceHorizontal;
	return maximum.y > minimum.y || _alwaysBounceVertical || _refreshControl != nil;
}

/* Whether a scroll of delta (AppKit sign) would move this view. */
- (BOOL)_wantsScrollDelta:(CGPoint)delta
{
	if (_scrollDisabled)
		return NO;
	BOOL horizontal = fabs(delta.x) > fabs(delta.y);
	return [self _canScrollAlongX:horizontal];
}

/* A subclass may move inner content itself; it returns what is left. */
- (CGPoint)_consumeScrollDelta:(CGPoint)delta atPoint:(CGPoint)point
{
	return delta;
}

- (void)_applyDelta:(CGPoint)delta rubberBand:(BOOL)rubberBand
{
	CGPoint offset = [self contentOffset];
	CGPoint minimum = [self _minimumOffset], maximum = [self _maximumOffset];
	CGFloat *value[2] = { &offset.x, &offset.y };
	CGFloat move[2] = { -delta.x, -delta.y };
	CGFloat low[2] = { minimum.x, minimum.y }, high[2] = { maximum.x, maximum.y };
	for (int axis = 0; axis < 2; axis++) {
		if (![self _canScrollAlongX:axis == 0])
			continue;
		CGFloat next = *value[axis] + move[axis];
		BOOL outside = next < low[axis] || next > high[axis];
		if (outside && rubberBand && _bounces)
			next = *value[axis] + move[axis] / 2;   /* resistance past an edge */
		else
			next = MIN(MAX(next, low[axis]), high[axis]);
		*value[axis] = next;
	}
	[self setContentOffset:offset];
}

- (CGPoint)_pageOffsetForOffset:(CGPoint)offset velocity:(CGPoint)velocity
{
	CGSize size = [self bounds].size;
	CGPoint minimum = [self _minimumOffset], maximum = [self _maximumOffset];
	CGFloat values[2] = { offset.x, offset.y }, speeds[2] = { velocity.x, velocity.y };
	CGFloat pages[2] = { size.width, size.height }, low[2] = { minimum.x, minimum.y }, high[2] = { maximum.x, maximum.y };
	for (int axis = 0; axis < 2; axis++) {
		if (pages[axis] <= 0 || high[axis] <= low[axis])
			continue;
		CGFloat page = (values[axis] - low[axis]) / pages[axis];
		if (speeds[axis] > flickSpeed)
			page = ceil(page);
		else if (speeds[axis] < -flickSpeed)
			page = floor(page);
		else
			page = round(page);
		values[axis] = MIN(MAX(low[axis] + page * pages[axis], low[axis]), high[axis]);
	}
	return CGPointMake(values[0], values[1]);
}

- (void)_beginDrag
{
	_dragging = YES;
	_decelerating = NO;
	_awaitingMomentum = NO;
	_velocity = CGPointZero;
	_lastScrollTime = 0;
	_generation++;
	[self _showIndicators];
	if ([_delegate respondsToSelector:@selector(scrollViewWillBeginDragging:)])
		[_delegate scrollViewWillBeginDragging:self];
}

- (void)_endDrag
{
	if (!_dragging)
		return;
	_dragging = NO;
	CGPoint velocity = _velocity;      /* points per second, offset direction */
	CGPoint target = [self _clampOffset:[self contentOffset]];
	if (_pagingEnabled)
		target = [self _pageOffsetForOffset:[self contentOffset] velocity:velocity];
	BOOL paged = _pagingEnabled;
	CGPoint proposed = target;
	/* UIKit's velocity here is in points per millisecond. */
	if ([_delegate respondsToSelector:@selector(scrollViewWillEndDragging:withVelocity:targetContentOffset:)])
		[_delegate scrollViewWillEndDragging:self withVelocity:CGPointMake(velocity.x / 1000, velocity.y / 1000)
		                 targetContentOffset:&proposed];
	BOOL retargeted = paged || !CGPointEqualToPoint(proposed, target);
	BOOL decelerate = !retargeted && (fabs(velocity.x) > flickSpeed || fabs(velocity.y) > flickSpeed);
	if (_refreshControl != nil && ![_refreshControl isRefreshing]
	    && [self contentOffset].y < -_contentInset.top - refreshHeight) {
		[_refreshControl beginRefreshing];
		[_refreshControl sendActionsForControlEvents:UIControlEventValueChanged];
		proposed = [self _clampOffset:[self contentOffset]];
		retargeted = YES;
		decelerate = NO;
	}
	if ([_delegate respondsToSelector:@selector(scrollViewDidEndDragging:willDecelerate:)])
		[_delegate scrollViewDidEndDragging:self willDecelerate:decelerate];
	/* Snap back from past an edge, or move to the page or chosen target. */
	[self setContentOffset:retargeted ? proposed : [self _clampOffset:[self contentOffset]]];
	if (decelerate) {
		_decelerating = YES;
		_awaitingMomentum = YES;
		if ([_delegate respondsToSelector:@selector(scrollViewWillBeginDecelerating:)])
			[_delegate scrollViewWillBeginDecelerating:self];
		NSUInteger generation = _generation;
		dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(momentumWait * NSEC_PER_SEC)),
		               dispatch_get_main_queue(), ^{
			if (self->_generation == generation && self->_awaitingMomentum)
				[self _endDecelerating];
		});
	} else {
		[self _hideIndicatorsLater];
	}
}

- (void)_endDecelerating
{
	if (!_decelerating)
		return;
	_decelerating = NO;
	_awaitingMomentum = NO;
	if ([_delegate respondsToSelector:@selector(scrollViewDidEndDecelerating:)])
		[_delegate scrollViewDidEndDecelerating:self];
	[self _hideIndicatorsLater];
}

- (void)_handleScroll:(UIMHScrollEvent *)event delta:(CGPoint)delta
{
	if (event.momentumPhase != UIMHScrollPhaseNone) {
		/* The system's momentum drives the deceleration. */
		if (!_decelerating)
			return;
		_awaitingMomentum = NO;
		[self _applyDelta:delta rubberBand:NO];
		if (event.momentumPhase & (UIMHScrollPhaseEnded | UIMHScrollPhaseCancelled))
			[self _endDecelerating];
		return;
	}
	if (event.phase == UIMHScrollPhaseNone) {
		/* QUIRK: a wheel notch sends the delegate a drag.  Not documented.  Evidence:
		 * black-box observation on macOS 26.7.3 (tier 2).
		 * Test: tests/src/uikit_input_scroll.m */
		/* A wheel notch moves the content at once, as a drag that begins and
		 * ends around the move, without deceleration (observed on macOS 26.7.3). */
		[self _beginDrag];
		[self _applyDelta:delta rubberBand:NO];
		if (_pagingEnabled)
			[self setContentOffset:[self _pageOffsetForOffset:[self contentOffset]
			                                         velocity:CGPointMake(-delta.x * 1000, -delta.y * 1000)]];
		_dragging = NO;
		if ([_delegate respondsToSelector:@selector(scrollViewDidEndDragging:willDecelerate:)])
			[_delegate scrollViewDidEndDragging:self willDecelerate:NO];
		[self _hideIndicatorsLater];
		return;
	}
	if (event.phase & UIMHScrollPhaseBegan)
		[self _beginDrag];
	if (!_dragging && (event.phase & UIMHScrollPhaseChanged))
		[self _beginDrag];
	if (_dragging && (delta.x != 0 || delta.y != 0)) {
		NSTimeInterval elapsed = _lastScrollTime > 0 ? event.timestamp - _lastScrollTime : 1.0 / 60;
		if (elapsed > 0)
			_velocity = CGPointMake(-delta.x / elapsed, -delta.y / elapsed);
		_lastScrollTime = event.timestamp;
		[self _applyDelta:delta rubberBand:YES];
	}
	if (event.phase & (UIMHScrollPhaseEnded | UIMHScrollPhaseCancelled))
		[self _endDrag];
}

#pragma mark - Keys

/* Page Up, Page Down, Home and End, by their HID usages.  A page is four
 * fifths of the visible height. */
- (void)_scrollByKey:(UIKeyboardHIDUsage)usage
{
	CGPoint offset = [self contentOffset], minimum = [self _minimumOffset], maximum = [self _maximumOffset];
	UIEdgeInsets inset = [self adjustedContentInset];
	CGFloat page = ([self bounds].size.height - inset.top - inset.bottom) * 0.8;
	if (_scrollDisabled)
		return;
	if (usage == UIKeyboardHIDUsageKeyboardPageUp)
		offset.y = MAX(offset.y - page, minimum.y);
	else if (usage == UIKeyboardHIDUsageKeyboardPageDown)
		offset.y = MIN(offset.y + page, maximum.y);
	else
		offset.y = usage == UIKeyboardHIDUsageKeyboardHome ? minimum.y : maximum.y;
	[self setContentOffset:offset animated:YES];
}

#pragma mark - Zooming

- (CGFloat)minimumZoomScale { return _minimumZoomScale; }
- (void)setMinimumZoomScale:(CGFloat)scale { _minimumZoomScale = scale; }
- (CGFloat)maximumZoomScale { return _maximumZoomScale; }
- (void)setMaximumZoomScale:(CGFloat)scale { _maximumZoomScale = scale; }
- (CGFloat)zoomScale { return _zoomScale; }
- (void)setZoomScale:(CGFloat)scale { [self setZoomScale:scale animated:NO]; }

- (void)setZoomScale:(CGFloat)scale animated:(BOOL)animated
{
	if (![_delegate respondsToSelector:@selector(viewForZoomingInScrollView:)])
		return;
	UIView *view = [_delegate viewForZoomingInScrollView:self];
	scale = MIN(MAX(scale, _minimumZoomScale), _maximumZoomScale);
	if (view == nil || scale == _zoomScale)
		return;
	_zooming = YES;
	if ([_delegate respondsToSelector:@selector(scrollViewWillBeginZooming:withView:)])
		[_delegate scrollViewWillBeginZooming:self withView:view];
	_zoomScale = scale;
	[view setTransform:CGAffineTransformMakeScale(scale, scale)];
	CGRect frame = [view frame];
	[view setCenter:CGPointMake(frame.size.width / 2, frame.size.height / 2)];
	[self setContentSize:frame.size];
	if ([_delegate respondsToSelector:@selector(scrollViewDidZoom:)])
		[_delegate scrollViewDidZoom:self];
	_zooming = NO;
	if ([_delegate respondsToSelector:@selector(scrollViewDidEndZooming:withView:atScale:)])
		[_delegate scrollViewDidEndZooming:self withView:view atScale:scale];
}

/* rect is in the zooming view's coordinates. */
- (void)zoomToRect:(CGRect)rect animated:(BOOL)animated
{
	CGSize size = [self bounds].size;
	if (rect.size.width <= 0 || rect.size.height <= 0)
		return;
	[self setZoomScale:MIN(size.width / rect.size.width, size.height / rect.size.height) animated:animated];
	[self setContentOffset:[self _clampOffset:CGPointMake(CGRectGetMidX(rect) * _zoomScale - size.width / 2,
	                                                      CGRectGetMidY(rect) * _zoomScale - size.height / 2)]
	              animated:animated];
}

@end

/* QUIRK: the paging keys scroll, without any first responder, the window's
 * content scroll view: the root view controller's view, or its first subview,
 * when that is a scroll view.  Scroll views elsewhere in the hierarchy get
 * nothing.  Not documented.  Evidence: black-box observation of Mac Catalyst
 * on macOS 26.7.3 (tier 2).  Test: tests/src/uikit_input_scroll.m. */
void _UIKitScrollContentByKey(UIWindow *window, UIKeyboardHIDUsage usage)
{
	if (usage != UIKeyboardHIDUsageKeyboardPageUp && usage != UIKeyboardHIDUsageKeyboardPageDown
	    && usage != UIKeyboardHIDUsageKeyboardHome && usage != UIKeyboardHIDUsageKeyboardEnd)
		return;
	UIViewController *controller = [window rootViewController];
	while ([controller presentedViewController] != nil)
		controller = [controller presentedViewController];
	UIView *view = [controller viewIfLoaded];
	if (![view isKindOfClass:[UIScrollView class]])
		view = [[view subviews] firstObject];
	if ([view isKindOfClass:[UIScrollView class]] && ![view isHidden])
		[(UIScrollView *)view _scrollByKey:usage];
}

void _UIKitDispatchScroll(UIView *view, UIMHScrollEvent *event)
{
	/* One gesture stays with the view it started in. */
	static __weak UIScrollView *gestureTarget;
	UIMHScrollPhase phase = event.phase, momentum = event.momentumPhase;
	UIScrollView *target = nil;
	if (momentum != UIMHScrollPhaseNone || (phase != UIMHScrollPhaseNone && !(phase & (UIMHScrollPhaseBegan | UIMHScrollPhaseMayBegin))))
		target = gestureTarget;
	CGPoint delta = event.delta;
	if (target == nil) {
		for (UIView *each = view; each != nil; each = [each superview]) {
			if (![each isKindOfClass:[UIScrollView class]])
				continue;
			UIScrollView *scroll = (UIScrollView *)each;
			CGPoint point = [scroll convertPoint:event.location fromView:nil];
			delta = [scroll _consumeScrollDelta:delta atPoint:point];
			if (delta.x == 0 && delta.y == 0 && (event.delta.x != 0 || event.delta.y != 0))
				return;
			if ([scroll _wantsScrollDelta:delta]) {
				target = scroll;
				break;
			}
		}
		if (phase != UIMHScrollPhaseNone)
			gestureTarget = target;
	}
	[target _handleScroll:event delta:delta];
}

@implementation UIRefreshControl {
	BOOL _refreshing;
	NSAttributedString *_attributedTitle;
	UILabel *_label;
}

- (instancetype)init
{
	return [self initWithFrame:CGRectZero];
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame])) {
		_label = [[UILabel alloc] initWithFrame:[self bounds]];
		[_label setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];
		[_label setTextAlignment:NSTextAlignmentCenter];
		[_label setTextColor:[UIColor grayColor]];
		[self addSubview:_label];
		[self setHidden:YES];
	}
	return self;
}

- (BOOL)isRefreshing { return _refreshing; }
- (NSAttributedString *)attributedTitle { return _attributedTitle; }

- (void)setAttributedTitle:(NSAttributedString *)title
{
	_attributedTitle = [title copy];
}

- (void)_setRefreshing:(BOOL)refreshing
{
	if (_refreshing == refreshing)
		return;
	_refreshing = refreshing;
	/* A plain glyph stands for the spinner. */
	[_label setText:[_attributedTitle string] ?: @"\u21bb"];
	[self setHidden:!refreshing];
	if ([[self superview] isKindOfClass:[UIScrollView class]])
		[(UIScrollView *)[self superview] _refreshStateChanged];
}

- (void)beginRefreshing { [self _setRefreshing:YES]; }
- (void)endRefreshing { [self _setRefreshing:NO]; }

@end
