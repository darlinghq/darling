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

/* Value objects.  Darling draws the host pointer, so a style's effect and
 * accessories are kept but not rendered. */

@implementation UIPointerShape {
	UIBezierPath *_path;
	CGRect _rect;
	CGFloat _cornerRadius, _length;
	UIAxis _axis;
}

+ (instancetype)shapeWithPath:(UIBezierPath *)path
{
	UIPointerShape *shape = [[self alloc] init];
	shape->_path = [path copy];
	return shape;
}

+ (instancetype)shapeWithRoundedRect:(CGRect)rect
{
	return [self shapeWithRoundedRect:rect cornerRadius:0];
}

+ (instancetype)shapeWithRoundedRect:(CGRect)rect cornerRadius:(CGFloat)cornerRadius
{
	UIPointerShape *shape = [[self alloc] init];
	shape->_rect = rect;
	shape->_cornerRadius = cornerRadius;
	return shape;
}

+ (instancetype)beamWithPreferredLength:(CGFloat)length axis:(UIAxis)axis
{
	UIPointerShape *shape = [[self alloc] init];
	shape->_length = length;
	shape->_axis = axis;
	return shape;
}

- (id)copyWithZone:(NSZone *)zone { return self; }

@end

@implementation UIPointerEffect {
	UITargetedPreview *_preview;
}

+ (instancetype)effectWithPreview:(UITargetedPreview *)preview
{
	UIPointerEffect *effect = [[self alloc] init];
	effect->_preview = preview;
	return effect;
}

- (UITargetedPreview *)preview { return _preview; }
- (id)copyWithZone:(NSZone *)zone { return self; }

@end

@implementation UIPointerHighlightEffect
@end

@implementation UIPointerLiftEffect
@end

@implementation UIPointerHoverEffect
@end

@implementation UIPointerAccessory {
	UIPointerShape *_shape;
	UIPointerAccessoryPosition _position;
}

+ (instancetype)accessoryWithShape:(UIPointerShape *)shape position:(UIPointerAccessoryPosition)position
{
	UIPointerAccessory *accessory = [[self alloc] init];
	accessory->_shape = shape;
	accessory->_position = position;
	return accessory;
}

+ (instancetype)arrowAccessoryWithPosition:(UIPointerAccessoryPosition)position
{
	UIPointerAccessory *accessory = [self accessoryWithShape:[UIPointerShape shapeWithRoundedRect:CGRectZero]
	                                                position:position];
	accessory.orientationMatchesAngle = YES;
	return accessory;
}

- (UIPointerShape *)shape { return _shape; }
- (UIPointerAccessoryPosition)position { return _position; }
- (id)copyWithZone:(NSZone *)zone { return self; }

@end

static char effectKey, shapeKey, axesKey, accessoriesKey;

@implementation UIPointerStyle (UIKitEffects)

+ (instancetype)styleWithEffect:(UIPointerEffect *)effect shape:(UIPointerShape *)shape
{
	UIPointerStyle *style = [self systemPointerStyle];
	objc_setAssociatedObject(style, &effectKey, effect, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	objc_setAssociatedObject(style, &shapeKey, shape, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	return style;
}

+ (instancetype)styleWithShape:(UIPointerShape *)shape constrainedAxes:(UIAxis)axes
{
	UIPointerStyle *style = [self styleWithEffect:(UIPointerEffect * _Nonnull)nil shape:shape];
	objc_setAssociatedObject(style, &axesKey, @(axes), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	return style;
}

- (NSArray<UIPointerAccessory *> *)accessories
{
	return objc_getAssociatedObject(self, &accessoriesKey) ?: @[];
}

- (void)setAccessories:(NSArray<UIPointerAccessory *> *)accessories
{
	objc_setAssociatedObject(self, &accessoriesKey, accessories, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

@end

@implementation UIPointerLockState
/* The pointer is never locked: Darling has no pointer lock for UIKit scenes. */
- (BOOL)isLocked { return NO; }
@end
