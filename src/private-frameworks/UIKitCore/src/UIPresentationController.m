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
/*
 * Presentation controllers.  A presentation puts a container view over the
 * window, with a dimming view and the presented controller's view in it.  A
 * Mac Catalyst sheet is a panel centred in the window.
 */
#import "UIKitLayoutPrivate.h"
#import "UITransitionPrivate.h"
#import "UIKitPrivate.h"

@interface CALayer (_UIKitSheet)
- (void)_setOwnSurface:(BOOL)own; /* QuartzCore */
@end

UISheetPresentationControllerDetentIdentifier const UISheetPresentationControllerDetentIdentifierMedium = @"com.apple.UIKit.medium";
UISheetPresentationControllerDetentIdentifier const UISheetPresentationControllerDetentIdentifierLarge = @"com.apple.UIKit.large";

static const NSTimeInterval presentationDuration = 0.3;

/* The container tells its presentation controller about layout. */
@interface _UIPresentationContainerView : UIView
@property (nonatomic, weak) UIPresentationController *owner;
@end

@implementation _UIPresentationContainerView
- (id)_traitOverrideSource { return [self owner]; }
- (void)layoutSubviews
{
	UIPresentationController *owner = [self owner];
	[owner containerViewWillLayoutSubviews];
	[super layoutSubviews];
	[owner containerViewDidLayoutSubviews];
}
@end

/* Where sheets, popovers and alerts go: the toolbar's items would lie over what is higher.  GUESS: on macOS sheets and
 * popovers are windows of their own; where they are placed has not been measured. */
CGRect _UIKitBoundsBelowToolbar(UIView *container)
{
	CGRect bounds = [container bounds];
	CGFloat top = MIN(MAX([container safeAreaInsets].top, 0), bounds.size.height);
	bounds.origin.y += top;
	bounds.size.height -= top;
	return bounds;
}

@implementation UIPresentationController {
	__weak UIViewController *_presentedViewController;
	__weak UIViewController *_presentingViewController;
	__weak id<UIAdaptivePresentationControllerDelegate> _delegate;
	_UIPresentationContainerView *_containerView;
	UIControl *_dimmingView;
	_UITransition *_transition;
	/* Where the presenter's view was when the presentation removed it. */
	__weak UIView *_presentersSuperview;
	NSUInteger _presentersIndex;
}

- (instancetype)initWithPresentedViewController:(UIViewController *)presented
                       presentingViewController:(UIViewController *)presenting
{
	if ((self = [super init])) {
		_presentedViewController = presented;
		_presentingViewController = presenting;
	}
	return self;
}

- (UIViewController *)presentedViewController { return _presentedViewController; }
- (UIViewController *)presentingViewController { return _presentingViewController; }
- (void)_setPresentingViewController:(UIViewController *)presenting { _presentingViewController = presenting; }
- (id<UIAdaptivePresentationControllerDelegate>)delegate { return _delegate; }
- (void)setDelegate:(id<UIAdaptivePresentationControllerDelegate>)delegate { _delegate = delegate; }
- (UIView *)containerView { return _containerView; }
- (_UITransition *)_transition { return _transition; }
- (UIView *)presentedView { return [_presentedViewController view]; }

- (UIModalPresentationStyle)presentationStyle
{
	return [_presentedViewController modalPresentationStyle];
}

- (BOOL)_isSheet
{
	UIModalPresentationStyle style = [self presentationStyle];
	return style == UIModalPresentationAutomatic || style == UIModalPresentationPageSheet
	       || style == UIModalPresentationFormSheet;
}

- (BOOL)shouldPresentInFullscreen { return YES; }

- (BOOL)shouldRemovePresentersView
{
	UIModalPresentationStyle style = [self presentationStyle];
	return style == UIModalPresentationFullScreen || style == UIModalPresentationCurrentContext;
}

- (UIColor *)_dimmingColor
{
	UIColor *zoomDimming = [_UIKitZoomOptions(_presentedViewController) dimmingColor];
	if (zoomDimming != nil)
		return zoomDimming;
	return [self _isSheet] ? [UIColor colorWithWhite:0 alpha:0.2] : nil;
}

- (BOOL)_coversContextOnly
{
	UIModalPresentationStyle style = [self presentationStyle];
	return style == UIModalPresentationCurrentContext || style == UIModalPresentationOverCurrentContext;
}

/* The container keeps to the view of the context. */
- (void)_presentingViewDidLayOut
{
	UIView *view = [_presentingViewController viewIfLoaded];
	if ([self _coversContextOnly] && [view superview] != nil && [view superview] == [_containerView superview]
	    && !CGRectEqualToRect([view frame], [_containerView frame]))
		[_containerView setFrame:[view frame]];
}

