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
/* Shapes, corner configurations, shadow properties and hover styles.
 * Continuous corner curves are drawn as circular arcs. */
#import "UIKitPrivate.h"
#import <UIKit/UIShapes.h>
#import <QuartzCore/QuartzCore.h>
#import <objc/runtime.h>

typedef NS_ENUM(NSInteger, DarlingShapeKind) {
	DarlingShapeRect,
	DarlingShapeFixedRect,
	DarlingShapeCapsule,
	DarlingShapeCircle,
	DarlingShapePath,
	DarlingShapeProvider,
};

@interface UIShape () {
	@public
	DarlingShapeKind _kind;
	CGFloat _radius;
	UICornerCurve _curve;
	UIRectCorner _corners;
	CGRect _rect;
	UIBezierPath *_path;
	id<UIShapeProvider> _provider;
	UIEdgeInsets _insets;
}
- (instancetype)_initShape;
@end

@interface UIResolvedShape () {
	@public
	UIShape *_shape;
	CGRect _bounding;
	UIBezierPath *_path;
}
- (instancetype)_initShape;
@end

@interface UIShapeResolutionContext () {
	@public
	UIResolvedShape *_content;
}
- (instancetype)_initWithContent:(UIResolvedShape *)content;
@end

static UIBezierPath *roundedPath(CGRect rect, UIRectCorner corners, CGFloat radius)
{
	radius = MAX(0, MIN(radius, MIN(rect.size.width, rect.size.height) / 2));
	return [UIBezierPath bezierPathWithRoundedRect:rect byRoundingCorners:corners cornerRadii:CGSizeMake(radius, radius)];
}

static CGRect applyInsets(CGRect rect, UIEdgeInsets insets)
{
	return UIEdgeInsetsInsetRect(rect, insets);
}

@implementation UIShape

static UIShape *makeShape(DarlingShapeKind kind)
{
	UIShape *shape = [[UIShape alloc] _initShape];
	shape->_kind = kind;
	shape->_corners = UIRectCornerAllCorners;
	return shape;
}

- (instancetype)_initShape
{
	return [super init];
}

- (id)copyWithZone:(NSZone *)zone { return self; }

- (BOOL)isEqual:(id)object
{
	if (![object isKindOfClass:[UIShape class]])
		return NO;
	UIShape *other = object;
	return _kind == other->_kind && _radius == other->_radius && _curve == other->_curve && _corners == other->_corners
	    && CGRectEqualToRect(_rect, other->_rect) && UIEdgeInsetsEqualToEdgeInsets(_insets, other->_insets)
	    && (_path == other->_path || CGPathEqualToPath([_path CGPath], [other->_path CGPath]))
	    && (_provider == other->_provider || [_provider isEqual:other->_provider]);
}
- (NSUInteger)hash { return _kind ^ (NSUInteger)_radius << 3 ^ (NSUInteger)_insets.top << 16; }

- (NSString *)description
{
	NSString *name;
	switch (_kind) {
	case DarlingShapeCapsule: name = @"UIShape.capsule"; break;
	case DarlingShapeCircle: name = @"UIShape.circle"; break;
	case DarlingShapePath: name = [NSString stringWithFormat:@"UIShape.path(%@)", _path]; break;
	case DarlingShapeProvider: name = [NSString stringWithFormat:@"UIShape.provider(%@)", _provider]; break;
	default:
		name = _kind == DarlingShapeRect && _radius == 0 ? @"UIShape.rect"
			: [NSString stringWithFormat:@"UIShape.%@(cornerRadius: %g)", _kind == DarlingShapeRect ? @"rect" : @"fixedRect", _radius];
	}
	return UIEdgeInsetsEqualToEdgeInsets(_insets, UIEdgeInsetsZero) ? name
		: [NSString stringWithFormat:@"UIShape.inset(%@, %@)", NSStringFromUIEdgeInsets(_insets), name];
}

+ (UIShape *)rectShape { return makeShape(DarlingShapeRect); }
+ (UIShape *)capsuleShape { return makeShape(DarlingShapeCapsule); }
+ (UIShape *)circleShape { return makeShape(DarlingShapeCircle); }

