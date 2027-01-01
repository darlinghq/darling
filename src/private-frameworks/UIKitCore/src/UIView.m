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
#import "UIKitCoreAppearancePrivate.h"
#import "UIViewExtrasPrivate.h"
#import "UIKitLayoutPrivate.h"
#import "DarlingLayoutEngine.h"
#import <QuartzCore/QuartzCore.h>
#import <objc/runtime.h>
#import "UIKitNibCoding.h"

// The values were read from a Mac Catalyst process on macOS 27.3.
const CGFloat UIViewNoIntrinsicMetric = -1;
const CGSize UILayoutFittingCompressedSize = {0, 0};
const CGSize UILayoutFittingExpandedSize = {10000, 10000};

@implementation UIView {
	CALayer *_layer;
	__weak UIView *_superview;
	NSMutableArray<UIView *> *_subviews;
	__weak UIViewController *_viewController;
	UIColor *_backgroundColor;
	UIColor *_tintColor;
	NSInteger _tag;
	UIViewContentMode _contentMode;
	UIViewAutoresizing _autoresizingMask;
	UIEdgeInsets _layoutMargins;
	BOOL _userInteractionDisabled;
	BOOL _multipleTouchEnabled;
	BOOL _autoresizesSubviews;
	BOOL _clearsContextBeforeDrawing;
	BOOL _drawsContent;
	BOOL _opaque;
	/* When something the layout engine keeps of the view, or of a view inside of it, last changed (CoreAutoLayout/DarlingLayoutItem.h). */
	uint64_t _layoutChangedAt, _layoutSubtreeChangedAt;
}

/* In UIView+AutoLayout.m. */
@dynamic safeAreaInsets;

+ (Class)layerClass
{
	return [CALayer class];
}

/* Private. A plain view ignores the setting; UIButton, UISlider and UISwitch each keep their own, as on
 * macOS 26.7.3. Nothing reads it here: UIDevice reports the iPad idiom. */
+ (void)_setAllowsUnsupportedMacIdiomBehavior:(BOOL)allows { }
+ (BOOL)_allowsUnsupportedMacIdiomBehavior { return NO; }

/* A view has backing content only when its class overrides drawRect:;
 * otherwise its layer shows just the background color and sublayers. */
static BOOL overridesDrawRect(Class cls)
{
	return class_getMethodImplementation(cls, @selector(drawRect:))
	       != class_getMethodImplementation([UIView class], @selector(drawRect:));
}

- (void)_commonInit
{
	_layer = [[[self class] layerClass] layer];
	[_layer setDelegate:self];
	_subviews = [[NSMutableArray alloc] init];
	_autoresizesSubviews = YES;
	_clearsContextBeforeDrawing = YES;
	_opaque = YES;
	_layoutMargins = UIEdgeInsetsMake(8, 8, 8, 8);
	_drawsContent = overridesDrawRect([self class]);
	if (_drawsContent)
		[_layer setNeedsDisplay];
}

- (instancetype)init
{
	return [self initWithFrame:CGRectZero];
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super init])) {
		[self _commonInit];
		[self setFrame:frame];
	}
	return self;
}

/* The view's archived geometry, subviews, constraints and properties
 * (UIKitNibDecoding.m); subclasses decode their own values after. */
- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init])) {
		[self _commonInit];
		UINibDecodeView(self, coder);
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	UINibEncodeView(self, coder);
}

- (void)dealloc
{
	[_layer setDelegate:nil];
}

- (CALayer *)layer
{
	return _layer;
}

#pragma mark - Geometry

/* frame is derived from center, bounds size and transform, with the layer's
 * anchor point as the transform's origin. */
- (CGRect)frame
{
	CGRect bounds = [_layer bounds];
	CGPoint anchor = [_layer anchorPoint];
	CGPoint position = [_layer position];
	CGRect local = CGRectMake(-anchor.x * bounds.size.width, -anchor.y * bounds.size.height,
	                          bounds.size.width, bounds.size.height);
	CGRect rect = CGRectApplyAffineTransform(local, [_layer affineTransform]);
	return CGRectOffset(rect, position.x, position.y);
}