- (CGRect)frameOfPresentedViewInContainerView
{
	CGRect bounds = [_containerView bounds];
	UIModalPresentationStyle style = [self presentationStyle];
	if (![self _isSheet])
		return bounds;

	bounds = _UIKitBoundsBelowToolbar(_containerView);
	CGSize size;
	if (style == UIModalPresentationPageSheet && _UIKitIsIOS()) {
		size = CGSizeMake(704, bounds.size.height - 40);
	} else {
		size = [_presentedViewController preferredContentSize];
		/* QUIRK: a page sheet has the size of a form sheet, 620 x 680 when the controller prefers none.
		 * Evidence: black-box observation on macOS 27.3, Mac Catalyst, both idioms (tier 2).
		 * Test: tests/src/uikit_sheet_size.m */
		if (size.width <= 0 || size.height <= 0)
			size = _UIKitIsIOS() ? CGSizeMake(540, 620) : CGSizeMake(620, 680);
	}
	size.width = MIN(size.width, MAX(bounds.size.width - 40, 0));
	size.height = MIN(size.height, MAX(bounds.size.height - 40, 0));
	return CGRectMake(bounds.origin.x + floor((bounds.size.width - size.width) / 2),
	                  bounds.origin.y + floor((bounds.size.height - size.height) / 2),
	                  size.width, size.height);
}

- (void)containerViewWillLayoutSubviews {}

- (void)containerViewDidLayoutSubviews
{
	if (_transition != nil)
		return;
	[[self presentedView] setFrame:[self frameOfPresentedViewInContainerView]];
}

- (void)presentationTransitionWillBegin {}
- (void)presentationTransitionDidEnd:(BOOL)completed {}
- (void)dismissalTransitionWillBegin {}
- (void)dismissalTransitionDidEnd:(BOOL)completed {}

- (void)_dimmingTapped
{
	[self _userDismiss];
}

/* A click outside dismisses a popover; a sheet only reports the attempt. */
- (void)_userDismiss
{
}

- (id<UIViewControllerAnimatedTransitioning>)_animatorPresenting:(BOOL)presenting source:(UIViewController *)source
{
	UIViewController *presented = _presentedViewController;
	id<UIViewControllerTransitioningDelegate> delegate = [presented transitioningDelegate];
	if (presenting) {
		if ([delegate respondsToSelector:@selector(animationControllerForPresentedController:presentingController:sourceController:)])
			return [delegate animationControllerForPresentedController:presented
			                                      presentingController:_presentingViewController
			                                          sourceController:source];
	} else if ([delegate respondsToSelector:@selector(animationControllerForDismissedController:)]) {
		return [delegate animationControllerForDismissedController:presented];
	}
	return nil;
}

/* The state of the presented view at the start of the built-in presentation
 * animation, and at the end of the dismissal. */
- (void)_applyHiddenState:(UIView *)view frame:(CGRect)frame
{
	UIModalTransitionStyle style = _UIKitTransitionStyle(_presentedViewController);
	CGRect zoomed;
	if (_UIKitZoomFrame(_presentedViewController, _presentingViewController, _containerView, frame, &zoomed)) {
		[view setFrame:zoomed];
		[view setAlpha:0];
	} else if (style == UIModalTransitionStyleCoverVertical && ![self isKindOfClass:[UIPopoverPresentationController class]]) {
		frame.origin.y = CGRectGetMaxY([_containerView bounds]);
		[view setFrame:frame];
	} else {
		[view setAlpha:0];
	}
}