+ (instancetype)rectShapeWithCornerRadius:(CGFloat)radius
{
	return (id)[self rectShapeWithCornerRadius:radius cornerCurve:UICornerCurveAutomatic maskedCorners:UIRectCornerAllCorners];
}
+ (instancetype)rectShapeWithCornerRadius:(CGFloat)radius cornerCurve:(UICornerCurve)curve
{
	return (id)[self rectShapeWithCornerRadius:radius cornerCurve:curve maskedCorners:UIRectCornerAllCorners];
}
+ (instancetype)rectShapeWithCornerRadius:(CGFloat)radius cornerCurve:(UICornerCurve)curve maskedCorners:(UIRectCorner)corners
{
	UIShape *shape = makeShape(DarlingShapeRect);
	shape->_radius = radius;
	shape->_curve = curve;
	shape->_corners = corners;
	return (id)shape;
}
+ (instancetype)fixedRectShapeWithRect:(CGRect)rect
{
	return (id)[self fixedRectShapeWithRect:rect cornerRadius:0];
}
+ (instancetype)fixedRectShapeWithRect:(CGRect)rect cornerRadius:(CGFloat)radius
{
	return (id)[self fixedRectShapeWithRect:rect cornerRadius:radius cornerCurve:UICornerCurveAutomatic maskedCorners:UIRectCornerAllCorners];
}
+ (instancetype)fixedRectShapeWithRect:(CGRect)rect cornerRadius:(CGFloat)radius cornerCurve:(UICornerCurve)curve maskedCorners:(UIRectCorner)corners
{
	UIShape *shape = makeShape(DarlingShapeFixedRect);
	shape->_rect = rect;
	shape->_radius = radius;
	shape->_curve = curve;
	shape->_corners = corners;
	return (id)shape;
}
+ (instancetype)shapeWithBezierPath:(UIBezierPath *)path
{
	UIShape *shape = makeShape(DarlingShapePath);
	shape->_path = [path copy];
	return (id)shape;
}
+ (instancetype)shapeWithProvider:(id<UIShapeProvider>)provider
{
	UIShape *shape = makeShape(DarlingShapeProvider);
	shape->_provider = provider;
	return (id)shape;
}

- (UIShape *)shapeByApplyingInsets:(UIEdgeInsets)insets
{
	UIShape *shape = makeShape(_kind);
	shape->_radius = _radius;
	shape->_curve = _curve;
	shape->_corners = _corners;
	shape->_rect = _rect;
	shape->_path = _path;
	shape->_provider = _provider;
	shape->_insets = UIEdgeInsetsMake(_insets.top + insets.top, _insets.left + insets.left,
	                                  _insets.bottom + insets.bottom, _insets.right + insets.right);
	return shape;
}

- (UIShape *)shapeByApplyingInset:(CGFloat)inset
{
	return [self shapeByApplyingInsets:UIEdgeInsetsMake(inset, inset, inset, inset)];
}

- (UIResolvedShape *)resolvedShapeInContext:(UIShapeResolutionContext *)context
{
	CGRect base = [[context contentShape] boundingRect];
	CGRect rect;
	UIBezierPath *path;
	if (_kind == DarlingShapeProvider) {
		UIResolvedShape *inner = [_provider resolvedShapeInContext:context];
		rect = applyInsets([inner boundingRect], _insets);
		path = UIEdgeInsetsEqualToEdgeInsets(_insets, UIEdgeInsetsZero) ? [inner path] : [UIBezierPath bezierPathWithRect:rect];
	} else if (_kind == DarlingShapePath) {
		rect = applyInsets([_path bounds], _insets);
		path = _path;
		if (!UIEdgeInsetsEqualToEdgeInsets(_insets, UIEdgeInsetsZero) && !CGRectIsEmpty([_path bounds])) {
			CGRect from = [_path bounds];
			path = [_path copy];
			CGAffineTransform t = CGAffineTransformMakeTranslation(rect.origin.x, rect.origin.y);
			t = CGAffineTransformScale(t, rect.size.width / from.size.width, rect.size.height / from.size.height);
			t = CGAffineTransformTranslate(t, -from.origin.x, -from.origin.y);
			[path applyTransform:t];
		}
	} else {
		rect = applyInsets(_kind == DarlingShapeFixedRect ? _rect : base, _insets);
		if (_kind == DarlingShapeCircle) {
			CGFloat side = MIN(rect.size.width, rect.size.height);
			rect = CGRectMake(CGRectGetMidX(rect) - side / 2, CGRectGetMidY(rect) - side / 2, side, side);
			path = [UIBezierPath bezierPathWithOvalInRect:rect];
		} else if (_kind == DarlingShapeCapsule) {
			path = roundedPath(rect, UIRectCornerAllCorners, MIN(rect.size.width, rect.size.height) / 2);
		} else {
			path = roundedPath(rect, _corners, _radius);
		}
	}
	UIResolvedShape *resolved = [[UIResolvedShape alloc] _initShape];
	resolved->_shape = self;
	resolved->_bounding = rect;
	resolved->_path = path;
	return resolved;
}