/* Setting the frame of a transformed view is undefined in UIKit; here it
 * sets the size and moves the anchor point as if the transform were the
 * identity. */
- (void)setFrame:(CGRect)frame
{
	frame = CGRectStandardize(frame);
	CGRect bounds = [_layer bounds];
	CGPoint anchor = [_layer anchorPoint];
	bounds.size = frame.size;
	[self setBounds:bounds];
	[self setCenter:CGPointMake(frame.origin.x + anchor.x * frame.size.width,
	                            frame.origin.y + anchor.y * frame.size.height)];
}

- (CGRect)bounds
{
	return [_layer bounds];
}

- (void)setBounds:(CGRect)bounds
{
	CGRect old = [_layer bounds];
	if (CGRectEqualToRect(old, bounds))
		return;
	_UIViewWillSetAnimatableProperty(self, @"bounds");
	[_layer setBounds:bounds];
	if (CGSizeEqualToSize(old.size, bounds.size) && [self _layoutIgnoresBoundsOrigin])
		_UIViewDidScrollLayout(self);
	else
		_UIViewGeometryDidChange(self);
	if (!CGSizeEqualToSize(old.size, bounds.size)) {
		if (_autoresizesSubviews)
			[self _resizeSubviewsFromSize:old.size];
		if (_drawsContent && (_contentMode == UIViewContentModeRedraw))
			[self setNeedsDisplay];
	}
}

- (CGPoint)center
{
	return [_layer position];
}

- (void)setCenter:(CGPoint)center
{
	if (CGPointEqualToPoint(center, [_layer position]))
		return;
	_UIViewWillSetAnimatableProperty(self, @"position");
	[_layer setPosition:center];
	_UIViewGeometryDidChange(self);
}

- (CGAffineTransform)transform
{
	return [_layer affineTransform];
}

- (void)setTransform:(CGAffineTransform)transform
{
	_UIViewWillSetAnimatableProperty(self, @"transform");
	[_layer setAffineTransform:transform];
}

- (CGFloat)contentScaleFactor
{
	return [_layer contentsScale];
}

- (void)setContentScaleFactor:(CGFloat)scale
{
	[_layer setContentsScale:scale];
}

/* The autoresizing mask spreads a change of the superview's size over the
 * flexible parts of each subview's frame, evenly. */
- (void)_resizeSubviewsFromSize:(CGSize)oldSize
{
	CGSize newSize = [_layer bounds].size;
	CGFloat dw = newSize.width - oldSize.width;
	CGFloat dh = newSize.height - oldSize.height;
	for (UIView *subview in _subviews) {
		UIViewAutoresizing mask = subview->_autoresizingMask;
		if (mask == UIViewAutoresizingNone)
			continue;
		CGRect frame = [subview frame];
		int hParts = !!(mask & UIViewAutoresizingFlexibleLeftMargin) + !!(mask & UIViewAutoresizingFlexibleWidth)
		             + !!(mask & UIViewAutoresizingFlexibleRightMargin);
		int vParts = !!(mask & UIViewAutoresizingFlexibleTopMargin) + !!(mask & UIViewAutoresizingFlexibleHeight)
		             + !!(mask & UIViewAutoresizingFlexibleBottomMargin);
		if (hParts > 0) {
			CGFloat share = dw / hParts;
			if (mask & UIViewAutoresizingFlexibleLeftMargin)
				frame.origin.x += share;
			if (mask & UIViewAutoresizingFlexibleWidth)
				frame.size.width = MAX(0, frame.size.width + share);
		}
		if (vParts > 0) {
			CGFloat share = dh / vParts;
			if (mask & UIViewAutoresizingFlexibleTopMargin)
				frame.origin.y += share;
			if (mask & UIViewAutoresizingFlexibleHeight)
				frame.size.height = MAX(0, frame.size.height + share);
		}
		[subview setFrame:frame];
	}
}

- (BOOL)autoresizesSubviews { return _autoresizesSubviews; }
- (void)setAutoresizesSubviews:(BOOL)value { _autoresizesSubviews = value; }
- (UIViewAutoresizing)autoresizingMask { return _autoresizingMask; }
- (void)setAutoresizingMask:(UIViewAutoresizing)mask { _autoresizingMask = mask; }