- (void)_presentAnimated:(BOOL)animated source:(UIViewController *)source completion:(void (^)(void))completion
{
	UIViewController *presented = _presentedViewController;
	UIViewController *presenting = _presentingViewController;
	UIWindow *window = [[presenting view] window];

	/* A presentation in a context covers that context's view only, and what is next to it stays usable. */
	UIView *covered = [self _coversContextOnly] ? [presenting view] : nil;
	UIView *place = covered != nil && covered != window ? [covered superview] : nil;
	_containerView = [[_UIPresentationContainerView alloc] initWithFrame:place != nil ? [covered frame] : [window bounds]];
	[_containerView setOwner:self];
	if (place != nil) {
		[_containerView setAutoresizingMask:[covered autoresizingMask]];
		[place insertSubview:_containerView aboveSubview:covered];
	} else {
		[_containerView setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];
		[window addSubview:_containerView];
	}

	/* The dimming view also keeps clicks from reaching what is behind. */
	_dimmingView = [[UIControl alloc] initWithFrame:[_containerView bounds]];
	[_dimmingView setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];
	[_dimmingView setBackgroundColor:[self _dimmingColor]];
	[_dimmingView addTarget:self action:@selector(_dimmingTapped) forControlEvents:UIControlEventTouchUpInside];
	[_containerView addSubview:_dimmingView];
	UIBlurEffect *effect = [_UIKitZoomOptions(presented) dimmingVisualEffect];
	if (effect != nil) {
		UIVisualEffectView *blur = [[UIVisualEffectView alloc] initWithEffect:effect];
		[blur setFrame:[_dimmingView bounds]];
		[blur setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];
		[blur setUserInteractionEnabled:NO];
		[_dimmingView addSubview:blur];
	}

	_transition = [[_UITransition alloc] initWithContainer:_containerView from:presenting to:presented
	                                                 style:[self presentationStyle] animated:animated];
	UIView *view = [self presentedView];
	CGRect frame = [self frameOfPresentedViewInContainerView];
	[self presentationTransitionWillBegin];
	id<UIViewControllerAnimatedTransitioning> animator = animated ? [self _animatorPresenting:YES source:source] : nil;
	[_transition setView:view forKey:UITransitionContextToViewKey initialFrame:frame finalFrame:frame];
	if ([self shouldRemovePresentersView])
		[_transition setView:[presenting view] forKey:UITransitionContextFromViewKey
		        initialFrame:[[presenting view] frame] finalFrame:[[presenting view] frame]];

	BOOL removes = [self shouldRemovePresentersView];
	[presented _beginAppearance:YES animated:animated];
	if (removes)
		[presenting _beginAppearance:NO animated:animated];
	[view setFrame:frame];
	/* A sheet is a window of its own on a Mac: nothing in it shows outside it. */
	if ([self _isSheet])
		[[view layer] _setOwnSurface:YES];
	CGFloat alpha = [view alpha];
	/* An app's animator adds the view to the container itself. */
	if (animator == nil) {
		[_containerView addSubview:view];
		if (animated) {
			[self _applyHiddenState:view frame:frame];
			[_dimmingView setAlpha:0];
		}
	}

	_UITransition *transition = _transition;
	id<UIViewControllerTransitioningDelegate> delegate = [presented transitioningDelegate];
	if (animator != nil && [delegate respondsToSelector:@selector(interactionControllerForPresentation:)])
		[transition setInteractor:[delegate interactionControllerForPresentation:animator]];
	[transition runWithAnimator:animator duration:presentationDuration animations:animator != nil ? nil : ^{
		[view setFrame:frame];
		[view setAlpha:alpha];
		[self->_dimmingView setAlpha:1];
	} completion:^(BOOL completed) {
		if (!completed && [transition transitionWasCancelled]) {
			[[view layer] _setOwnSurface:NO];
			[view removeFromSuperview];
			[self->_containerView removeFromSuperview];
			self->_containerView = nil;
			self->_dimmingView = nil;
			self->_transition = nil;
			[presented _endAppearance:NO animated:animated];
			if (removes) {
				[presenting _beginAppearance:YES animated:animated];
				[presenting _endAppearance:YES animated:animated];
			}
			[presented _setPresenting:NO];
			[self presentationTransitionDidEnd:NO];
			[presented _didEndPresentation];
			[transition finishCoordinating];
			return;
		}
		if ([view superview] == nil)
			[self->_containerView addSubview:view];
		if (removes) {
			UIView *old = [presenting view];
			self->_presentersSuperview = [old superview];
			self->_presentersIndex = [[[old superview] subviews] indexOfObjectIdenticalTo:old];
			[old removeFromSuperview];
		}
		/* The container may have changed size during the transition, when its layout leaves the presented view alone:
		 * the view appears with the frame for the current size, laid out. */
		[view setFrame:[self frameOfPresentedViewInContainerView]];
		[view layoutIfNeeded];
		[presented _endAppearance:YES animated:animated];
		if (removes)
			[presenting _endAppearance:NO animated:animated];
		self->_transition = nil;
		/* The container may have changed size during the transition, when its layout leaves the
		 * presented view alone: lay it out again with the frame for its current size. */
		[self->_containerView setNeedsLayout];
		[presented _setPresenting:NO];
		[self presentationTransitionDidEnd:completed];
		[transition finishCoordinating];
		if (completion != nil)
			completion();
	}];
}

- (void)_dismissAnimated:(BOOL)animated completion:(void (^)(void))completion
{
	UIViewController *presented = _presentedViewController;
	UIViewController *presenting = _presentingViewController;
	/* A presentation still in progress finishes first. */
	[_transition completeTransition:YES];
	UIView *view = [self presentedView];
	CGRect frame = [view frame];
	BOOL removes = [self shouldRemovePresentersView];

	[presented _setDismissing:YES];
	_transition = [[_UITransition alloc] initWithContainer:_containerView from:presented to:presenting
	                                                 style:[self presentationStyle] animated:animated];
	[self dismissalTransitionWillBegin];
	id<UIViewControllerAnimatedTransitioning> animator = animated ? [self _animatorPresenting:NO source:presenting] : nil;
	[_transition setView:view forKey:UITransitionContextFromViewKey initialFrame:frame finalFrame:frame];
	if (removes) {
		UIView *old = [presenting view];
		UIView *superview = _presentersSuperview;
		if (superview != nil)
			[superview insertSubview:old atIndex:(NSInteger)_presentersIndex];
		[_transition setView:old forKey:UITransitionContextToViewKey initialFrame:[old frame] finalFrame:[old frame]];
		[presenting _beginAppearance:YES animated:animated];
	}
	[presented _beginAppearance:NO animated:animated];

	_UITransition *transition = _transition;
	id<UIViewControllerTransitioningDelegate> delegate = [presented transitioningDelegate];
	if (animator != nil && [delegate respondsToSelector:@selector(interactionControllerForDismissal:)])
		[transition setInteractor:[delegate interactionControllerForDismissal:animator]];
	[transition runWithAnimator:animator duration:presentationDuration animations:animator != nil ? nil : ^{
		if (animated) {
			[self _applyHiddenState:view frame:frame];
			[self->_dimmingView setAlpha:0];
		}
	} completion:^(BOOL completed) {
		if (!completed && [transition transitionWasCancelled]) {
			[view setFrame:frame];
			[self->_dimmingView setAlpha:1];
			self->_transition = nil;
			if (removes) {
				[[presenting view] removeFromSuperview];
				[presenting _beginAppearance:NO animated:animated];
				[presenting _endAppearance:NO animated:animated];
			}
			[presented _endAppearance:NO animated:animated];
			[presented _beginAppearance:YES animated:animated];
			[presented _endAppearance:YES animated:animated];
			[presented _setDismissing:NO];
			[self dismissalTransitionDidEnd:NO];
			[transition finishCoordinating];
			return;
		}
		[[view layer] _setOwnSurface:NO];
		[view removeFromSuperview];
		[view setFrame:frame];
		if ([view alpha] == 0 && animated)
			[view setAlpha:1];
		[self->_containerView removeFromSuperview];
		self->_containerView = nil;
		self->_dimmingView = nil;
		self->_transition = nil;
		[presented _endAppearance:NO animated:animated];
		if (removes)
			[presenting _endAppearance:YES animated:animated];
		[self dismissalTransitionDidEnd:completed];
		[presented _setDismissing:NO];
		[presented _didEndPresentation];
		[transition finishCoordinating];
		if (completion != nil)
			completion();
	}];
}

