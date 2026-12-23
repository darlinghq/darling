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
 * Tooltips, the screen edge pan recognizer, targeted previews, and the two
 * interactions a Mac has no input for.
 */

#import "UIInputPrivate.h"
#import "UIGestureRecognizerPrivate.h"

#pragma mark - Screen edge pan

static const CGFloat kEdgeWidth = 20;

@implementation UIScreenEdgePanGestureRecognizer

@synthesize edges = _edges;

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	[super touchesBegan:touches withEvent:event];
	CGPoint at = [self _windowLocation];
	CGRect bounds = [[self _window] bounds];
	BOOL near = ((_edges & UIRectEdgeLeft) && at.x <= kEdgeWidth)
	            || ((_edges & UIRectEdgeRight) && at.x >= CGRectGetMaxX(bounds) - kEdgeWidth)
	            || ((_edges & UIRectEdgeTop) && at.y <= kEdgeWidth)
	            || ((_edges & UIRectEdgeBottom) && at.y >= CGRectGetMaxY(bounds) - kEdgeWidth);
	if (!near)
		[self setState:UIGestureRecognizerStateFailed];
}

@end

#pragma mark - Tooltips

@implementation UIToolTipConfiguration {
@public
	NSString *_toolTip;
	CGRect _sourceRect;
}

+ (instancetype)configurationWithToolTip:(NSString *)toolTip
{
	return [self configurationWithToolTip:toolTip inRect:CGRectNull];
}

+ (instancetype)configurationWithToolTip:(NSString *)toolTip inRect:(CGRect)rect
{
	UIToolTipConfiguration *configuration = [[self alloc] init];
	configuration->_toolTip = [toolTip copy];
	configuration->_sourceRect = rect;
	return configuration;
}

@end

/* The native window shows the tooltip of the view under the pointer. */
@implementation UIToolTipInteraction {
	__weak UIView *_view;
	UIHoverGestureRecognizer *_hover;
	NSString *_defaultToolTip;
}

@synthesize delegate = _delegate;

- (instancetype)init
{
	if ((self = [super init]))
		_hover = [[UIHoverGestureRecognizer alloc] initWithTarget:self action:@selector(_hovered:)];
	return self;
}

- (instancetype)initWithDefaultToolTip:(NSString *)toolTip
{
	if ((self = [self init]))
		_defaultToolTip = [toolTip copy];
	return self;
}

- (NSString *)defaultToolTip { return _defaultToolTip; }
- (void)setDefaultToolTip:(NSString *)toolTip { _defaultToolTip = [toolTip copy]; }
- (BOOL)isEnabled { return [_hover isEnabled]; }
- (void)setEnabled:(BOOL)enabled { [_hover setEnabled:enabled]; }
- (UIView *)view { return _view; }
- (void)willMoveToView:(UIView *)view { [_view removeGestureRecognizer:_hover]; }

- (void)didMoveToView:(UIView *)view
{
	_view = view;
	[view addGestureRecognizer:_hover];
}

- (void)_hovered:(UIHoverGestureRecognizer *)hover
{
	UIView *view = _view;
	UIMHHostWindow *host = [[[view window] windowScene] _hostWindow];
	if ([hover state] == UIGestureRecognizerStateEnded) {
		[host setToolTip:nil];
		return;
	}
	NSString *text = _defaultToolTip;
	id<UIToolTipInteractionDelegate> delegate = _delegate;
	if ([delegate respondsToSelector:@selector(toolTipInteraction:configurationAtPoint:)]) {
		UIToolTipConfiguration *configuration = [delegate toolTipInteraction:self
		                                                configurationAtPoint:[hover locationInView:view]];
		if (configuration != nil)
			text = configuration->_toolTip;
	}
	[host setToolTip:text];
}

@end

#pragma mark - Targeted previews

@implementation UIPreviewParameters {
	UIColor *_backgroundColor;
	UIBezierPath *_visiblePath, *_shadowPath;
}

- (UIColor *)backgroundColor { return _backgroundColor ?: [UIColor clearColor]; }
- (void)setBackgroundColor:(UIColor *)color { _backgroundColor = [color copy]; }
- (UIBezierPath *)visiblePath { return _visiblePath; }
- (void)setVisiblePath:(UIBezierPath *)path { _visiblePath = path; }
- (UIBezierPath *)shadowPath { return _shadowPath; }
- (void)setShadowPath:(UIBezierPath *)path { _shadowPath = path; }
- (id)copyWithZone:(NSZone *)zone { return self; }

@end

@implementation UIPreviewTarget {
	UIView *_container;
	CGPoint _center;
	CGAffineTransform _transform;
}

- (instancetype)initWithContainer:(UIView *)container center:(CGPoint)center transform:(CGAffineTransform)transform
{
	if ((self = [super init])) {
		_container = container;
		_center = center;
		_transform = transform;
	}
	return self;
}

- (instancetype)initWithContainer:(UIView *)container center:(CGPoint)center
{
	return [self initWithContainer:container center:center transform:CGAffineTransformIdentity];
}

- (UIView *)container { return _container; }
- (CGPoint)center { return _center; }
- (CGAffineTransform)transform { return _transform; }
- (id)copyWithZone:(NSZone *)zone { return self; }

@end

@implementation UITargetedPreview {
	UIView *_view;
	UIPreviewParameters *_parameters;
	UIPreviewTarget *_target;
}

- (instancetype)initWithView:(UIView *)view parameters:(UIPreviewParameters *)parameters
                      target:(UIPreviewTarget *)target
{
	if ((self = [super init])) {
		_view = view;
		_parameters = parameters;
		_target = target;
	}
	return self;
}

- (instancetype)initWithView:(UIView *)view parameters:(UIPreviewParameters *)parameters
{
	UIView *container = [view superview] ?: view;
	return [self initWithView:view parameters:parameters
	                   target:[[UIPreviewTarget alloc] initWithContainer:container center:[view center]]];
}

- (instancetype)initWithView:(UIView *)view
{
	return [self initWithView:view parameters:[[UIPreviewParameters alloc] init]];
}

- (UIView *)view { return _view; }
- (UIPreviewParameters *)parameters { return _parameters; }
- (UIPreviewTarget *)target { return _target; }
- (CGSize)size { return [_view bounds].size; }
- (id)copyWithZone:(NSZone *)zone { return self; }

- (UITargetedPreview *)retargetedPreviewWithTarget:(UIPreviewTarget *)target
{
	return [[UITargetedPreview alloc] initWithView:_view parameters:_parameters target:target];
}

@end

#pragma mark - No Mac input

@implementation UIPreviewInteraction {
	__weak UIView *_view;
}

@synthesize delegate = _delegate;

- (instancetype)initWithView:(UIView *)view
{
	if ((self = [super init]))
		_view = view;
	return self;
}

- (UIView *)view { return _view; }
- (CGPoint)locationInCoordinateSpace:(id)space { return CGPointZero; }
- (void)cancelInteraction {}

@end

@implementation UILargeContentViewerInteraction {
	__weak UIView *_view;
	__weak id<UILargeContentViewerInteractionDelegate> _delegate;
}

+ (BOOL)isEnabled { return NO; }

- (instancetype)initWithDelegate:(id<UILargeContentViewerInteractionDelegate>)delegate
{
	if ((self = [super init]))
		_delegate = delegate;
	return self;
}

- (id<UILargeContentViewerInteractionDelegate>)delegate { return _delegate; }
- (UIView *)view { return _view; }
- (void)willMoveToView:(UIView *)view {}
- (void)didMoveToView:(UIView *)view { _view = view; }

@end
