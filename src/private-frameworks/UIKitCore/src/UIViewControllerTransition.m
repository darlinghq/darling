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
#import "UITransitionPrivate.h"
#import <objc/runtime.h>

@implementation UIZoomTransitionOptions

- (id)copyWithZone:(NSZone *)zone
{
	UIZoomTransitionOptions *copy = [[[self class] alloc] init];
	copy.dimmingColor = _dimmingColor;
	copy.dimmingVisualEffect = _dimmingVisualEffect;
	copy.alignmentRectProvider = _alignmentRectProvider;
	copy.interactiveDismissShouldBegin = _interactiveDismissShouldBegin;
	return copy;
}

@end

@implementation UIZoomTransitionInteractionContext {
@public
	CGPoint _location;
	CGVector _velocity;
	BOOL _willBegin;
}
- (CGPoint)location { return _location; }
- (CGVector)velocity { return _velocity; }
- (BOOL)willBegin { return _willBegin; }
@end

@implementation UIZoomTransitionAlignmentRectContext {
@public
	__strong UIView *_sourceView;
	__strong UIViewController *_zoomedViewController;
}
- (UIView *)sourceView { return _sourceView; }
- (UIViewController *)zoomedViewController { return _zoomedViewController; }
@end

@implementation UIZoomTransitionSourceViewProviderContext {
@public
	__strong UIViewController *_sourceViewController;
	__strong UIViewController *_zoomedViewController;
}
- (UIViewController *)sourceViewController { return _sourceViewController; }
- (UIViewController *)zoomedViewController { return _zoomedViewController; }
@end

@interface UIViewControllerTransition () {
@public
	UIModalTransitionStyle _style;
	BOOL _zoom;
	UIZoomTransitionOptions *_options;
	UIView *(^_viewProvider)(UIZoomTransitionSourceViewProviderContext *);
	UIBarButtonItem *(^_itemProvider)(UIZoomTransitionSourceViewProviderContext *);
}
@end

@implementation UIViewControllerTransition

static UIViewControllerTransition *transition(UIModalTransitionStyle style)
{
	UIViewControllerTransition *result = class_createInstance([UIViewControllerTransition class], 0);
	result->_style = style;
	return result;
}

+ (instancetype)coverVerticalTransition { return transition(UIModalTransitionStyleCoverVertical); }
+ (instancetype)flipHorizontalTransition { return transition(UIModalTransitionStyleFlipHorizontal); }
+ (instancetype)crossDissolveTransition { return transition(UIModalTransitionStyleCrossDissolve); }
+ (instancetype)partialCurlTransition { return transition(UIModalTransitionStylePartialCurl); }

+ (instancetype)zoomWithOptions:(UIZoomTransitionOptions *)options
             sourceViewProvider:(UIView *(^)(UIZoomTransitionSourceViewProviderContext *))provider
{
	UIViewControllerTransition *result = transition(UIModalTransitionStyleCrossDissolve);
	result->_zoom = YES;
	result->_options = [options copy];
	result->_viewProvider = [provider copy];
	return result;
}

+ (instancetype)zoomWithOptions:(UIZoomTransitionOptions *)options
    sourceBarButtonItemProvider:(UIBarButtonItem *(^)(UIZoomTransitionSourceViewProviderContext *))provider
{
	UIViewControllerTransition *result = transition(UIModalTransitionStyleCrossDissolve);
	result->_zoom = YES;
	result->_options = [options copy];
	result->_itemProvider = [provider copy];
	return result;
}

@end

static const char preferredTransitionKey;

@implementation UIViewController (UIViewControllerPreferredTransition)

- (UIViewControllerTransition *)preferredTransition { return objc_getAssociatedObject(self, &preferredTransitionKey); }

- (void)setPreferredTransition:(UIViewControllerTransition *)value
{
	objc_setAssociatedObject(self, &preferredTransitionKey, value, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@end

UIModalTransitionStyle _UIKitTransitionStyle(UIViewController *presented)
{
	UIViewControllerTransition *preferred = [presented preferredTransition];
	return preferred != nil ? preferred->_style : [presented modalTransitionStyle];
}

UIZoomTransitionOptions *_UIKitZoomOptions(UIViewController *presented)
{
	UIViewControllerTransition *preferred = [presented preferredTransition];
	return preferred != nil && preferred->_zoom ? preferred->_options : nil;
}

BOOL _UIKitZoomFrame(UIViewController *presented, UIViewController *source, UIView *container, CGRect frame,
                     CGRect *result)
{
	UIViewControllerTransition *preferred = [presented preferredTransition];
	if (preferred == nil || !preferred->_zoom)
		return NO;
	UIZoomTransitionSourceViewProviderContext *context =
	    class_createInstance([UIZoomTransitionSourceViewProviderContext class], 0);
	context->_sourceViewController = source;
	context->_zoomedViewController = presented;
	UIView *view = preferred->_viewProvider != nil ? preferred->_viewProvider(context)
	               : [preferred->_itemProvider != nil ? preferred->_itemProvider(context) : nil _view];
	if (view == nil || [view window] == nil)
		return NO;
	CGRect from = [view convertRect:[view bounds] toView:container];
	CGRect align = (CGRect){CGPointZero, frame.size};
	CGRect (^provider)(UIZoomTransitionAlignmentRectContext *) = preferred->_options.alignmentRectProvider;
	if (provider != nil) {
		UIZoomTransitionAlignmentRectContext *alignment =
		    class_createInstance([UIZoomTransitionAlignmentRectContext class], 0);
		alignment->_sourceView = view;
		alignment->_zoomedViewController = presented;
		CGRect given = provider(alignment);
		if (!CGRectIsEmpty(given))
			align = given;
	}
	if (align.size.width <= 0 || align.size.height <= 0)
		return NO;
	/* The alignment rectangle of the view starts on the source view. */
	CGFloat x = from.size.width / align.size.width, y = from.size.height / align.size.height;
	*result = CGRectMake(from.origin.x - align.origin.x * x, from.origin.y - align.origin.y * y,
	                     frame.size.width * x, frame.size.height * y);
	return YES;
}