/* Shared by popovers and sheets: asks the delegate, then dismisses. */
- (BOOL)_dismissByUser
{
	id<UIAdaptivePresentationControllerDelegate> delegate = _delegate;
	if ([_presentedViewController isModalInPresentation]
	    || ([delegate respondsToSelector:@selector(presentationControllerShouldDismiss:)]
	        && ![delegate presentationControllerShouldDismiss:self])) {
		if ([delegate respondsToSelector:@selector(presentationControllerDidAttemptToDismiss:)])
			[delegate presentationControllerDidAttemptToDismiss:self];
		return NO;
	}
	if ([delegate respondsToSelector:@selector(presentationControllerWillDismiss:)])
		[delegate presentationControllerWillDismiss:self];
	[_presentingViewController dismissViewControllerAnimated:YES completion:^{
		if ([delegate respondsToSelector:@selector(presentationControllerDidDismiss:)])
			[delegate presentationControllerDidDismiss:self];
	}];
	return YES;
}

- (BOOL)_isDimmingView:(UIView *)view { return view != nil && view == _dimmingView; }


/* UIContentContainer, for a subclass to call super. */
- (void)viewWillTransitionToSize:(CGSize)size withTransitionCoordinator:(id<UIViewControllerTransitionCoordinator>)coordinator {}
- (void)willTransitionToTraitCollection:(UITraitCollection *)traits
	      withTransitionCoordinator:(id<UIViewControllerTransitionCoordinator>)coordinator {}

@end

/* The balloon of a popover has a rounded body, an arrow, an outline and a shadow. */
@interface _UIPopoverShapeLayer : CAShapeLayer
@property (nonatomic) BOOL usesBackdrop;
@end

@implementation _UIPopoverShapeLayer

- (void)setUsesBackdrop:(BOOL)usesBackdrop
{
	if (_usesBackdrop == usesBackdrop)
		return;
	_usesBackdrop = usesBackdrop;
	[self setNeedsDisplay];
}

/* Keep the shape's model colors available while its material is drawn by
 * the masked backdrop and the outline above it. */
- (void)drawInContext:(CGContextRef)context
{
	if (!_usesBackdrop)
		[super drawInContext:context];
}

@end

static const CGFloat popoverRadius = 19, popoverArrowHeight = 10.5, popoverArrowHalf = 14.5;

@interface _UIPopoverView : UIView {
@public
	UIView *_clip, *_content;
	UIPopoverBackgroundView *_background;
	UIPopoverArrowDirection _arrow;
	CGFloat _arrowOffset; /* from the middle of the side to the tip */
	CGFloat _arrowHeight;
	UIEdgeInsets _insets; /* of the content in the body, for a background of the application */
	UIColor *_color;
	CALayer *_backdrop;
	CAShapeLayer *_outline;
}
@end

@implementation _UIPopoverView

+ (Class)layerClass { return _UIKitIsIOS() ? [CAShapeLayer class] : [_UIPopoverShapeLayer class]; }

- (CGRect)_body
{
	CGRect body = [self bounds];
	if (_arrow == UIPopoverArrowDirectionUp || _arrow == UIPopoverArrowDirectionDown)
		body.size.height -= _arrowHeight;
	else if (_arrow == UIPopoverArrowDirectionLeft || _arrow == UIPopoverArrowDirectionRight)
		body.size.width -= _arrowHeight;
	if (_arrow == UIPopoverArrowDirectionUp)
		body.origin.y += _arrowHeight;
	else if (_arrow == UIPopoverArrowDirectionLeft)
		body.origin.x += _arrowHeight;
	return body;
}

/* The outline of the body, clockwise from the top left corner.  Each side is drawn in its own direction: "along" runs from
 * corner to corner and "out" points away from the body. */
