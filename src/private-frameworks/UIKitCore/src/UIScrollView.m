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
#import "UIKitLayoutPrivate.h"
#import "UIKitBarsPrivate.h"
#import <QuartzCore/QuartzCore.h>
#import "UIKitNibCoding.h"

// The documented names; the values are observed on macOS (Mac Catalyst).
const UIScrollViewDecelerationRate UIScrollViewDecelerationRateNormal = 0.998;
const UIScrollViewDecelerationRate UIScrollViewDecelerationRateFast = 0.99;

static const CGFloat indicatorThickness = 3;
static const CGFloat indicatorMargin = 2;
static const CGFloat indicatorMinimumLength = 20;
/* The fade times are not documented and macOS does not let them be observed; these
 * are chosen by eye. */
static const NSTimeInterval indicatorFadeIn = 0.1, indicatorFadeOut = 0.3;

/* The "Show scroll bars: Always" setting of macOS keeps the indicators up. */
static BOOL indicatorsAlwaysShown(void)
{
	return [[[NSUserDefaults standardUserDefaults] stringForKey:@"AppleShowScrollBars"] isEqualToString:@"Always"];
}
/* A gesture counts as flicked above this speed (points per second), when the
 * scroll events kept coming until it ended. */
static const CGFloat flickSpeed = 250;
static const NSTimeInterval staleVelocity = 0.15;
/* QUIRK: a flick approaches its target exponentially with this time constant at
 * the normal deceleration rate, a scroll past an edge springs back faster, an
 * animated offset change eases in and out, and the offset past an edge follows
 * d * (1 - 1 / (x * c / d + 1)) of the scrolled distance x, d being the size of
 * the view.  Not documented.  Evidence: black-box measurement in a Mac Catalyst
 * app on macOS 26.7.3 (tier 2); the numbers are approximations.
 * GUESS: iOS has the same times for the spring and the animated change.
 * Test: tests/src/uikit_input_scroll_physics.m */
static const NSTimeInterval catalystDecelerationTime = 0.2;
static const NSTimeInterval bounceTime = 0.08;
static const NSTimeInterval animationDuration = 0.3;
static const CGFloat catalystRubberBandStiffness = 0.075;
static const CGFloat refreshHeight = 44;

/* On iOS the constant c above is 0.55 (https://gist.github.com/originell/6961057). */
static CGFloat rubberBandStiffness(void) { return _UIKitIsIOS() ? 0.55 : catalystRubberBandStiffness; }

/* The time constant of a deceleration.  On iOS the rate is what is left of the speed after a millisecond, and a flick goes
 * speed * rate / (1 - rate) further, with the speed in points per millisecond: the projection of the WWDC 2018 talk
 * "Designing Fluid Interfaces", see https://teletype.in/@swift-discipline/uiscrollview-deceleration. */
static NSTimeInterval timeForRate(CGFloat rate)
{
	CGFloat factor = rate / MAX(1 - rate, 0.0001);
	if (_UIKitIsIOS())
		return factor / 1000;
	return catalystDecelerationTime * factor
		/ (UIScrollViewDecelerationRateNormal / (1 - UIScrollViewDecelerationRateNormal));
}