- (CGSize)sizeThatFits:(CGSize)size
{
	return [self bounds].size;
}

- (void)sizeToFit
{
	CGRect frame = [self frame];
	frame.size = [self sizeThatFits:frame.size];
	[self setFrame:frame];
}

- (CGSize)intrinsicContentSize
{
	return CGSizeMake(UIViewNoIntrinsicMetric, UIViewNoIntrinsicMetric);
}

- (void)invalidateIntrinsicContentSize
{
	_UIViewIntrinsicSizeDidInvalidate(self);
	[[self superview] _subviewIntrinsicContentSizeDidChange:self];
}

/* For a superview that places its subviews by their intrinsic sizes, as AppSupportUI's containers do: it is not laid
 * out for this by itself. */
- (void)_subviewIntrinsicContentSizeDidChange:(UIView *)subview {}

- (UIEdgeInsets)layoutMargins { return _UIViewEffectiveLayoutMargins(self, _layoutMargins); }

- (void)setLayoutMargins:(UIEdgeInsets)margins
{
	// QUIRK: margins that the view already has ask for no layout, also not inside its own layoutSubviews.
	// Not documented. Evidence: observed on macOS 26.7.3 (Catalyst, tier 2). Test: uikit_cell_same_values.
	if (UIEdgeInsetsEqualToEdgeInsets(_layoutMargins, margins))
		return;
	_layoutMargins = margins;
	_UIViewLayoutInsetsDidChange(self);
	[self setNeedsLayout];
	[self layoutMarginsDidChange];
}

#pragma mark - Hierarchy

- (UIView *)superview
{
	return _superview;
}

- (NSArray<UIView *> *)subviews
{
	return [_subviews copy];
}

- (UIWindow *)window
{
	for (UIView *view = self; view != nil; view = view->_superview)
		if ([view isKindOfClass:[UIWindow class]])
			return (UIWindow *)view;
	return nil;
}

- (UIResponder *)nextResponder
{
	UIViewController *controller = _viewController;
	if (controller != nil)
		return controller;
	return _superview;
}

/* What the layout engine keeps of the view (its lists of subviews, constraints and guides, its flags and its intrinsic size) is
 * to be read again. The constraints of a stack view are made from what its arranged views answer. */
void _UIViewLayoutListsDidChange(UIView *view)
{
	uint64_t stamp = DarlingLayoutNextStamp();
	BOOL read = YES;
	while (view != nil) {
		if (read)
			view->_layoutChangedAt = stamp;
		view->_layoutSubtreeChangedAt = stamp;
		view = view->_superview;
		read = read && [view isKindOfClass:[UIStackView class]];
	}
}

- (uint64_t)_layoutChangedAt { return _layoutChangedAt; }
- (uint64_t)_layoutSubtreeChangedAt { return _layoutSubtreeChangedAt; }

- (UIViewController *)_viewController
{
	return _viewController;
}

- (void)_setViewController:(UIViewController *)controller
{
	_viewController = controller;
	if (controller != nil)
		_UIViewNoteConstraintClass(self);
}

- (void)_propagateWillMoveToWindow:(UIWindow *)window
{
	[self willMoveToWindow:window];
	for (UIView *subview in [_subviews copy])
		[subview _propagateWillMoveToWindow:window];
}

#pragma mark - Focus

/* The views that asked to be the first responder while they weren't in a visible window. */
static NSHashTable<UIView *> *sAwaitingFocus;

/* QUIRK: a view that isn't in a visible window can't be the first responder.  It answers NO, and becomes the first
 * responder when it comes into one, unless it was asked to resign before.  If several views of a tree have asked, the
 * first one in the order of the tree gets the focus and the others are forgotten.  Only the demand for an active view
 * hierarchy is documented.  Evidence: black-box observation in a Mac Catalyst process on macOS 27.3 (tier 2).
 * Test: tests/src/uikit_first_responder_window.m */
- (BOOL)becomeFirstResponder
{
	UIWindow *window = [self window];
	if ([self isFirstResponder] || (window != nil && ![window isHidden])) {
		[sAwaitingFocus removeObject:self];
		return [super becomeFirstResponder];
	}
	if ([self canBecomeFirstResponder]) {
		if (sAwaitingFocus == nil)
			sAwaitingFocus = [NSHashTable weakObjectsHashTable];
		[sAwaitingFocus addObject:self];
	}
	return NO;
}