- (UIBezierPath *)_shape
{
	static const UIPopoverArrowDirection directions[] = {
		UIPopoverArrowDirectionUp, UIPopoverArrowDirectionRight, UIPopoverArrowDirectionDown, UIPopoverArrowDirectionLeft
	};
	CGRect body = [self _body];
	CGFloat radius = MIN(popoverRadius, MIN(body.size.width, body.size.height) / 2);
	const CGPoint corners[] = {
		{ CGRectGetMinX(body), CGRectGetMinY(body) }, { CGRectGetMaxX(body), CGRectGetMinY(body) },
		{ CGRectGetMaxX(body), CGRectGetMaxY(body) }, { CGRectGetMinX(body), CGRectGetMaxY(body) }
	};
	UIBezierPath *path = [UIBezierPath bezierPath];
	[path moveToPoint:CGPointMake(corners[0].x + radius, corners[0].y)];
	for (int side = 0; side < 4; side++) {
		CGFloat length = side % 2 == 0 ? body.size.width : body.size.height;
		CGPoint start = corners[side], along = { side == 0 ? 1 : side == 2 ? -1 : 0, side == 1 ? 1 : side == 3 ? -1 : 0 };
		CGPoint (^at)(CGFloat, CGFloat) = ^(CGFloat far, CGFloat out) {
			return CGPointMake(start.x + along.x * far + along.y * out, start.y + along.y * far - along.x * out);
		};
		if (_arrow == directions[side]) {
			CGFloat room = MAX(length / 2 - radius - popoverArrowHalf, 0);
			CGFloat offset = MIN(MAX(_arrowOffset, -room), room);
			CGFloat tip = length / 2 + (side < 2 ? offset : -offset);
			/* Straight at 45 degrees between a rounded foot and a rounded tip. */
			[path addLineToPoint:at(tip - popoverArrowHalf, 0)];
			[path addQuadCurveToPoint:at(tip - 9.5, 2.75) controlPoint:at(tip - 12.25, 0)];
			[path addLineToPoint:at(tip - 3.5, 8.75)];
			[path addQuadCurveToPoint:at(tip + 3.5, 8.75) controlPoint:at(tip, 12.25)];
			[path addLineToPoint:at(tip + 9.5, 2.75)];
			[path addQuadCurveToPoint:at(tip + popoverArrowHalf, 0) controlPoint:at(tip + 12.25, 0)];
		}
		[path addLineToPoint:at(length - radius, 0)];
		[path addArcWithCenter:at(length - radius, -radius) radius:radius
		            startAngle:(side - 1) * M_PI_2 endAngle:side * M_PI_2 clockwise:YES];
	}
	[path closePath];
	return path;
}

- (void)_updateColors
{
	CAShapeLayer *layer = (CAShapeLayer *)[self layer];
	if (_background != nil) {
		[layer setFillColor:NULL];
		return;
	}

	UITraitCollection *traits = [self traitCollection];
	BOOL dark = [traits userInterfaceStyle] == UIUserInterfaceStyleDark;
	BOOL nativeMaterial = !_UIKitIsIOS() && _color == nil;
	UIColor *color = [_color resolvedColorWithTraitCollection:traits];
	if (nativeMaterial || color == nil) {
		color = _UIKitConfigureBackdrop(nativeMaterial ? &_backdrop : NULL, UIKitBackdropPopover, traits, nil);
	} else if (!_UIKitIsIOS()) {
		color = [color colorWithAlphaComponent:1];
	}
	[layer setFillColor:[color CGColor]];
	[layer setStrokeColor:[[UIColor colorWithWhite:dark ? 1 : 0 alpha:dark ? 0.3 : 0.15] CGColor]];

	if (!nativeMaterial || _backdrop == nil) {
		[_backdrop removeFromSuperlayer];
		[_outline removeFromSuperlayer];
		_backdrop = nil;
		_outline = nil;
		if (!_UIKitIsIOS()) {
			[(_UIPopoverShapeLayer *)layer setUsesBackdrop:NO];
			[layer setShadowColor:CGColorGetConstantColor(kCGColorBlack)];
		}
		return;
	}

	if ([_backdrop superlayer] == nil) {
		CAShapeLayer *mask = [CAShapeLayer layer];
		[_backdrop setMask:mask];
		[_backdrop setDarlingFillsSuperlayerBounds:YES];
		[layer insertSublayer:_backdrop atIndex:0];
		_outline = [CAShapeLayer layer];
		[_outline setFillColor:NULL];
		[layer insertSublayer:_outline above:_backdrop];
	}
	CGRect bounds = [self bounds];
	[_backdrop setFrame:bounds];
	CAShapeLayer *mask = (CAShapeLayer *)[_backdrop mask];
	[mask setFrame:[_backdrop bounds]];
	[mask setPath:[layer path]];
	[_outline setFrame:bounds];
	[_outline setPath:[layer path]];
	[_outline setLineWidth:[layer lineWidth]];
	[_outline setStrokeColor:[layer strokeColor]];
	/* QuartzCore takes the backdrop sample before drawing the shadow of
	 * this path, then composites the masked surface above the shadow. */
	[_backdrop setShadowPath:[layer shadowPath]];
	[_backdrop setShadowOpacity:[layer shadowOpacity]];
	[_backdrop setShadowRadius:[layer shadowRadius]];
	[_backdrop setShadowOffset:[layer shadowOffset]];
	[layer setShadowColor:[[UIColor clearColor] CGColor]];
	[(_UIPopoverShapeLayer *)layer setUsesBackdrop:YES];
}