@end

@implementation UIResolvedShape
- (instancetype)_initShape { return [super init]; }
- (id)copyWithZone:(NSZone *)zone { return self; }
- (BOOL)isEqual:(id)object
{
	return [object isKindOfClass:[UIResolvedShape class]] && [_shape isEqual:((UIResolvedShape *)object)->_shape]
	    && CGRectEqualToRect(_bounding, ((UIResolvedShape *)object)->_bounding);
}
- (NSUInteger)hash { return [_shape hash]; }
- (NSString *)description { return [NSString stringWithFormat:@"%@ in %@", _shape, NSStringFromCGRect(_bounding)]; }
- (UIShape *)shape { return _shape; }
- (CGRect)boundingRect { return _bounding; }
- (UIBezierPath *)path { return _path; }

- (UIResolvedShape *)shapeByApplyingInsets:(UIEdgeInsets)insets
{
	UIShape *shape = [_shape shapeByApplyingInsets:insets];
	UIResolvedShape *content = [[UIResolvedShape alloc] _initShape];
	/* A provider was asked already.  Its answer can come from here, so asking again could recurse without end. */
	if (_shape->_kind == DarlingShapeProvider) {
		content->_shape = shape;
		content->_bounding = applyInsets(_bounding, insets);
		content->_path = UIEdgeInsetsEqualToEdgeInsets(insets, UIEdgeInsetsZero) ? _path : [UIBezierPath bezierPathWithRect:content->_bounding];
		return content;
	}
	content->_shape = _shape;
	content->_bounding = applyInsets(_bounding, UIEdgeInsetsMake(-shape->_insets.top + insets.top, -shape->_insets.left + insets.left,
	                                                              -shape->_insets.bottom + insets.bottom, -shape->_insets.right + insets.right));
	content->_path = roundedPath(content->_bounding, shape->_corners, shape->_radius);
	UIShapeResolutionContext *context = [[UIShapeResolutionContext alloc] _initWithContent:content];
	return [shape resolvedShapeInContext:context];
}

- (UIResolvedShape *)shapeByApplyingInset:(CGFloat)inset
{
	return [self shapeByApplyingInsets:UIEdgeInsetsMake(inset, inset, inset, inset)];
}
@end

@implementation UIShapeResolutionContext
+ (instancetype)darlingContextWithContentShape:(UIResolvedShape *)shape { return [[self alloc] _initWithContent:shape]; }
- (instancetype)_initWithContent:(UIResolvedShape *)content
{
	if ((self = [super init]))
		_content = content;
	return self;
}
- (UIResolvedShape *)contentShape { return _content; }
@end

#pragma mark - Corners

@interface UICornerRadius () {
	@public
	BOOL _concentric;
	CGFloat _value;
}
@end

@implementation UICornerRadius
- (instancetype)_initWithValue:(CGFloat)value concentric:(BOOL)concentric
{
	if ((self = [super init])) {
		_value = value;
		_concentric = concentric;
	}
	return self;
}
- (id)copyWithZone:(NSZone *)zone { return self; }
+ (instancetype)fixedRadius:(CGFloat)radius { return [[self alloc] _initWithValue:radius concentric:NO]; }
+ (instancetype)containerConcentricRadius { return [[self alloc] _initWithValue:0 concentric:YES]; }
+ (instancetype)containerConcentricRadiusWithMinimum:(CGFloat)minimum { return [[self alloc] _initWithValue:minimum concentric:YES]; }
- (BOOL)isEqual:(id)object
{
	return [object isKindOfClass:[UICornerRadius class]] && ((UICornerRadius *)object)->_value == _value
	    && ((UICornerRadius *)object)->_concentric == _concentric;
}
- (NSUInteger)hash { return (NSUInteger)_value ^ _concentric; }
@end