@implementation UIScrollView {
	UILayoutGuide *_contentGuide, *_frameGuide;
	NSLayoutConstraint *_frameGuideLeading, *_frameGuideTop;
	CGSize _contentSize;
	UIEdgeInsets _contentInset;
	__weak id<UIScrollViewDelegate> _delegate;
	CALayer *_verticalIndicator;
	CALayer *_horizontalIndicator;
	UIRefreshControl *_refreshControl;
	UIEdgeInsets _safeArea;       /* what the safe area added last */
	__weak UIWindowScene *_toolbarScene; /* whose toolbar has the content scrolled under it */
	BOOL _scrollDisabled;
	BOOL _pocketsDisabled;        /* only remembered, no pockets are drawn */
	BOOL _dragging;
	BOOL _decelerating;
	BOOL _flicked;                /* decelerating out of a drag */
	BOOL _zooming;
	NSTimer *_animation;          /* a deceleration or an animated offset */
	CGPoint _animationFrom, _animationTo;
	NSTimeInterval _animationStart, _animationTime;
	BOOL _stepping;               /* the animation itself moves the offset */
	NSUInteger _generation;       /* of the gesture or indicator timers */
	CGPoint _userDirection;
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
- (BOOL)_pocketsEnabled { return !_pocketsDisabled; }
- (void)_setPocketsEnabled:(BOOL)enabled { _pocketsDisabled = !enabled; }
- (BOOL)isTracking { return _dragging; }
/* QUIRK: still dragging while a flick decelerates.  Not documented.  Evidence:
 * black-box observation on macOS 26.7.3 (tier 2).
 * GUESS: on iOS the same; not measured.
 * Test: tests/src/uikit_input_scroll_physics.m */
- (BOOL)isDragging { return _dragging || (_decelerating && _flicked); }
- (BOOL)isDecelerating { return _decelerating; }
- (BOOL)isZooming { return _zooming; }
- (BOOL)isScrollAnimating { return _animation != nil && !_decelerating; }
- (BOOL)_isAnimatingScroll { return [self isScrollAnimating]; }
/* NO on macOS 26.7.3 even while the view scrolls. */
- (BOOL)_isAnimatingScrollTest { return NO; }

- (UIEdgeInsets)scrollIndicatorInsets { return _verticalScrollIndicatorInsets; }

- (void)setScrollIndicatorInsets:(UIEdgeInsets)insets
{
	_verticalScrollIndicatorInsets = _horizontalScrollIndicatorInsets = insets;
}

#pragma mark - Offsets

- (UIEdgeInsets)adjustedContentInset
{
	UIEdgeInsets inset = _contentInset;
	UIEdgeInsets safe = [self _adjustingSafeAreaInsets];
	inset.top += safe.top;
	inset.left += safe.left;
	inset.bottom += safe.bottom;
	inset.right += safe.right;
	if (_refreshControl != nil && [_refreshControl isRefreshing])
		inset.top += refreshHeight;
	return inset;
}

- (UIAxis)_safeAreaAxes
{
	if (_contentInsetAdjustmentBehavior == UIScrollViewContentInsetAdjustmentNever)
		return UIAxisNeither;
	if (_contentInsetAdjustmentBehavior == UIScrollViewContentInsetAdjustmentAlways)
		return UIAxisBoth;
	CGSize size = [self bounds].size;
	UIAxis axes = UIAxisBoth;
	if (!(_contentSize.width > size.width || _alwaysBounceHorizontal))
		axes &= ~UIAxisHorizontal;
	if (_contentInsetAdjustmentBehavior == UIScrollViewContentInsetAdjustmentScrollableAxes
	    && !(_contentSize.height > size.height || _alwaysBounceVertical))
		axes &= ~UIAxisVertical;
	return axes;
}

/* The part of the safe area that the content is inset by. */
- (UIEdgeInsets)_adjustingSafeAreaInsets
{
	UIEdgeInsets safe = [self safeAreaInsets];
	UIAxis axes = [self _safeAreaAxes];
	if (!(axes & UIAxisHorizontal))
		safe.left = safe.right = 0;
	if (!(axes & UIAxisVertical))
		safe.top = safe.bottom = 0;
	return safe;
}

- (void)setContentInsetAdjustmentBehavior:(UIScrollViewContentInsetAdjustmentBehavior)behavior
{
	if (behavior == _contentInsetAdjustmentBehavior)
		return;
	CGPoint minimum = [self _minimumOffset];
	_contentInsetAdjustmentBehavior = behavior;
	[self _adjustedInsetChangedFrom:minimum];
}

/* Content that was at its start edge stays there. */
- (void)_adjustedInsetChangedFrom:(CGPoint)oldMinimum
{
	CGPoint offset = [self contentOffset], minimum = [self _minimumOffset];
	if (CGPointEqualToPoint(oldMinimum, minimum))
		return;
	if (offset.x == oldMinimum.x)
		offset.x = minimum.x;
	if (offset.y == oldMinimum.y)
		offset.y = minimum.y;
	[self setContentOffset:[self _clampOffset:offset]];
	[self _layoutIndicators];
	if ([_delegate respondsToSelector:@selector(scrollViewDidChangeAdjustedContentInset:)])
		[_delegate scrollViewDidChangeAdjustedContentInset:self];
}

- (void)safeAreaInsetsDidChange
{
	[super safeAreaInsetsDidChange];
	[self _followSafeArea];
}

- (void)didMoveToWindow
{
	[super didMoveToWindow];
	if ([self window] != nil)
		[self _followSafeArea];
	[self _updateToolbarBackground];
}

- (void)_followSafeArea
{
	UIEdgeInsets safe = [self _adjustingSafeAreaInsets];
	if (UIEdgeInsetsEqualToEdgeInsets(safe, _safeArea))
		return;
	CGPoint old = CGPointMake(-_contentInset.left - _safeArea.left, -_contentInset.top - _safeArea.top);
	_safeArea = safe;
	/* What is left of the safe area for the subviews. */
	_UIViewLayoutInsetsDidChange(self);
	[self _adjustedInsetChangedFrom:old];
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
	/* Setting the offset ends a deceleration or an animated change. */
	if (!_stepping && !_dragging)
		[self _stopAnimation];
	if (_dragging || _decelerating)
		_userDirection = CGPointMake((offset.x > bounds.origin.x) - (offset.x < bounds.origin.x),
		                             (offset.y > bounds.origin.y) - (offset.y < bounds.origin.y));
	else
		_userDirection = CGPointZero;
	bounds.origin = offset;
	/* Through -setBounds:, which subclasses override. */
	[self setBounds:bounds];
}

- (void)setBounds:(CGRect)bounds
{
	CGRect old = [self bounds];
	[super setBounds:bounds];
	if (!CGRectEqualToRect(old, bounds))
		UICollectionViewContainerBoundsChanged(self);
	if (!CGPointEqualToPoint(old.origin, bounds.origin)) {
		[self _didScroll];
		[self _updateBarEdges];
	}
}

/* Moves the offset together with content that changed its place, so that nothing moves on the screen.  A drag or an
 * animation goes on from there. */
- (void)_shiftContentOffsetBy:(CGFloat)distance
{
	if (distance == 0)
		return;
	_animationFrom.y += distance;
	_animationTo.y += distance;
	CGRect bounds = [self bounds];
	bounds.origin.y += distance;
	[self setBounds:bounds];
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
	[self _stopAnimation];
	if (animated && moved && [self window] != nil) {
		[self _animateTo:offset time:0];
		return;
	}
	[self setContentOffset:offset];
	if (animated && moved)
		dispatch_async(dispatch_get_main_queue(), ^{ [self _didEndScrollingAnimation]; });
}

#pragma mark - Animation

- (void)_didEndScrollingAnimation
{
	if ([_delegate respondsToSelector:@selector(scrollViewDidEndScrollingAnimation:)])
		[_delegate scrollViewDidEndScrollingAnimation:self];
}

/* Moves to target: with a time constant, decelerating; with zero, easing in and
 * out over the animation duration. */
- (void)_animateTo:(CGPoint)target time:(NSTimeInterval)time
{
	[_animation invalidate];
	_animationFrom = [self contentOffset];
	_animationTo = target;
	_animationTime = time;
	_animationStart = [NSDate timeIntervalSinceReferenceDate];
	_animation = [NSTimer timerWithTimeInterval:1.0 / 60 target:self selector:@selector(_animationStep:)
	                                   userInfo:nil repeats:YES];
	[[NSRunLoop mainRunLoop] addTimer:_animation forMode:NSRunLoopCommonModes];
}

- (void)_stopAnimation
{
	if (_animation == nil)
		return;
	[_animation invalidate];
	_animation = nil;
	_decelerating = _flicked = NO;
}

- (void)_animationStep:(NSTimer *)timer
{
	NSTimeInterval elapsed = [NSDate timeIntervalSinceReferenceDate] - _animationStart;
	CGPoint offset = _animationTo;
	BOOL done;
	if (_animationTime > 0) {
		double left = exp(-elapsed / _animationTime);
		offset.x -= (_animationTo.x - _animationFrom.x) * left;
		offset.y -= (_animationTo.y - _animationFrom.y) * left;
		done = fabs(offset.x - _animationTo.x) < 0.5 && fabs(offset.y - _animationTo.y) < 0.5;
	} else {
		double t = MIN(elapsed / animationDuration, 1);
		double eased = (1 - cos(M_PI * t)) / 2;
		offset.x = _animationFrom.x + (_animationTo.x - _animationFrom.x) * eased;
		offset.y = _animationFrom.y + (_animationTo.y - _animationFrom.y) * eased;
		done = t >= 1;
	}
	done = done || [self window] == nil;
	_stepping = YES;
	[self setContentOffset:done ? _animationTo : offset];
	_stepping = NO;
	/* The delegate may have stopped or replaced the animation. */
	if (!done || timer != _animation)
		return;
	[_animation invalidate];
	_animation = nil;
	if (_decelerating)
		[self _endDecelerating];
	else
		[self _didEndScrollingAnimation];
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
	[layer setOpacity:0];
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
		UIEdgeInsets inset = [self _indicatorInsets:_verticalScrollIndicatorInsets];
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
		UIEdgeInsets inset = [self _indicatorInsets:_horizontalScrollIndicatorInsets];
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
	} else {
		[_verticalIndicator setHidden:YES];
	}
	if (_showsHorizontalScrollIndicator && maximum.x > minimum.x) {
		if (_horizontalIndicator == nil)
			_horizontalIndicator = [self _newIndicator];
		[_horizontalIndicator setHidden:NO];
	} else {
		[_horizontalIndicator setHidden:YES];
	}
	[self _colorIndicators];
	[self _layoutIndicators];
	setIndicatorOpacity(_verticalIndicator, 1, indicatorFadeIn);
	setIndicatorOpacity(_horizontalIndicator, 1, indicatorFadeIn);
}