- (BOOL)resignFirstResponder
{
	[sAwaitingFocus removeObject:self];
	return [super resignFirstResponder];
}

static UIView *firstOf(NSArray<UIView *> *views, UIView *tree)
{
	if ([views indexOfObjectIdenticalTo:tree] != NSNotFound)
		return tree;
	for (UIView *subview in tree->_subviews) {
		UIView *found = firstOf(views, subview);
		if (found != nil)
			return found;
	}
	return nil;
}

- (void)_grantAwaitedFocus
{
	UIWindow *window = [self window];
	if ([sAwaitingFocus count] == 0 || window == nil || [window isHidden])
		return;
	NSMutableArray<UIView *> *views = [NSMutableArray array];
	for (UIView *view in [sAwaitingFocus allObjects])
		if ([view isDescendantOfView:self])
			[views addObject:view];
	if ([views count] == 0)
		return;
	for (UIView *view in views)
		[sAwaitingFocus removeObject:view];
	[firstOf(views, self) becomeFirstResponder];
}

- (void)_propagateDidMoveToWindow
{
	if ([self window] == nil) {
		if ([self isFirstResponder])
			[self resignFirstResponder];
		/* Nor does a controller stay the first responder without its view in a window. */
		UIViewController *controller = _viewController;
		if (!_UIKitIsIOS() && [controller isFirstResponder])
			[controller resignFirstResponder];
	}
	if ([self window] != nil) {
		_UIKitApplyAppearance(self);
		[self _traitsMayHaveChanged];
	}
	[self didMoveToWindow];
	for (UIView *subview in [_subviews copy])
		[subview _propagateDidMoveToWindow];
}

/* Puts the view's layer at the position matching index in _subviews: views'
 * layers keep the subviews' order, while other sublayers stay where they are. */
- (void)_insertLayerOfSubviewAtIndex:(NSUInteger)index
{
	CALayer *layer = [[_subviews objectAtIndex:index] layer];
	if (index + 1 < [_subviews count])
		[_layer insertSublayer:layer below:[[_subviews objectAtIndex:index + 1] layer]];
	else if (index > 0)
		[_layer insertSublayer:layer above:[[_subviews objectAtIndex:index - 1] layer]];
	else
		[_layer addSublayer:layer];
}

/* Whether view is one of the subviews of superview; NO for a nil view, which
 * the calls below ignore.
 * QUIRK: addSubview:, insertSubview:atIndex:, insertSubview:aboveSubview:, insertSubview:belowSubview:,
 * bringSubviewToFront: and sendSubviewToBack: with a nil view raise nothing and leave the subviews as they
 * are, although the header declares the view nonnull. Evidence: black-box observation in a Mac Catalyst
 * process on macOS 26.7.3 (tier 2). Test: tests/src/uikit_view_nil_subview.m */
static BOOL isSubviewOf(UIView *view, UIView *superview)
{
	return view != nil && view->_superview == superview;
}