- (void)traitCollectionDidChange:(UITraitCollection *)previous
{
	[super traitCollectionDidChange:previous];
	[self _updateColors];
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	[_clip setFrame:UIEdgeInsetsInsetRect([self _body], _insets)];
	[_content setFrame:[_clip bounds]];
	if (_background != nil) {
		[self _updateColors];
		[_background setFrame:[self bounds]];
		[_background setArrowDirection:_arrow];
		[_background setArrowOffset:_arrowOffset];
		return;
	}
	CGPathRef path = [[self _shape] CGPath];
	CAShapeLayer *layer = (CAShapeLayer *)[self layer];
	[layer setPath:path];
	[layer setLineWidth:1];
	[layer setShadowPath:path];
	[layer setShadowOpacity:0.25];
	[layer setShadowRadius:10];
	[layer setShadowOffset:CGSizeMake(0, 4)];
	[self _updateColors];
}

@end

@implementation UIPopoverPresentationController {
	_UIPopoverView *_balloon;
	UIPopoverArrowDirection _permitted;
	UIPopoverArrowDirection _arrow;
	UIView *_sourceView;
	CGRect _sourceRect;
	BOOL _overlaps;
	UIBarButtonItem *_barButtonItem;
	NSArray *_passthroughViews;
	UIColor *_backgroundColor;
	/* The press being tracked asked for the dismissal already. */
	BOOL _askedOnPress;
}

@dynamic delegate;

- (instancetype)initWithPresentedViewController:(UIViewController *)presented
                       presentingViewController:(UIViewController *)presenting
{
	if ((self = [super initWithPresentedViewController:presented presentingViewController:presenting])) {
		_permitted = UIPopoverArrowDirectionAny;
		_arrow = UIPopoverArrowDirectionUnknown;
		_sourceRect = CGRectNull;
	}
	return self;
}

- (UIPopoverArrowDirection)permittedArrowDirections { return _permitted; }
- (void)setPermittedArrowDirections:(UIPopoverArrowDirection)directions { _permitted = directions; }
- (UIPopoverArrowDirection)arrowDirection { return _arrow; }
- (UIView *)sourceView { return _sourceView; }
- (void)setSourceView:(UIView *)view { _sourceView = view; }
- (CGRect)sourceRect { return _sourceRect; }
- (void)setSourceRect:(CGRect)rect { _sourceRect = rect; }
- (BOOL)canOverlapSourceViewRect { return _overlaps; }
- (void)setCanOverlapSourceViewRect:(BOOL)overlaps { _overlaps = overlaps; }
- (UIBarButtonItem *)barButtonItem { return _barButtonItem; }
- (void)setBarButtonItem:(UIBarButtonItem *)item { _barButtonItem = item; }
- (NSArray *)passthroughViews { return _passthroughViews; }
- (void)setPassthroughViews:(NSArray *)views { _passthroughViews = [views copy]; }
- (UIColor *)backgroundColor { return _backgroundColor; }
- (void)setBackgroundColor:(UIColor *)color
{
	_backgroundColor = color;
	if (_balloon != nil) {
		_balloon->_color = color;
		[_balloon _updateColors];
	}
}

/* What is presented is the balloon around the controller's view. */
- (UIView *)presentedView
{
	if (_balloon != nil)
		return _balloon;
	UIView *content = [super presentedView];
	if (content == nil)
		return nil;
	_UIPopoverView *balloon = [[_UIPopoverView alloc] initWithFrame:CGRectZero];
	Class cls = [self popoverBackgroundViewClass];
	balloon->_arrowHeight = [self _arrowHeight];
	balloon->_insets = [self _contentInsets];
	balloon->_color = _backgroundColor;
	if (cls != Nil) {
		balloon->_background = [[cls alloc] initWithFrame:CGRectZero];
		[balloon addSubview:balloon->_background];
	}
	balloon->_clip = [[UIView alloc] initWithFrame:CGRectZero];
	if (cls == Nil)
		[[balloon->_clip layer] setCornerRadius:popoverRadius];
	[balloon->_clip setClipsToBounds:YES];
	[balloon addSubview:balloon->_clip];
	balloon->_content = content;
	[balloon->_clip addSubview:content];
	_balloon = balloon;
	return balloon;
}

- (CGFloat)_arrowHeight
{
	Class cls = [self popoverBackgroundViewClass];
	return cls != Nil ? [cls arrowHeight] : popoverArrowHeight;
}

- (UIEdgeInsets)_contentInsets
{
	Class cls = [self popoverBackgroundViewClass];
	return cls != Nil ? [cls contentViewInsets] : UIEdgeInsetsZero;
}

/* The application gets its view back without the balloon. */
- (void)dismissalTransitionDidEnd:(BOOL)completed
{
	[super dismissalTransitionDidEnd:completed];
	if (!completed || _balloon == nil)
		return;
	if ([_balloon->_content superview] == _balloon->_clip)
		[_balloon->_content removeFromSuperview];
	_balloon = nil;
}
- (BOOL)shouldRemovePresentersView { return NO; }
- (UIColor *)_dimmingColor { return nil; }
- (void)_userDismiss
{
	if (!_askedOnPress)
		[self _dismissByUser];
}

