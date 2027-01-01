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


#import <UIKit/UIKit.h>
#import <objc/runtime.h>

@implementation UIScrollEdgeEffectStyle

#define STYLE(name) \
	+ (UIScrollEdgeEffectStyle *)name \
	{ \
		static UIScrollEdgeEffectStyle *style; \
		static dispatch_once_t once; \
		dispatch_once(&once, ^{ style = [[UIScrollEdgeEffectStyle alloc] init]; }); \
		return style; \
	}

STYLE(automaticStyle)
STYLE(softStyle)
STYLE(hardStyle)

@end

@implementation UIScrollEdgeEffect {
	UIColor *_color;
}

- (UIColor *)_color { return _color; }
- (void)_setColor:(UIColor *)color { _color = color; }

- (instancetype)init
{
	if ((self = [super init]))
		_style = UIScrollEdgeEffectStyle.automaticStyle;
	return self;
}

@end

@implementation UIScrollEdgeElementContainerInteraction {
	__weak UIView *_view;
}

- (UIView *)view { return _view; }
- (void)willMoveToView:(UIView *)view {}
- (void)didMoveToView:(UIView *)view { _view = view; }

@end

@implementation UIHoverHighlightEffect
+ (instancetype)effect { return [[self alloc] init]; }
- (id)copyWithZone:(NSZone *)zone { return self; }
- (BOOL)isEqual:(id)object { return [object isMemberOfClass:[self class]]; }
- (NSUInteger)hash { return [[self class] hash]; }
@end

@implementation UIHoverLiftEffect
+ (instancetype)effect { return [[self alloc] init]; }
- (id)copyWithZone:(NSZone *)zone { return self; }
- (BOOL)isEqual:(id)object { return [object isMemberOfClass:[self class]]; }
- (NSUInteger)hash { return [[self class] hash]; }
@end

@implementation UIHoverAutomaticEffect
+ (instancetype)effect { return [[self alloc] init]; }
- (id)copyWithZone:(NSZone *)zone { return self; }
- (BOOL)isEqual:(id)object { return [object isMemberOfClass:[self class]]; }
- (NSUInteger)hash { return [[self class] hash]; }
@end

@implementation UIHoverStyle

+ (instancetype)styleWithEffect:(id<UIHoverEffect>)effect shape:(UIShape *)shape
{
	UIHoverStyle *style = [[self alloc] init];
	style.effect = effect;
	style.shape = shape;
	return style;
}

+ (instancetype)styleWithShape:(UIShape *)shape
{
	return [self styleWithEffect:[UIHoverAutomaticEffect effect] shape:shape];
}

- (void)setEffect:(id<UIHoverEffect>)effect
{
	_effect = effect;
	_darlingEffect = nil;
}

+ (instancetype)automaticStyle
{
	return [self styleWithShape:nil];
}

- (instancetype)init
{
	if ((self = [super init])) {
		_effect = [UIHoverAutomaticEffect effect];
		_enabled = YES;
	}
	return self;
}

- (id)copyWithZone:(NSZone *)zone
{
	UIHoverStyle *copy = [[self class] styleWithEffect:_effect shape:_shape];
	copy.darlingEffect = _darlingEffect;
	copy.enabled = _enabled;
	return copy;
}

- (BOOL)isEqual:(id)object
{
	if (![object isKindOfClass:[UIHoverStyle class]])
		return NO;
	UIHoverStyle *other = object;
	return _enabled == other->_enabled && [_effect isEqual:other->_effect] && (_shape == other->_shape || [_shape isEqual:other->_shape]);
}
- (NSUInteger)hash { return [_effect hash] ^ [_shape hash]; }

@end

static char toolTipKey, animationKey, screenshotKey;

@implementation UIControl (UIKitToolTip)

- (UIToolTipInteraction *)toolTipInteraction
{
	return objc_getAssociatedObject(self, &toolTipKey);
}

- (NSString *)toolTip
{
	return self.toolTipInteraction.defaultToolTip;
}