- (void)insertSubview:(UIView *)view atIndex:(NSInteger)index
{
	if (view == nil || view == self)
		return;
	UIWindow *oldWindow = [view window];
	UIWindow *newWindow = [self window];
	if (view->_superview == self) {
		/* Reordering within the same superview: no move callbacks, and nothing
		 * at all for a view that is there already. */
		NSUInteger last = [_subviews count] - 1;
		if ([_subviews indexOfObjectIdenticalTo:view] == MIN((NSUInteger)MAX(index, 0), last) && [view->_layer superlayer] == _layer)
			return;
		[_subviews removeObjectIdenticalTo:view];
		NSUInteger at = MIN((NSUInteger)MAX(index, 0), [_subviews count]);
		[_subviews insertObject:view atIndex:at];
		_UIViewLayoutListsDidChange(self);
		[view->_layer removeFromSuperlayer];
		[self _insertLayerOfSubviewAtIndex:at];
		return;
	}
	[view willMoveToSuperview:self];
	if (oldWindow != newWindow)
		[view _propagateWillMoveToWindow:newWindow];
	UIView *oldSuperview = view->_superview;
	if (oldSuperview != nil) {
		_UIViewWillLeaveSuperview(view, oldSuperview);
		[oldSuperview willRemoveSubview:view];
		[oldSuperview->_subviews removeObjectIdenticalTo:view];
		_UIViewLayoutListsDidChange(oldSuperview);
	}
	[view->_layer removeFromSuperlayer];
	NSUInteger at = MIN((NSUInteger)MAX(index, 0), [_subviews count]);
	[_subviews insertObject:view atIndex:at];
	view->_superview = self;
	_UIViewLayoutListsDidChange(view);
	_UIViewLayoutListsDidChange(self);
	[self _insertLayerOfSubviewAtIndex:at];
	_UIViewNoteConstraintClass(view);
	_UIViewLayoutSubviewAdded(self, view);
	[view didMoveToSuperview];
	if (oldWindow != newWindow)
		[view _propagateDidMoveToWindow];
	[self didAddSubview:view];
	if (oldWindow != newWindow)
		[view _grantAwaitedFocus];
	/* The change of the sublayers has asked for a layout of the receiver. */
	[view setNeedsLayout];
}

- (void)addSubview:(UIView *)view
{
	/* Adding an existing subview again brings it to the front. */
	NSInteger count = (NSInteger)[_subviews count];
	[self insertSubview:view atIndex:isSubviewOf(view, self) ? count - 1 : count];
}

- (void)insertSubview:(UIView *)view belowSubview:(UIView *)sibling
{
	NSUInteger index = [_subviews indexOfObjectIdenticalTo:sibling];
	if (index == NSNotFound) {
		[self addSubview:view];
		return;
	}
	if (isSubviewOf(view, self) && [_subviews indexOfObjectIdenticalTo:view] < index)
		index--;
	[self insertSubview:view atIndex:(NSInteger)index];
}

- (void)insertSubview:(UIView *)view aboveSubview:(UIView *)sibling
{
	NSUInteger index = [_subviews indexOfObjectIdenticalTo:sibling];
	if (index == NSNotFound) {
		[self addSubview:view];
		return;
	}
	if (isSubviewOf(view, self) && [_subviews indexOfObjectIdenticalTo:view] < index)
		index--;
	[self insertSubview:view atIndex:(NSInteger)index + 1];
}

- (void)bringSubviewToFront:(UIView *)view
{
	if (isSubviewOf(view, self))
		[self insertSubview:view atIndex:(NSInteger)[_subviews count] - 1];
}

- (void)sendSubviewToBack:(UIView *)view
{
	if (isSubviewOf(view, self))
		[self insertSubview:view atIndex:0];
}

- (void)exchangeSubviewAtIndex:(NSInteger)index1 withSubviewAtIndex:(NSInteger)index2
{
	NSInteger count = (NSInteger)[_subviews count];
	if (index1 < 0 || index2 < 0 || index1 >= count || index2 >= count || index1 == index2)
		return;
	[_subviews exchangeObjectAtIndex:(NSUInteger)index1 withObjectAtIndex:(NSUInteger)index2];
	_UIViewLayoutListsDidChange(self);
	for (UIView *subview in _subviews)
		[subview->_layer removeFromSuperlayer];
	for (NSUInteger i = 0; i < [_subviews count]; i++)
		[self _insertLayerOfSubviewAtIndex:i];
}

- (void)removeFromSuperview
{
	UIView *superview = _superview;
	if (superview == nil)
		return;
	UIWindow *oldWindow = [self window];
	[superview willRemoveSubview:self];
	_UIViewWillLeaveSuperview(self, superview);
	[self willMoveToSuperview:nil];
	if (oldWindow != nil)
		[self _propagateWillMoveToWindow:nil];
	[superview->_subviews removeObjectIdenticalTo:self];
	_superview = nil;
	[_layer removeFromSuperlayer];
	_UIViewLayoutInputsDidChange(superview);
	[self didMoveToSuperview];
	if (oldWindow != nil)
		[self _propagateDidMoveToWindow];
}