/* Where a press outside of the popover goes; nil if it stays with the popover. */
- (UIView *)_viewForPressOutside:(CGPoint)location inWindow:(UIWindow *)window
{
	for (UIView *view in _passthroughViews) {
		if ([view window] != window)
			continue;
		UIView *hit = [view hitTest:[view convertPoint:location fromView:nil] withEvent:nil];
		if (hit != nil)
			return hit;
	}
	_askedOnPress = NO;
	/* QUIRK: on a Mac the press that closes a popover also reaches what is under it, as with a transient NSPopover; on
	 * iOS it only closes the popover.  Not documented for UIKit.  Evidence: observed by hand in a Mac Catalyst program on
	 * macOS (tier 2).  Test: tests/src/uikit_popover_click_outside.m */
	if (_UIKitIsIOS())
		return nil;
	_askedOnPress = YES;
	if (![self _dismissByUser])
		return nil;
	[[self containerView] setUserInteractionEnabled:NO];
	return [window hitTest:[window convertPoint:location fromView:nil] withEvent:nil];
}

- (CGRect)_anchorRect
{
	UIView *view = _sourceView;
	CGRect rect = _sourceRect;
	if (_barButtonItem != nil && [(id)_barButtonItem respondsToSelector:@selector(_view)]) {
		view = [(id)_barButtonItem performSelector:@selector(_view)];
		rect = CGRectNull;
	}
	CGRect bounds = [[self containerView] bounds];
	if (view == nil)
		return CGRectMake(CGRectGetMidX(bounds), CGRectGetMidY(bounds), 0, 0);
	if (CGRectIsNull(rect))
		rect = [view bounds];
	return [view convertRect:rect toView:[self containerView]];
}

/* Below, above, right of and left of the source, in that order, taking the
 * first permitted side with room. */
- (CGRect)frameOfPresentedViewInContainerView
{
	CGRect bounds = _UIKitBoundsBelowToolbar([self containerView]);
	CGSize size = [[self presentedViewController] preferredContentSize];
	if (size.width <= 0 || size.height <= 0)
		size = CGSizeMake(320, 480);
	UIEdgeInsets insets = [self _contentInsets];
	CGFloat arrow = [self _arrowHeight];
	size.width = MIN(size.width + insets.left + insets.right, bounds.size.width);
	size.height = MIN(size.height + insets.top + insets.bottom, bounds.size.height);
	CGRect anchor = [self _anchorRect];
	CGFloat x = CGRectGetMidX(anchor) - size.width / 2;
	CGFloat y = CGRectGetMidY(anchor) - size.height / 2;
	/* The arrow lies between the source and the body. */
	if ((_permitted & UIPopoverArrowDirectionUp) && CGRectGetMaxY(anchor) + size.height + arrow <= CGRectGetMaxY(bounds)) {
		y = CGRectGetMaxY(anchor);
		_arrow = UIPopoverArrowDirectionUp;
	} else if ((_permitted & UIPopoverArrowDirectionDown)
	           && CGRectGetMinY(anchor) - size.height - arrow >= CGRectGetMinY(bounds)) {
		y = CGRectGetMinY(anchor) - size.height - arrow;
		_arrow = UIPopoverArrowDirectionDown;
	} else if ((_permitted & UIPopoverArrowDirectionLeft)
	           && CGRectGetMaxX(anchor) + size.width + arrow <= CGRectGetMaxX(bounds)) {
		x = CGRectGetMaxX(anchor);
		_arrow = UIPopoverArrowDirectionLeft;
	} else if ((_permitted & UIPopoverArrowDirectionRight)
	           && CGRectGetMinX(anchor) - size.width - arrow >= CGRectGetMinX(bounds)) {
		x = CGRectGetMinX(anchor) - size.width - arrow;
		_arrow = UIPopoverArrowDirectionRight;
	}
	BOOL vertical = _arrow == UIPopoverArrowDirectionUp || _arrow == UIPopoverArrowDirectionDown;
	if (vertical)
		size.height += arrow;
	else if (_arrow == UIPopoverArrowDirectionLeft || _arrow == UIPopoverArrowDirectionRight)
		size.width += arrow;
	x = floor(MAX(CGRectGetMinX(bounds), MIN(x, CGRectGetMaxX(bounds) - size.width)));
	y = floor(MAX(CGRectGetMinY(bounds), MIN(y, CGRectGetMaxY(bounds) - size.height)));
	if (_balloon != nil) {
		_balloon->_arrow = _arrow;
		_balloon->_arrowOffset = vertical ? CGRectGetMidX(anchor) - (x + size.width / 2)
		                                  : CGRectGetMidY(anchor) - (y + size.height / 2);
		[_balloon setNeedsLayout];
	}
	return CGRectMake(x, y, size.width, size.height);
}

- (void)presentationTransitionWillBegin
{
	id<UIPopoverPresentationControllerDelegate> delegate = [self delegate];
	if ([delegate respondsToSelector:@selector(prepareForPopoverPresentation:)])
		[delegate prepareForPopoverPresentation:self];
}

@end

@implementation UISheetPresentationControllerDetent {
	UISheetPresentationControllerDetentIdentifier _identifier;
	CGFloat (^_resolver)(id);
}

- (instancetype)_initWithIdentifier:(NSString *)identifier resolver:(CGFloat (^)(id))resolver
{
	if ((self = [super init])) {
		_identifier = [identifier copy];
		_resolver = [resolver copy];
	}
	return self;
}

+ (instancetype)mediumDetent
{
	return [[self alloc] _initWithIdentifier:UISheetPresentationControllerDetentIdentifierMedium resolver:nil];
}

+ (instancetype)largeDetent
{
	return [[self alloc] _initWithIdentifier:UISheetPresentationControllerDetentIdentifierLarge resolver:nil];
}