@interface UICornerConfiguration () {
	@public
	/* Top left, top right, bottom left, bottom right. */
	UICornerRadius *_radii[4];
	BOOL _capsule;
	CGFloat _maximum;
}
@end

@implementation UICornerConfiguration

- (instancetype)_initWithTopLeft:(UICornerRadius *)a topRight:(UICornerRadius *)b bottomLeft:(UICornerRadius *)c bottomRight:(UICornerRadius *)d
{
	if ((self = [super init])) {
		_radii[0] = a;
		_radii[1] = b;
		_radii[2] = c;
		_radii[3] = d;
		_maximum = CGFLOAT_MAX;
	}
	return self;
}

- (id)copyWithZone:(NSZone *)zone { return self; }

static UICornerConfiguration *corners(UICornerRadius *a, UICornerRadius *b, UICornerRadius *c, UICornerRadius *d)
{
	return [[UICornerConfiguration alloc] _initWithTopLeft:a topRight:b bottomLeft:c bottomRight:d];
}

+ (instancetype)configurationWithRadius:(UICornerRadius *)r { return (id)corners(r, r, r, r); }
+ (instancetype)configurationWithUniformRadius:(UICornerRadius *)r { return (id)corners(r, r, r, r); }
+ (instancetype)configurationWithTopLeftRadius:(UICornerRadius *)a topRightRadius:(UICornerRadius *)b
                              bottomLeftRadius:(UICornerRadius *)c bottomRightRadius:(UICornerRadius *)d
{
	return (id)corners(a, b, c, d);
}
+ (instancetype)capsuleConfiguration { return [self capsuleConfigurationWithMaximumRadius:CGFLOAT_MAX]; }
+ (instancetype)capsuleConfigurationWithMaximumRadius:(CGFloat)maximum
{
	UICornerConfiguration *configuration = corners(nil, nil, nil, nil);
	configuration->_capsule = YES;
	configuration->_maximum = maximum;
	return (id)configuration;
}
+ (instancetype)configurationWithUniformTopRadius:(UICornerRadius *)top uniformBottomRadius:(UICornerRadius *)bottom
{
	return (id)corners(top, top, bottom, bottom);
}
+ (instancetype)configurationWithUniformLeftRadius:(UICornerRadius *)left uniformRightRadius:(UICornerRadius *)right
{
	return (id)corners(left, right, left, right);
}
+ (instancetype)configurationWithUniformTopRadius:(UICornerRadius *)top bottomLeftRadius:(UICornerRadius *)bl bottomRightRadius:(UICornerRadius *)br
{
	return (id)corners(top, top, bl, br);
}
+ (instancetype)configurationWithUniformBottomRadius:(UICornerRadius *)bottom topLeftRadius:(UICornerRadius *)tl topRightRadius:(UICornerRadius *)tr
{
	return (id)corners(tl, tr, bottom, bottom);
}
+ (instancetype)configurationWithUniformLeftRadius:(UICornerRadius *)left topRightRadius:(UICornerRadius *)tr bottomRightRadius:(UICornerRadius *)br
{
	return (id)corners(left, tr, left, br);
}
+ (instancetype)configurationWithUniformRightRadius:(UICornerRadius *)right topLeftRadius:(UICornerRadius *)tl bottomLeftRadius:(UICornerRadius *)bl
{
	return (id)corners(tl, right, bl, right);
}

@end

static const char cornerKey, hoverKey;

static int cornerIndex(UIRectCorner corner)
{
	if (corner == UIRectCornerTopRight) return 1;
	if (corner == UIRectCornerBottomLeft) return 2;
	if (corner == UIRectCornerBottomRight) return 3;
	return 0;
}

@implementation UIView (UICornerConfiguration)