- (void)didAddSubview:(UIView *)subview {}
- (void)willRemoveSubview:(UIView *)subview {}
- (void)willMoveToSuperview:(UIView *)newSuperview {}
- (void)didMoveToSuperview {}
- (void)willMoveToWindow:(UIWindow *)newWindow {}
- (void)didMoveToWindow {}

- (BOOL)isDescendantOfView:(UIView *)view
{
	for (UIView *candidate = self; candidate != nil; candidate = candidate->_superview)
		if (candidate == view)
			return YES;
	return NO;
}

/* Depth-first, the receiver first. */
- (UIView *)viewWithTag:(NSInteger)tag
{
	if (_tag == tag)
		return self;
	for (UIView *subview in _subviews) {
		UIView *found = [subview viewWithTag:tag];
		if (found != nil)
			return found;
	}
	return nil;
}

#pragma mark - Layout

- (void)setNeedsLayout
{
	[_layer setNeedsLayout];
}

- (void)layoutIfNeeded
{
	_UIViewApplyConstraintLayout(self);
	[_layer layoutIfNeeded];
}

- (void)layoutSubviews
{
}

/* CALayer asks its delegate to lay out when it needs layout. */
- (void)layoutSublayersOfLayer:(CALayer *)layer
{
	if (layer != _layer)
		return;
	UIViewController *controller = _viewController;
	[controller viewWillLayoutSubviews];
	_UIViewApplyConstraintLayout(self);
	BOOL outer = _UIViewSetLayingOut(self, YES);
	@try {
		[self layoutSubviews];
	} @finally {
		_UIViewSetLayingOut(self, outer);
	}
	[controller viewDidLayoutSubviews];
	[controller _presentationContextDidLayOut];
}

#pragma mark - Hit testing and coordinates

- (BOOL)pointInside:(CGPoint)point withEvent:(UIEvent *)event
{
	return CGRectContainsPoint([self bounds], point);
}

- (UIView *)hitTest:(CGPoint)point withEvent:(UIEvent *)event
{
	if ([self isHidden] || _userInteractionDisabled || [self alpha] < 0.01)
		return nil;
	if (![self pointInside:point withEvent:event])
		return nil;
	for (UIView *subview in [_subviews reverseObjectEnumerator]) {
		UIView *hit = [subview hitTest:[subview convertPoint:point fromView:self] withEvent:event];
		if (hit != nil)
			return hit;
	}
	return self;
}

/* A point in the receiver's bounds, in its superview's coordinates. */
- (CGPoint)_pointToSuperview:(CGPoint)point
{
	CGRect bounds = [_layer bounds];
	CGPoint anchor = [_layer anchorPoint];
	CGPoint local = CGPointMake(point.x - bounds.origin.x - anchor.x * bounds.size.width,
	                            point.y - bounds.origin.y - anchor.y * bounds.size.height);
	local = CGPointApplyAffineTransform(local, [_layer affineTransform]);
	CGPoint position = [_layer position];
	return CGPointMake(local.x + position.x, local.y + position.y);
}

- (CGPoint)_pointFromSuperview:(CGPoint)point
{
	CGRect bounds = [_layer bounds];
	CGPoint anchor = [_layer anchorPoint];
	CGPoint position = [_layer position];
	CGPoint local = CGPointMake(point.x - position.x, point.y - position.y);
	local = CGPointApplyAffineTransform(local, CGAffineTransformInvert([_layer affineTransform]));
	return CGPointMake(local.x + bounds.origin.x + anchor.x * bounds.size.width,
	                   local.y + bounds.origin.y + anchor.y * bounds.size.height);
}

/* The topmost ancestor (the window when there is one). */
- (UIView *)_rootView
{
	UIView *view = self;
	while (view->_superview != nil)
		view = view->_superview;
	return view;
}

- (CGPoint)_pointToRoot:(CGPoint)point
{
	for (UIView *view = self; view->_superview != nil; view = view->_superview)
		point = [view _pointToSuperview:point];
	return point;
}

- (CGPoint)_pointFromRoot:(CGPoint)point
{
	NSMutableArray<UIView *> *chain = [NSMutableArray array];
	for (UIView *view = self; view->_superview != nil; view = view->_superview)
		[chain addObject:view];
	for (UIView *view in [chain reverseObjectEnumerator])
		point = [view _pointFromSuperview:point];
	return point;
}

