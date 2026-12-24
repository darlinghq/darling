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
/* UIAccessibilityElement, custom actions and rotors, location descriptors and
 * UIView's accessibility properties. */
#import "UIAccessibilityPrivate.h"
#import <objc/message.h>

@implementation UIAccessibilityElement {
	__weak id _container;
	CGRect _containerSpaceFrame;
	BOOL _hasContainerSpaceFrame;
}

@dynamic isAccessibilityElement, accessibilityLabel, accessibilityHint, accessibilityValue,
         accessibilityFrame, accessibilityTraits, accessibilityIdentifier;

- (instancetype)initWithAccessibilityContainer:(id)container
{
	if ((self = [super init]))
		_container = container;
	return self;
}

- (id)accessibilityContainer { return _container; }
- (void)setAccessibilityContainer:(id)container { _container = container; }
- (BOOL)_uiAXDefaultIsElement { return YES; }

- (UIResponder *)nextResponder
{
	id container = _container;
	return [container isKindOfClass:[UIResponder class]] ? container : nil;
}

- (CGRect)accessibilityFrameInContainerSpace { return _containerSpaceFrame; }

- (void)setAccessibilityFrameInContainerSpace:(CGRect)frame
{
	_containerSpaceFrame = frame;
	_hasContainerSpaceFrame = YES;
	[self _uiAXStoreValue:nil forKey:@"frame"];
}

/* A frame given in the container's space follows the container, which has no
 * screen position until it is in a window. */
- (CGRect)_uiAXDefaultFrame
{
	id container = _container;
	if (!_hasContainerSpaceFrame)
		return CGRectZero;
	if ([container isKindOfClass:[UIView class]])
		return [container window] != nil ? UIAccessibilityConvertFrameToScreenCoordinates(_containerSpaceFrame, container)
		                                 : CGRectZero;
	CGRect outer = [container accessibilityFrame];
	if (CGRectIsEmpty(outer))
		return CGRectZero;
	return CGRectOffset(_containerSpaceFrame, outer.origin.x, outer.origin.y);
}

@end

@implementation UIAccessibilityCustomAction {
	NSAttributedString *_attributedName;
}

- (instancetype)initWithAttributedName:(NSAttributedString *)attributedName image:(UIImage *)image
                                target:(id)target selector:(SEL)selector
{
	if ((self = [super init])) {
		_attributedName = [attributedName copy];
		_image = image;
		_target = target;
		_selector = selector;
	}
	return self;
}

- (instancetype)initWithAttributedName:(NSAttributedString *)attributedName image:(UIImage *)image
                         actionHandler:(UIAccessibilityCustomActionHandler)handler
{
	if ((self = [super init])) {
		_attributedName = [attributedName copy];
		_image = image;
		_actionHandler = [handler copy];
	}
	return self;
}

#define PLAIN(string) [[NSAttributedString alloc] initWithString:string]

- (instancetype)initWithName:(NSString *)name target:(id)target selector:(SEL)selector
{
	return [self initWithAttributedName:PLAIN(name) image:nil target:target selector:selector];
}

- (instancetype)initWithAttributedName:(NSAttributedString *)name target:(id)target selector:(SEL)selector
{
	return [self initWithAttributedName:name image:nil target:target selector:selector];
}

- (instancetype)initWithName:(NSString *)name image:(UIImage *)image target:(id)target selector:(SEL)selector
{
	return [self initWithAttributedName:PLAIN(name) image:image target:target selector:selector];
}

- (instancetype)initWithName:(NSString *)name actionHandler:(UIAccessibilityCustomActionHandler)handler
{
	return [self initWithAttributedName:PLAIN(name) image:nil actionHandler:handler];
}

- (instancetype)initWithAttributedName:(NSAttributedString *)name actionHandler:(UIAccessibilityCustomActionHandler)handler
{
	return [self initWithAttributedName:name image:nil actionHandler:handler];
}

- (instancetype)initWithName:(NSString *)name image:(UIImage *)image actionHandler:(UIAccessibilityCustomActionHandler)handler
{
	return [self initWithAttributedName:PLAIN(name) image:image actionHandler:handler];
}

- (NSString *)name { return [_attributedName string]; }
- (void)setName:(NSString *)name { _attributedName = PLAIN(name); }
- (NSAttributedString *)attributedName { return _attributedName; }
- (void)setAttributedName:(NSAttributedString *)name { _attributedName = [name copy]; }

/* The target's method takes the action or nothing and may return whether it
 * did anything. */
- (BOOL)_perform
{
	if (_actionHandler != nil)
		return _actionHandler(self);
	id target = _target;
	NSMethodSignature *signature = [target methodSignatureForSelector:_selector];
	if (signature == nil)
		return NO;
	NSInvocation *invocation = [NSInvocation invocationWithMethodSignature:signature];
	[invocation setSelector:_selector];
	if ([signature numberOfArguments] > 2) {
		__unsafe_unretained UIAccessibilityCustomAction *action = self;
		[invocation setArgument:&action atIndex:2];
	}
	[invocation invokeWithTarget:target];
	const char *type = [signature methodReturnType];
	if (type[0] != @encode(BOOL)[0])
		return YES;
	BOOL result = NO;
	[invocation getReturnValue:&result];
	return result;
}

@end

@implementation UIAccessibilityCustomRotorSearchPredicate
@end