// The system detents are half and all of the maximum value.
- (CGFloat)resolvedValueInContext:(id<UISheetPresentationControllerDetentResolutionContext>)context
{
	if (_resolver != nil)
		return _resolver(context);
	CGFloat maximum = context.maximumDetentValue;
	return [_identifier isEqualToString:UISheetPresentationControllerDetentIdentifierMedium] ? maximum / 2 : maximum;
}

+ (instancetype)customDetentWithIdentifier:(UISheetPresentationControllerDetentIdentifier)identifier
                                  resolver:(CGFloat (^)(id))resolver
{
	return [[self alloc] _initWithIdentifier:identifier ?: [[NSUUID UUID] UUIDString] resolver:resolver];
}

- (UISheetPresentationControllerDetentIdentifier)identifier { return _identifier; }

@end

/* A sheet lies in a view of its own size, not directly in the container: applications fit their view to its superview. */
@interface _UISheetView : UIView {
@public
	UIView *_content;
}
@end

@implementation _UISheetView
- (void)setFrame:(CGRect)frame
{
	[super setFrame:frame];
	if ([_content superview] == self)
		[_content setFrame:[self bounds]];
}
@end

/* The detents are stored; a Mac sheet is not resizable by dragging, so they do
 * not change its size. */
@implementation UISheetPresentationController {
	_UISheetView *_sheet;
	UIView *_sourceView;
	NSArray *_detents;
	NSString *_selected;
	NSString *_undimmed;
	BOOL _grabber;
	BOOL _noScrollExpand;
	BOOL _edgeAttached;
	BOOL _widthFollows;
	CGFloat _radius;
}

@dynamic delegate;

- (instancetype)initWithPresentedViewController:(UIViewController *)presented
                       presentingViewController:(UIViewController *)presenting
{
	if ((self = [super initWithPresentedViewController:presented presentingViewController:presenting]))
		_detents = @[[UISheetPresentationControllerDetent largeDetent]];
	return self;
}

- (UIView *)presentedView
{
	UIView *content = [super presentedView];
	if (_sheet != nil || content == nil || ![self _isSheet])
		return _sheet ?: content;
	_sheet = [[_UISheetView alloc] initWithFrame:[content bounds]];
	_sheet->_content = content;
	[_sheet addSubview:content];
	return _sheet;
}

- (void)dismissalTransitionDidEnd:(BOOL)completed
{
	[super dismissalTransitionDidEnd:completed];
	if (!completed || _sheet == nil)
		return;
	if ([_sheet->_content superview] == _sheet)
		[_sheet->_content removeFromSuperview];
	_sheet = nil;
}

- (UIView *)sourceView { return _sourceView; }
- (void)setSourceView:(UIView *)view { _sourceView = view; }
- (NSArray *)detents { return _detents; }
- (void)setDetents:(NSArray *)detents { _detents = [detents copy]; }
- (NSString *)selectedDetentIdentifier { return _selected; }
- (void)setSelectedDetentIdentifier:(NSString *)identifier { _selected = [identifier copy]; }
- (NSString *)largestUndimmedDetentIdentifier { return _undimmed; }
- (void)setLargestUndimmedDetentIdentifier:(NSString *)identifier { _undimmed = [identifier copy]; }
- (BOOL)prefersGrabberVisible { return _grabber; }
- (void)setPrefersGrabberVisible:(BOOL)visible { _grabber = visible; }
- (BOOL)prefersScrollingExpandsWhenScrolledToEdge { return !_noScrollExpand; }
- (void)setPrefersScrollingExpandsWhenScrolledToEdge:(BOOL)expands { _noScrollExpand = !expands; }
- (BOOL)prefersEdgeAttachedInCompactHeight { return _edgeAttached; }
- (void)setPrefersEdgeAttachedInCompactHeight:(BOOL)attached { _edgeAttached = attached; }
- (BOOL)widthFollowsPreferredContentSizeWhenEdgeAttached { return _widthFollows; }
- (void)setWidthFollowsPreferredContentSizeWhenEdgeAttached:(BOOL)follows { _widthFollows = follows; }
- (CGFloat)preferredCornerRadius { return _radius; }
- (void)setPreferredCornerRadius:(CGFloat)radius { _radius = radius; }

- (void)animateChanges:(void (NS_NOESCAPE ^)(void))changes
{
	[UIView animateWithDuration:presentationDuration animations:^{
		changes();
		[[self containerView] layoutIfNeeded];
	}];
}

- (void)invalidateDetents {}

@end

UIView *_UIKitViewForPress(UIWindow *window, CGPoint location)
{
	UIView *view = [window hitTest:[window convertPoint:location fromView:nil] withEvent:nil];
	/* One popover may lie over another. */
	while ([[view superview] isKindOfClass:[_UIPresentationContainerView class]]) {
		UIPresentationController *owner = [(_UIPresentationContainerView *)[view superview] owner];
		if (![owner isKindOfClass:[UIPopoverPresentationController class]] || ![owner _isDimmingView:view])
			break;
		UIView *next = [(UIPopoverPresentationController *)owner _viewForPressOutside:location inWindow:window];
		if (next == nil || next == view)
			break;
		view = next;
	}
	return view;
}