/* A nil view means the window's coordinates.  Views in different windows
 * convert through screen coordinates, which coincide with window coordinates
 * here because every window fills its scene. */
- (CGPoint)convertPoint:(CGPoint)point toView:(UIView *)view
{
	CGPoint root = [self _pointToRoot:point];
	return view != nil ? [view _pointFromRoot:root] : root;
}

- (CGPoint)convertPoint:(CGPoint)point fromView:(UIView *)view
{
	CGPoint root = view != nil ? [view _pointToRoot:point] : point;
	return [self _pointFromRoot:root];
}

/* The bounding box of the converted corners. */
static CGRect convertRect(CGRect rect, CGPoint (^convert)(CGPoint))
{
	if (CGRectIsNull(rect))
		return rect;
	CGPoint a = convert(CGPointMake(CGRectGetMinX(rect), CGRectGetMinY(rect)));
	CGPoint b = convert(CGPointMake(CGRectGetMaxX(rect), CGRectGetMinY(rect)));
	CGPoint c = convert(CGPointMake(CGRectGetMinX(rect), CGRectGetMaxY(rect)));
	CGPoint d = convert(CGPointMake(CGRectGetMaxX(rect), CGRectGetMaxY(rect)));
	CGFloat minX = MIN(MIN(a.x, b.x), MIN(c.x, d.x)), maxX = MAX(MAX(a.x, b.x), MAX(c.x, d.x));
	CGFloat minY = MIN(MIN(a.y, b.y), MIN(c.y, d.y)), maxY = MAX(MAX(a.y, b.y), MAX(c.y, d.y));
	return CGRectMake(minX, minY, maxX - minX, maxY - minY);
}

- (CGRect)convertRect:(CGRect)rect toView:(UIView *)view
{
	return convertRect(rect, ^CGPoint(CGPoint p) { return [self convertPoint:p toView:view]; });
}

- (CGRect)convertRect:(CGRect)rect fromView:(UIView *)view
{
	return convertRect(rect, ^CGPoint(CGPoint p) { return [self convertPoint:p fromView:view]; });
}

#pragma mark - Appearance

- (BOOL)isUserInteractionEnabled { return !_userInteractionDisabled; }
- (void)setUserInteractionEnabled:(BOOL)enabled { _userInteractionDisabled = !enabled; }
- (BOOL)isMultipleTouchEnabled { return _multipleTouchEnabled; }
- (void)setMultipleTouchEnabled:(BOOL)enabled { _multipleTouchEnabled = enabled; }
- (NSInteger)tag { return _tag; }
- (void)setTag:(NSInteger)tag { _tag = tag; }
- (BOOL)clipsToBounds { return [_layer masksToBounds]; }
- (void)setClipsToBounds:(BOOL)clips { [_layer setMasksToBounds:clips]; }
- (CGFloat)alpha { return [_layer opacity]; }
- (void)setAlpha:(CGFloat)alpha
{
	_UIViewWillSetAnimatableProperty(self, @"opacity");
	[_layer setOpacity:(float)alpha];
}
/* opaque is a drawing hint (YES by default, as observed); it is not passed to
 * the layer, whose opaque flag would make the renderer skip blending. */
- (BOOL)isOpaque { return _opaque; }
- (void)setOpaque:(BOOL)opaque { _opaque = opaque; }
- (BOOL)isHidden { return [_layer isHidden]; }
- (void)setHidden:(BOOL)hidden
{
	if (hidden == [_layer isHidden])
		return;
	[_layer setHidden:hidden];
	/* A stack view leaves it out of its arrangement; other layouts do not see this. */
	if ([_superview isKindOfClass:[UIStackView class]])
		_UIViewLayoutInputsDidChange(self);
	[_superview setNeedsLayout];
}
- (BOOL)clearsContextBeforeDrawing { return _clearsContextBeforeDrawing; }
- (void)setClearsContextBeforeDrawing:(BOOL)value { _clearsContextBeforeDrawing = value; }
- (UIViewContentMode)contentMode { return _contentMode; }