- (UICornerConfiguration *)cornerConfiguration
{
	UICornerConfiguration *configuration = objc_getAssociatedObject(self, &cornerKey);
	return configuration ?: [UICornerConfiguration configurationWithRadius:[UICornerRadius fixedRadius:[[self layer] cornerRadius]]];
}

/* A concentric corner follows the container's corner, less the distance to
 * the container's edge. */
- (CGFloat)effectiveRadiusForCorner:(UIRectCorner)corner
{
	UICornerConfiguration *configuration = objc_getAssociatedObject(self, &cornerKey);
	CGSize size = [self bounds].size;
	CGFloat half = MIN(size.width, size.height) / 2;
	if (configuration == nil)
		return [[self layer] cornerRadius];
	if (configuration->_capsule)
		return MIN(half, configuration->_maximum);
	UICornerRadius *radius = configuration->_radii[cornerIndex(corner)];
	if (radius == nil)
		return 0;
	if (!radius->_concentric)
		return radius->_value;
	UIView *container = [self superview];
	if (container == nil)
		return radius->_value;
	CGRect frame = [self frame], outer = [container bounds];
	BOOL top = corner == UIRectCornerTopLeft || corner == UIRectCornerTopRight;
	BOOL left = corner == UIRectCornerTopLeft || corner == UIRectCornerBottomLeft;
	CGFloat dx = left ? CGRectGetMinX(frame) - CGRectGetMinX(outer) : CGRectGetMaxX(outer) - CGRectGetMaxX(frame);
	CGFloat dy = top ? CGRectGetMinY(frame) - CGRectGetMinY(outer) : CGRectGetMaxY(outer) - CGRectGetMaxY(frame);
	CGFloat concentric = [container effectiveRadiusForCorner:corner] - MAX(dx, dy);
	return MAX(radius->_value, MAX(0, concentric));
}

/* The layer has one radius for its masked corners: differing radii use the
 * largest. */
- (void)setCornerConfiguration:(UICornerConfiguration *)configuration
{
	objc_setAssociatedObject(self, &cornerKey, configuration, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	CGFloat largest = 0;
	CACornerMask mask = 0;
	const UIRectCorner all[] = { UIRectCornerTopLeft, UIRectCornerTopRight, UIRectCornerBottomLeft, UIRectCornerBottomRight };
	const CACornerMask masks[] = { kCALayerMinXMinYCorner, kCALayerMaxXMinYCorner, kCALayerMinXMaxYCorner, kCALayerMaxXMaxYCorner };
	for (int i = 0; i < 4; i++) {
		CGFloat radius = [self effectiveRadiusForCorner:all[i]];
		if (radius > 0)
			mask |= masks[i];
		largest = MAX(largest, radius);
	}
	[[self layer] setCornerRadius:largest];
	[[self layer] setMaskedCorners:mask];
}

- (UIHoverStyle *)hoverStyle { return objc_getAssociatedObject(self, &hoverKey); }
- (void)setHoverStyle:(UIHoverStyle *)style
{
	objc_setAssociatedObject(self, &hoverKey, style, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

@end

#pragma mark - Shadow and hover

@implementation UIShadowProperties

- (instancetype)init
{
	if ((self = [super init]))
		_color = [UIColor blackColor];
	return self;
}

- (id)copyWithZone:(NSZone *)zone
{
	UIShadowProperties *copy = [[[self class] allocWithZone:zone] init];
	copy.color = _color;
	copy.opacity = _opacity;
	copy.radius = _radius;
	copy.offset = _offset;
	copy.path = _path;
	return copy;
}

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [self init])) {
		_opacity = [coder decodeDoubleForKey:@"opacity"];
		_radius = [coder decodeDoubleForKey:@"radius"];
		_offset = CGSizeMake([coder decodeDoubleForKey:@"offsetWidth"], [coder decodeDoubleForKey:@"offsetHeight"]);
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeDouble:_opacity forKey:@"opacity"];
	[coder encodeDouble:_radius forKey:@"radius"];
	[coder encodeDouble:_offset.width forKey:@"offsetWidth"];
	[coder encodeDouble:_offset.height forKey:@"offsetHeight"];
}

@end

