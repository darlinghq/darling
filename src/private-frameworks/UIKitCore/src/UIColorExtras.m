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
/* Color constructors and queries.  Colors are stored as extended sRGB, so
 * Display P3 and exposed colors are converted when they are created; nothing
 * renders beyond standard dynamic range. */
#import "UIKitPrivate.h"
#import "UIKitAssetCatalog.h"
#import <UIKit/UIColorExtras.h>
#import <UIKit/UIImageExtras.h>
#import <UIKit/UIGraphicsContext.h>
#import <objc/runtime.h>
#import <objc/message.h>
#include <math.h>

static const char exposureKey, baseKey, prominenceKey;

/* The sRGB transfer functions (IEC 61966-2-1), extended to negative values. */
static CGFloat toLinear(CGFloat v)
{
	CGFloat a = fabs(v);
	return copysign(a <= 0.04045 ? a / 12.92 : pow((a + 0.055) / 1.055, 2.4), v);
}

static CGFloat fromLinear(CGFloat v)
{
	CGFloat a = fabs(v);
	return copysign(a <= 0.0031308 ? a * 12.92 : 1.055 * pow(a, 1 / 2.4) - 0.055, v);
}

@interface DarlingUIPatternColor : UIColor {
	@public
	UIImage *_pattern;
	CGColorRef _patternColor;
}
@end

static void drawPattern(void *info, CGContextRef context)
{
	UIImage *image = (__bridge UIImage *)info;
	CGContextDrawImage(context, CGRectMake(0, 0, [image size].width, [image size].height), [image CGImage]);
}

static void releasePattern(void *info)
{
	CFRelease(info);
}

@implementation DarlingUIPatternColor

- (CGColorRef)CGColor
{
	if (_patternColor == NULL) {
		static const CGPatternCallbacks callbacks = { 0, drawPattern, releasePattern };
		CGRect bounds = CGRectMake(0, 0, [_pattern size].width, [_pattern size].height);
		CGPatternRef pattern = CGPatternCreate((void *)CFBridgingRetain(_pattern), bounds, CGAffineTransformIdentity,
		                                       bounds.size.width, bounds.size.height, kCGPatternTilingConstantSpacing,
		                                       true, &callbacks);
		CGColorSpaceRef space = CGColorSpaceCreatePattern(NULL);
		const CGFloat alpha = 1;
		_patternColor = CGColorCreateWithPattern(space, pattern, &alpha);
		CGColorSpaceRelease(space);
		CGPatternRelease(pattern);
	}
	return _patternColor;
}

- (void)dealloc
{
	CGColorRelease(_patternColor);
}

- (UIColor *)colorWithAlphaComponent:(CGFloat)alpha { return self; }

- (Class)classForCoder { return [UIColor class]; }

/* An archive that names this class itself gives a plain color. */
+ (BOOL)supportsSecureCoding { return YES; }
- (instancetype)initWithCoder:(NSCoder *)coder { return (id)[[UIColor alloc] initWithCoder:coder]; }

/* QUIRK: a pattern cannot be archived; the archiver reports
 * NSCoderInvalidValueError.  Tier 2 (black-box), macOS 26.7.3:
 * https://github.com/cristim/darling/actions/runs/52043068132, test
 * uikit_color_archive. */
- (void)encodeWithCoder:(NSCoder *)coder
{
	[NSException raise:NSInvalidArgumentException format:@"A color made from a pattern image cannot be encoded"];
}

@end

static void hsbFromRGB(CGFloat r, CGFloat g, CGFloat b, CGFloat *h, CGFloat *s, CGFloat *v)
{
	CGFloat high = MAX(r, MAX(g, b)), low = MIN(r, MIN(g, b)), span = high - low;
	CGFloat hue = 0;
	if (span > 0) {
		if (high == r)
			hue = fmod((g - b) / span, 6);
		else if (high == g)
			hue = (b - r) / span + 2;
		else
			hue = (r - g) / span + 4;
		hue /= 6;
		if (hue < 0)
			hue += 1;
	}
	*h = hue;
	*s = high > 0 ? span / high : 0;
	*v = high;
}