- (void)setContentMode:(UIViewContentMode)mode
{
	static NSString *const gravities[] = {
		[UIViewContentModeScaleToFill] = @"resize",
		[UIViewContentModeScaleAspectFit] = @"resizeAspect",
		[UIViewContentModeScaleAspectFill] = @"resizeAspectFill",
		[UIViewContentModeRedraw] = @"resize",
		[UIViewContentModeCenter] = @"center",
		[UIViewContentModeTop] = @"top",
		[UIViewContentModeBottom] = @"bottom",
		[UIViewContentModeLeft] = @"left",
		[UIViewContentModeRight] = @"right",
		[UIViewContentModeTopLeft] = @"topLeft",
		[UIViewContentModeTopRight] = @"topRight",
		[UIViewContentModeBottomLeft] = @"bottomLeft",
		[UIViewContentModeBottomRight] = @"bottomRight",
	};
	_contentMode = mode;
	if (mode >= 0 && mode <= UIViewContentModeBottomRight)
		[_layer setContentsGravity:gravities[mode]];
}

- (UIColor *)backgroundColor
{
	return _backgroundColor;
}

- (void)setBackgroundColor:(UIColor *)color
{
	_backgroundColor = [color copy];
	_UIViewWillSetAnimatableProperty(self, @"backgroundColor");
	[_layer setBackgroundColor:[[color resolvedColorWithTraitCollection:[self traitCollection]] CGColor]];
}

/* The tint color is inherited from the superview; the system default is a
 * blue (UIKit documents no value). */
- (UIColor *)tintColor
{
	if (_UIKitViewTintIsDimmed(self))
		return _UIKitDimmedColor(_tintColor != nil ? _tintColor : [UIColor colorWithRed:0 green:122.0 / 255.0 blue:1 alpha:1]);
	if (_tintColor != nil)
		return _tintColor;
	UIView *superview = _superview;
	if (superview != nil)
		return [superview tintColor];
	return [UIColor colorWithRed:0 green:122.0 / 255.0 blue:1 alpha:1];
}

- (void)setTintColor:(UIColor *)color
{
	_tintColor = color;
	[self _tintColorChanged];
}

- (void)_tintColorChanged
{
	[self tintColorDidChange];
	for (UIView *subview in _subviews)
		if (subview->_tintColor == nil)
			[subview _tintColorChanged];
}

- (void)tintColorDidChange {}

#pragma mark - Drawing

- (void)drawRect:(CGRect)rect
{
}

- (void)setNeedsDisplay
{
	if (_drawsContent)
		[_layer setNeedsDisplay];
}

- (void)setNeedsDisplayInRect:(CGRect)rect
{
	if (_drawsContent)
		[_layer setNeedsDisplayInRect:rect];
}

/* The layer's content is drawRect: of the whole bounds, in a context made
 * current with UIGraphicsPushContext. */
- (void)drawLayer:(CALayer *)layer inContext:(CGContextRef)context
{
	if (layer != _layer || !_drawsContent)
		return;
	CGRect bounds = [_layer bounds];
	UITraitCollection *previousTraits = [UITraitCollection currentTraitCollection];
	[UITraitCollection setCurrentTraitCollection:[self traitCollection]];
	UIGraphicsPushContext(context);
	CGContextSaveGState(context);
	/* UIKit draws with the origin at the top left.  CALayer turns the context
	 * that way only under a flipped ancestor, which a view that is not on
	 * screen does not have. */
	if (![layer contentsAreFlipped]) {
		CGContextTranslateCTM(context, 0, CGRectGetMinY(bounds) + CGRectGetMaxY(bounds));
		CGContextScaleCTM(context, 1, -1);
	}
	if (_clearsContextBeforeDrawing)
		CGContextClearRect(context, bounds);
	[self drawRect:bounds];
	CGContextRestoreGState(context);
	UIGraphicsPopContext();
	[UITraitCollection setCurrentTraitCollection:previousTraits];
}

/* A view's property changes are animated inside animation blocks only. */
- (id<CAAction>)actionForLayer:(CALayer *)layer forKey:(NSString *)event
{
	return _UIViewAnimationAction(self, layer, event);
}

@end