@implementation UIAccessibilityCustomRotor {
	NSAttributedString *_attributedName;
}

- (instancetype)initWithAttributedName:(NSAttributedString *)name itemSearchBlock:(UIAccessibilityCustomRotorSearch)block
{
	if ((self = [super init])) {
		_attributedName = [name copy];
		_itemSearchBlock = [block copy];
	}
	return self;
}

- (instancetype)initWithName:(NSString *)name itemSearchBlock:(UIAccessibilityCustomRotorSearch)block
{
	return [self initWithAttributedName:PLAIN(name) itemSearchBlock:block];
}

/* A system rotor's name is the assistive technology's; it has none here. */
- (instancetype)initWithSystemType:(UIAccessibilityCustomSystemRotorType)type itemSearchBlock:(UIAccessibilityCustomRotorSearch)block
{
	if ((self = [self initWithName:@"" itemSearchBlock:block]))
		_systemRotorType = type;
	return self;
}

- (NSString *)name { return [_attributedName string]; }
- (void)setName:(NSString *)name { _attributedName = PLAIN(name); }
- (NSAttributedString *)attributedName { return _attributedName; }
- (void)setAttributedName:(NSAttributedString *)name { _attributedName = [name copy]; }

@end

@implementation UIAccessibilityCustomRotorItemResult

- (instancetype)initWithTargetElement:(id<NSObject>)element targetRange:(UITextRange *)range
{
	if ((self = [super init])) {
		_targetElement = element;
		_targetRange = range;
	}
	return self;
}

@end

@implementation NSObject (UIAccessibilityCustomRotor)

- (NSArray<UIAccessibilityCustomRotor *> *)accessibilityCustomRotors
{
	AXCustomRotorsReturnBlock b = [self accessibilityCustomRotorsBlock];
	return b != nil ? b() : [self _uiAXStoredValueForKey:@"rotors"];
}

- (void)setAccessibilityCustomRotors:(NSArray<UIAccessibilityCustomRotor *> *)rotors
{
	[self _uiAXStoreValue:rotors forKey:@"rotors"];
}

- (AXCustomRotorsReturnBlock)accessibilityCustomRotorsBlock
{
	return [self _uiAXStoredValueForKey:@"rotorsBlock"];
}

- (void)setAccessibilityCustomRotorsBlock:(AXCustomRotorsReturnBlock)block
{
	[self _uiAXStoreValue:[block copy] forKey:@"rotorsBlock"];
}

@end

@implementation UIAccessibilityLocationDescriptor

- (instancetype)initWithAttributedName:(NSAttributedString *)name point:(CGPoint)point inView:(UIView *)view
{
	if ((self = [super init])) {
		_attributedName = [name copy];
		_point = point;
		_view = view;
	}
	return self;
}

- (instancetype)initWithName:(NSString *)name point:(CGPoint)point inView:(UIView *)view
{
	return [self initWithAttributedName:PLAIN(name) point:point inView:view];
}

/* Without a point, the middle of the view. */
- (instancetype)initWithName:(NSString *)name view:(UIView *)view
{
	CGRect bounds = [view bounds];
	return [self initWithName:name point:CGPointMake(CGRectGetMidX(bounds), CGRectGetMidY(bounds)) inView:view];
}

- (NSString *)name { return [_attributedName string]; }

@end

@implementation UIView (UIAccessibility)

@dynamic accessibilityIdentifier;

- (CGRect)_uiAXDefaultFrame
{
	return [self window] != nil ? UIAccessibilityConvertFrameToScreenCoordinates([self bounds], self) : CGRectZero;
}

@end

@implementation UIView (UIAccessibilityInvertColors)

- (BOOL)accessibilityIgnoresInvertColors
{
	return [[self _uiAXStoredValueForKey:@"ignoresInvert"] boolValue];
}

- (void)setAccessibilityIgnoresInvertColors:(BOOL)value
{
	[self _uiAXStoreValue:@(value) forKey:@"ignoresInvert"];
}

@end

@implementation UIImage (UIAccessibility)
@dynamic accessibilityIdentifier;
@end

@implementation UIAlertAction (UIAccessibility)
@dynamic accessibilityIdentifier;
@end

@implementation UIColor (UIAccessibility)

/* A coarse English name from hue, saturation and brightness. */
- (NSString *)accessibilityName
{
	CGFloat red = 0, green = 0, blue = 0, alpha = 0;
	if (![self getRed:&red green:&green blue:&blue alpha:&alpha])
		return @"color";
	if (alpha == 0)
		return @"clear";
	CGFloat high = MAX(red, MAX(green, blue)), low = MIN(red, MIN(green, blue));
	CGFloat delta = high - low;
	if (high < 0.15)
		return @"black";
	if (delta < 0.1 * high)
		return high > 0.9 ? @"white" : @"gray";
	CGFloat hue = high == red ? (green - blue) / delta : high == green ? 2 + (blue - red) / delta : 4 + (red - green) / delta;
	hue = fmod(hue * 60 + 360, 360);
	if (hue < 15 || hue >= 345)
		return @"red";
	if (hue < 45)
		return high < 0.6 ? @"brown" : @"orange";
	if (hue < 70)
		return @"yellow";
	if (hue < 170)
		return @"green";
	if (hue < 200)
		return @"cyan";
	if (hue < 260)
		return @"blue";
	if (hue < 300)
		return @"purple";
	return @"pink";
}

@end