@implementation UIColor (UIKitCoreExtras)

- (UIColor *)initWithHue:(CGFloat)hue saturation:(CGFloat)saturation brightness:(CGFloat)brightness alpha:(CGFloat)alpha
{
	CGFloat h = (hue - floor(hue)) * 6, s = MAX(0, MIN(1, saturation)), v = MAX(0, MIN(1, brightness));
	CGFloat c = v * s, x = c * (1 - fabs(fmod(h, 2) - 1)), m = v - c;
	CGFloat r = 0, g = 0, b = 0;
	switch ((int)h) {
		case 0: r = c; g = x; break;
		case 1: r = x; g = c; break;
		case 2: g = c; b = x; break;
		case 3: g = x; b = c; break;
		case 4: r = x; b = c; break;
		default: r = c; b = x; break;
	}
	return [self initWithRed:r + m green:g + m blue:b + m alpha:alpha];
}

+ (UIColor *)colorWithHue:(CGFloat)hue saturation:(CGFloat)saturation brightness:(CGFloat)brightness alpha:(CGFloat)alpha
{
	return [[self alloc] initWithHue:hue saturation:saturation brightness:brightness alpha:alpha];
}

/* P3 to sRGB in linear light, both with the D65 white point. */
- (UIColor *)initWithDisplayP3Red:(CGFloat)red green:(CGFloat)green blue:(CGFloat)blue alpha:(CGFloat)alpha
{
	CGFloat r = toLinear(red), g = toLinear(green), b = toLinear(blue);
	return [self initWithRed:fromLinear(1.2249401 * r - 0.2249404 * g)
	                   green:fromLinear(-0.0420569 * r + 1.0420571 * g)
	                    blue:fromLinear(-0.0196376 * r - 0.0786361 * g + 1.0982735 * b)
	                   alpha:alpha];
}

+ (UIColor *)colorWithDisplayP3Red:(CGFloat)red green:(CGFloat)green blue:(CGFloat)blue alpha:(CGFloat)alpha
{
	return [[self alloc] initWithDisplayP3Red:red green:green blue:blue alpha:alpha];
}

- (UIColor *)initWithPatternImage:(UIImage *)image
{
	DarlingUIPatternColor *color = [[DarlingUIPatternColor alloc] init];
	color->_pattern = image;
	return color;
}

+ (UIColor *)colorWithPatternImage:(UIImage *)image
{
	return [[self alloc] initWithPatternImage:image];
}

/* A CIColor's components, asked of the object so that CoreImage is not
 * needed until an application brings one. */
- (UIColor *)initWithCIColor:(CIColor *)ciColor
{
	id color = ciColor;
	SEL selectors[4] = { NSSelectorFromString(@"red"), NSSelectorFromString(@"green"),
	                     NSSelectorFromString(@"blue"), NSSelectorFromString(@"alpha") };
	CGFloat c[4] = { 0, 0, 0, 1 };
	for (int i = 0; i < 4; i++)
		if ([color respondsToSelector:selectors[i]])
			c[i] = ((CGFloat (*)(id, SEL))objc_msgSend)(color, selectors[i]);
	return [self initWithRed:c[0] green:c[1] blue:c[2] alpha:c[3]];
}

+ (UIColor *)colorWithCIColor:(CIColor *)ciColor { return [[self alloc] initWithCIColor:ciColor]; }