- (void)_hideIndicators
{
	if (indicatorsAlwaysShown())
		return;
	setIndicatorOpacity(_verticalIndicator, 0, indicatorFadeOut);
	setIndicatorOpacity(_horizontalIndicator, 0, indicatorFadeOut);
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

/* The default style is dark on a light appearance and light on a dark one. */
- (void)_colorIndicators
{
	BOOL white = _indicatorStyle == UIScrollViewIndicatorStyleWhite
	    || (_indicatorStyle == UIScrollViewIndicatorStyleDefault
	        && [[self traitCollection] userInterfaceStyle] == UIUserInterfaceStyleDark);
	CGColorRef color = [[UIColor colorWithWhite:white ? 1 : 0 alpha:0.35] CGColor];
	[_verticalIndicator setBackgroundColor:color];
	[_horizontalIndicator setBackgroundColor:color];
}

- (void)setIndicatorStyle:(UIScrollViewIndicatorStyle)style
{
	_indicatorStyle = style;
	[self _colorIndicators];
}

/* The indicators keep out of the safe area unless the application takes that over. */
- (UIEdgeInsets)_indicatorInsets:(UIEdgeInsets)insets
{
	if ([self automaticallyAdjustsScrollIndicatorInsets]) {
		UIEdgeInsets safe = [self _adjustingSafeAreaInsets];
		insets.top += safe.top;
		insets.left += safe.left;
		insets.bottom += safe.bottom;
		insets.right += safe.right;
	}
	return insets;
}

static void setIndicatorOpacity(CALayer *layer, float opacity, NSTimeInterval duration)
{
	if (layer == nil || [layer opacity] == opacity)
		return;
	CABasicAnimation *fade = [CABasicAnimation animationWithKeyPath:@"opacity"];
	[fade setFromValue:@([(CALayer *)([layer presentationLayer] ?: layer) opacity])];
	[fade setToValue:@(opacity)];
	[fade setDuration:duration];
	[CATransaction begin];
	[CATransaction setDisableActions:YES];
	[layer setOpacity:opacity];
	[CATransaction commit];
	[layer addAnimation:fade forKey:@"opacity"];
}

/* The bars of the containing controllers look at where the content is. */
/* The toolbar of the window gets a background while content that begins below it is scrolled under it.  A program that
 * puts a bar of its own in that place has content that begins higher. */
- (void)_updateToolbarBackground
{
	UIWindow *window = [self window];
	UIWindowScene *scene = [window windowScene];
	CGFloat covered = [window safeAreaInsets].top;
	BOOL scrolled = NO;
	if (covered > 0 && [self bounds].origin.y > [self _minimumOffset].y) {
		CGFloat top = CGRectGetMinY([self convertRect:[self bounds] toView:window]);
		scrolled = top < covered && top + _safeArea.top >= covered;
		for (UIView *view = self; view != nil && scrolled; view = [view superview])
			scrolled = ![view isHidden];
	}
	UIWindowScene *old = _toolbarScene;
	if (old != nil && (!scrolled || old != scene))
		[old _scrollView:self isScrolledUnderToolbar:NO];
	if (scrolled && old != scene)
		[scene _scrollView:self isScrolledUnderToolbar:YES];
	_toolbarScene = scrolled ? scene : nil;
}

- (void)_updateBarEdges
{
	[self _updateToolbarBackground];
	if ([self window] == nil)
		return;
	UIViewController *controller = nil;
	for (UIView *view = self; view != nil && controller == nil; view = [view superview])
		controller = [view _viewController];
	for (; controller != nil; controller = [controller parentViewController])
		if ([controller respondsToSelector:@selector(_updateScrollEdges)])
			[(id<_UIBarContainer>)controller _updateScrollEdges];
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	[self _followSafeArea];
	/* Constraints on the content guide give the size of the content. */
	CGSize content = [_contentGuide layoutFrame].size;
	/* Table and collection views size their content themselves (observed on macOS 26.7.3). */
	if ((content.width > 0 || content.height > 0) && ![self isKindOfClass:[UITableView class]]
	        && ![self isKindOfClass:[UICollectionView class]])
		[self setContentSize:content];
	if (_refreshControl != nil) {
		CGRect bounds = [self bounds];
		[_refreshControl setFrame:CGRectMake(bounds.origin.x, -refreshHeight, bounds.size.width, refreshHeight)];
	}
	if (indicatorsAlwaysShown())
		[self _showIndicators];
	else
		[self _layoutIndicators];
	[self _updateBarEdges];
}

#pragma mark - Layout guides

static BOOL isEdgeAttribute(NSInteger attribute)
{
	switch (attribute) {
		case NSLayoutAttributeLeft: case NSLayoutAttributeRight: case NSLayoutAttributeTop: case NSLayoutAttributeBottom:
		case NSLayoutAttributeLeading: case NSLayoutAttributeTrailing:
			return YES;
		default:
			return NO;
	}
}

/* Between a scroll view's edges and its content, the edges are those of the content, so that
 * the content's constraints give the content size; centre, width and height stay those of the
 * view (Auto Layout Guide, "Working with Scroll Views"; the centre observed on macOS 26.7.3). The layout engine asks which item an edge
 * stands for; the guide it gets has to be there before the pass. */
- (void)addConstraint:(NSLayoutConstraint *)constraint
{
	if (([constraint firstItem] == self && isEdgeAttribute([constraint firstAttribute]) && [constraint secondItem] != nil)
	        || ([constraint secondItem] == self && isEdgeAttribute([constraint secondAttribute])))
		[self contentLayoutGuide];
	[super addConstraint:constraint];
}

- (id)_layoutItemForAttribute:(NSInteger)attribute inConstraintWithItem:(id)other
{
	UIView *view = [other isKindOfClass:[UILayoutGuide class]] ? [(UILayoutGuide *)other owningView] : other;
	if (_contentGuide != nil && isEdgeAttribute(attribute) && view != self && [view isKindOfClass:[UIView class]]
	        && [view isDescendantOfView:self])
		return _contentGuide;
	return self;
}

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
		if (outside && rubberBand && _bounces) {
			/* The resistance past an edge works on the whole distance scrolled. */
			CGFloat d = MAX(axis == 0 ? [self bounds].size.width : [self bounds].size.height, 1);
			CGFloat edge = next < low[axis] ? low[axis] : high[axis];
			CGFloat sign = next < low[axis] ? -1 : 1;
			CGFloat past = MIN(MAX(sign * (*value[axis] - edge), 0), d * 0.99);
			CGFloat distance = past * d / (rubberBandStiffness() * (d - past));
			distance += past > 0 ? sign * move[axis] : sign * (next - edge);
			distance = MAX(distance, 0);
			next = edge + sign * d * (1 - 1 / (distance * rubberBandStiffness() / d + 1));
		} else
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

/* The signs of the last scroll the user made; zero once the application has set
 * the offset itself. */
- (CGPoint)_userScrollDirection { return _userDirection; }

- (void)_beginDrag
{
	[self _stopAnimation];
	_dragging = YES;
	_decelerating = _flicked = NO;
	_velocity = CGPointZero;
	_lastScrollTime = 0;
	_generation++;
	[self _showIndicators];
	if ([_delegate respondsToSelector:@selector(scrollViewWillBeginDragging:)])
		[_delegate scrollViewWillBeginDragging:self];
}

- (void)_endDrag:(NSTimeInterval)timestamp
{
	if (!_dragging)
		return;
	CGPoint velocity = _velocity;      /* points per second, offset direction */
	if (timestamp - _lastScrollTime > staleVelocity
	    || (fabs(velocity.x) <= flickSpeed && fabs(velocity.y) <= flickSpeed))
		velocity = CGPointZero;
	NSTimeInterval time = timeForRate(_decelerationRate);
	CGPoint offset = [self contentOffset];
	CGPoint inside = [self _clampOffset:offset];
	CGPoint target = [self _clampOffset:CGPointMake(offset.x + ([self _canScrollAlongX:YES] ? velocity.x * time : 0),
	                                                offset.y + ([self _canScrollAlongX:NO] ? velocity.y * time : 0))];
	if (_pagingEnabled)
		target = [self _pageOffsetForOffset:offset velocity:velocity];
	CGPoint proposed = target;
	/* UIKit's velocity here is in points per millisecond. */
	if ([_delegate respondsToSelector:@selector(scrollViewWillEndDragging:withVelocity:targetContentOffset:)])
		[_delegate scrollViewWillEndDragging:self withVelocity:CGPointMake(velocity.x / 1000, velocity.y / 1000)
		                 targetContentOffset:&proposed];
	_dragging = NO;
	BOOL refresh = _refreshControl != nil && ![_refreshControl isRefreshing]
		&& offset.y < -_contentInset.top - refreshHeight;
	if (refresh) {
		[_refreshControl beginRefreshing];
		[_refreshControl sendActionsForControlEvents:UIControlEventValueChanged];
		proposed = [self _clampOffset:[self contentOffset]];
	}
	BOOL decelerate = !refresh && !CGPointEqualToPoint(proposed, offset)
		&& (!CGPointEqualToPoint(velocity, CGPointZero) || !CGPointEqualToPoint(inside, offset) || _pagingEnabled);
	if ([_delegate respondsToSelector:@selector(scrollViewDidEndDragging:willDecelerate:)])
		[_delegate scrollViewDidEndDragging:self willDecelerate:decelerate];
	if (!decelerate) {
		[self setContentOffset:proposed];
		[self _hideIndicatorsLater];
		return;
	}
	_decelerating = YES;
	/* Springing back from past an edge is not a flick. */
	_flicked = CGPointEqualToPoint(inside, offset);
	if ([_delegate respondsToSelector:@selector(scrollViewWillBeginDecelerating:)])
		[_delegate scrollViewWillBeginDecelerating:self];
	[self _animateTo:proposed time:_flicked ? time : bounceTime];
}

- (void)_endDecelerating
{
	if (!_decelerating)
		return;
	_decelerating = NO;
	if ([_delegate respondsToSelector:@selector(scrollViewDidEndDecelerating:)])
		[_delegate scrollViewDidEndDecelerating:self];
	_flicked = NO;
	[self _hideIndicatorsLater];
}

- (void)_handleScroll:(UIMHScrollEvent *)event delta:(CGPoint)delta
{
	/* QUIRK: the view decelerates by itself and pays no attention to the
	 * momentum events of the system.  Not documented.  Evidence: black-box
	 * observation on macOS 26.7.3 (tier 2), where momentum events changed
	 * nothing and a flick without any still decelerated.
	 * Test: tests/src/uikit_input_scroll_physics.m */
	if (event.momentumPhase != UIMHScrollPhaseNone)
		return;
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
		[self _endDrag:event.timestamp];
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