- (void)setToolTip:(NSString *)toolTip
{
	UIToolTipInteraction *interaction = self.toolTipInteraction;
	if (toolTip == nil) {
		if (interaction != nil)
			[self removeInteraction:interaction];
		objc_setAssociatedObject(self, &toolTipKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
		return;
	}
	if (interaction == nil) {
		interaction = [[UIToolTipInteraction alloc] initWithDefaultToolTip:toolTip];
		objc_setAssociatedObject(self, &toolTipKey, interaction, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
		[self addInteraction:interaction];
	} else {
		interaction.defaultToolTip = toolTip;
	}
}

@end

/* The frames of a running or configured image view animation. */
@interface _UIImageViewAnimation : NSObject {
@public
	NSArray<UIImage *> *images, *highlightedImages;
	NSTimeInterval duration;
	NSInteger repeatCount;
	NSTimer *timer;
	UIImage *restore;
	NSUInteger frame;
}
@end

@implementation _UIImageViewAnimation
@end

@implementation UIImageView (UIKitAnimation)

- (_UIImageViewAnimation *)_animation
{
	_UIImageViewAnimation *animation = objc_getAssociatedObject(self, &animationKey);
	if (animation == nil) {
		animation = [[_UIImageViewAnimation alloc] init];
		objc_setAssociatedObject(self, &animationKey, animation, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return animation;
}

- (instancetype)initWithImage:(UIImage *)image highlightedImage:(UIImage *)highlightedImage
{
	if ((self = [self initWithImage:image]))
		self.highlightedImage = highlightedImage;
	return self;
}

- (NSArray<UIImage *> *)animationImages { return [self _animation]->images; }
- (void)setAnimationImages:(NSArray<UIImage *> *)images { [self _animation]->images = [images copy]; }
- (NSArray<UIImage *> *)highlightedAnimationImages { return [self _animation]->highlightedImages; }
- (void)setHighlightedAnimationImages:(NSArray<UIImage *> *)images { [self _animation]->highlightedImages = [images copy]; }
- (NSTimeInterval)animationDuration { return [self _animation]->duration; }
- (void)setAnimationDuration:(NSTimeInterval)duration { [self _animation]->duration = duration; }
- (NSInteger)animationRepeatCount { return [self _animation]->repeatCount; }
- (void)setAnimationRepeatCount:(NSInteger)count { [self _animation]->repeatCount = count; }
- (BOOL)isAnimating { return [self _animation]->timer != nil; }

/* Documented: one pass takes animationDuration, by default a thirtieth of a
 * second per image, and a repeat count of 0 means forever. */
- (void)startAnimating
{
	_UIImageViewAnimation *animation = [self _animation];
	NSArray<UIImage *> *images = self.highlighted && animation->highlightedImages.count
	    ? animation->highlightedImages : animation->images;
	if (animation->timer != nil || images.count == 0)
		return;
	NSTimeInterval step = animation->duration > 0 ? animation->duration / images.count : 1.0 / 30;
	NSUInteger total = animation->repeatCount > 0 ? animation->repeatCount * images.count : NSUIntegerMax;
	animation->restore = self.image;
	animation->frame = 0;
	self.image = images[0];
	__weak UIImageView *weakSelf = self;
	animation->timer = [NSTimer scheduledTimerWithTimeInterval:step repeats:YES block:^(NSTimer *timer) {
		UIImageView *view = weakSelf;
		if (view == nil) {
			[timer invalidate];
			return;
		}
		NSUInteger frame = ++[view _animation]->frame;
		if (frame >= total)
			[view stopAnimating];
		else
			view.image = images[frame % images.count];
	}];
}

- (void)stopAnimating
{
	_UIImageViewAnimation *animation = [self _animation];
	if (animation->timer == nil)
		return;
	[animation->timer invalidate];
	animation->timer = nil;
	self.image = animation->restore;
	animation->restore = nil;
}

@end

@implementation UIWindowScene (UIKitScreenshots)

- (UIScreenshotService *)screenshotService
{
	UIScreenshotService *service = objc_getAssociatedObject(self, &screenshotKey);
	if (service == nil) {
		service = [[UIScreenshotService alloc] init];
		objc_setAssociatedObject(self, &screenshotKey, service, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return service;
}

@end