- (CIColor *)CIColor
{
	Class cls = NSClassFromString(@"CIColor");
	CGFloat r = 0, g = 0, b = 0, a = 1;
	if (cls == Nil || ![self getRed:&r green:&g blue:&b alpha:&a])
		return nil;
	id color = [cls alloc];
	SEL init = NSSelectorFromString(@"initWithRed:green:blue:alpha:");
	if (![color respondsToSelector:init])
		return nil;
	return ((id (*)(id, SEL, CGFloat, CGFloat, CGFloat, CGFloat))objc_msgSend)(color, init, r, g, b, a);
}

- (UIColor *)initWithRed:(CGFloat)red green:(CGFloat)green blue:(CGFloat)blue alpha:(CGFloat)alpha linearExposure:(CGFloat)factor
{
	factor = MAX(1, factor);
	UIColor *color = [self initWithRed:fromLinear(toLinear(red) * factor) green:fromLinear(toLinear(green) * factor)
	                              blue:fromLinear(toLinear(blue) * factor) alpha:alpha];
	objc_setAssociatedObject(color, &exposureKey, @(factor), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	objc_setAssociatedObject(color, &baseKey, [UIColor colorWithRed:red green:green blue:blue alpha:alpha],
	                         OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	return color;
}

/* exposure is in stops: each one doubles the linear light. */
- (UIColor *)initWithRed:(CGFloat)red green:(CGFloat)green blue:(CGFloat)blue alpha:(CGFloat)alpha exposure:(CGFloat)exposure
{
	return [self initWithRed:red green:green blue:blue alpha:alpha linearExposure:pow(2, exposure)];
}

+ (UIColor *)colorWithRed:(CGFloat)red green:(CGFloat)green blue:(CGFloat)blue alpha:(CGFloat)alpha exposure:(CGFloat)exposure
{
	return [[self alloc] initWithRed:red green:green blue:blue alpha:alpha exposure:exposure];
}

+ (UIColor *)colorWithRed:(CGFloat)red green:(CGFloat)green blue:(CGFloat)blue alpha:(CGFloat)alpha linearExposure:(CGFloat)factor
{
	return [[self alloc] initWithRed:red green:green blue:blue alpha:alpha linearExposure:factor];
}

- (CGFloat)linearExposure
{
	NSNumber *factor = objc_getAssociatedObject(self, &exposureKey);
	return factor != nil ? [factor doubleValue] : 1;
}

- (UIColor *)standardDynamicRangeColor
{
	return objc_getAssociatedObject(self, &baseKey) ?: self;
}

- (UIColor *)colorByApplyingContentHeadroom:(CGFloat)headroom
{
	return self;
}

- (BOOL)getHue:(CGFloat *)hue saturation:(CGFloat *)saturation brightness:(CGFloat *)brightness alpha:(CGFloat *)alpha
{
	CGFloat r, g, b, a, h, s, v;
	if (![self getRed:&r green:&g blue:&b alpha:&a])
		return NO;
	hsbFromRGB(r, g, b, &h, &s, &v);
	if (hue != NULL) *hue = h;
	if (saturation != NULL) *saturation = s;
	if (brightness != NULL) *brightness = v;
	if (alpha != NULL) *alpha = a;
	return YES;
}

/* Named colors come from the bundle's asset catalog; nil when it has no color
 * of the name.  A color with a dark value follows the traits it is resolved
 * with, so the traits it is looked up for do not choose its value. */
+ (UIColor *)colorNamed:(NSString *)name
{
	return _UIKitCatalogColor(name, nil);
}

+ (UIColor *)colorNamed:(NSString *)name inBundle:(NSBundle *)bundle compatibleWithTraitCollection:(UITraitCollection *)traits
{
	return _UIKitCatalogColor(name, bundle);
}

- (UIColorProminence)prominence
{
	return [objc_getAssociatedObject(self, &prominenceKey) integerValue];
}

- (UIColor *)colorWithProminence:(UIColorProminence)prominence
{
	UIColor *color = [self colorWithAlphaComponent:[self alphaComponent]];
	objc_setAssociatedObject(color, &prominenceKey, @(prominence), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	return color;
}


@end

