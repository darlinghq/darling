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

@interface UIGraphicsRendererFormat ()
@property (nonatomic, readwrite) CGRect bounds;
@end

@implementation UIGraphicsRendererFormat

+ (instancetype)defaultFormat
{
	return [[self alloc] init];
}

- (id)copyWithZone:(NSZone *)zone
{
	UIGraphicsRendererFormat *copy = [[[self class] allocWithZone:zone] init];
	copy.bounds = self.bounds;
	return copy;
}

@end

@implementation UIGraphicsImageRendererFormat

/* The default scale is the main screen's. */
- (instancetype)init
{
	if ((self = [super init]))
		_scale = [[UIScreen mainScreen] scale];
	return self;
}

- (id)copyWithZone:(NSZone *)zone
{
	UIGraphicsImageRendererFormat *copy = [super copyWithZone:zone];
	copy.scale = _scale;
	copy.opaque = _opaque;
	return copy;
}

@end

@interface UIGraphicsRendererContext ()
- (instancetype)_initWithContext:(CGContextRef)context format:(UIGraphicsRendererFormat *)format;
@end

@implementation UIGraphicsRendererContext {
	CGContextRef _context;
	UIGraphicsRendererFormat *_format;
}

- (instancetype)_initWithContext:(CGContextRef)context format:(UIGraphicsRendererFormat *)format
{
	if ((self = [super init])) {
		_context = CGContextRetain(context);
		_format = format;
	}
	return self;
}

- (void)dealloc
{
	CGContextRelease(_context);
}

- (CGContextRef)CGContext { return _context; }
- (UIGraphicsRendererFormat *)format { return _format; }
- (void)fillRect:(CGRect)rect { CGContextFillRect(_context, rect); }
- (void)strokeRect:(CGRect)rect { CGContextStrokeRect(_context, rect); }
- (void)clipToRect:(CGRect)rect { CGContextClipToRect(_context, rect); }

@end

@implementation UIGraphicsImageRendererContext

- (UIImage *)currentImage
{
	CGImageRef image = CGBitmapContextCreateImage([self CGContext]);
	if (image == NULL)
		return nil;
	CGFloat scale = [(UIGraphicsImageRendererFormat *)[self format] scale];
	UIImage *result = [UIImage imageWithCGImage:image scale:scale orientation:UIImageOrientationUp];
	CGImageRelease(image);
	return result;
}

@end

@interface UIGraphicsRenderer ()
+ (Class)_formatClass;
@end

@implementation UIGraphicsRenderer {
	UIGraphicsRendererFormat *_format;
}

- (instancetype)init
{
	return [self initWithBounds:CGRectZero];
}

- (instancetype)initWithBounds:(CGRect)bounds
{
	return [self initWithBounds:bounds format:[[[self class] _formatClass] defaultFormat]];
}

- (instancetype)initWithBounds:(CGRect)bounds format:(UIGraphicsRendererFormat *)format
{
	if ((self = [super init])) {
		_format = [format copy];
		_format.bounds = bounds;
	}
	return self;
}

+ (Class)_formatClass
{
	return [UIGraphicsRendererFormat class];
}

- (UIGraphicsRendererFormat *)format { return _format; }
- (BOOL)allowsImageOutput { return NO; }

@end

@implementation UIGraphicsImageRenderer

+ (Class)_formatClass
{
	return [UIGraphicsImageRendererFormat class];
}

- (instancetype)initWithSize:(CGSize)size
{
	return [self initWithBounds:CGRectMake(0, 0, size.width, size.height)];
}

- (instancetype)initWithSize:(CGSize)size format:(UIGraphicsImageRendererFormat *)format
{
	return [self initWithBounds:CGRectMake(0, 0, size.width, size.height) format:format];
}

- (instancetype)initWithBounds:(CGRect)bounds format:(UIGraphicsImageRendererFormat *)format
{
	return [super initWithBounds:bounds format:format];
}

- (BOOL)allowsImageOutput { return YES; }

- (UIImage *)imageWithActions:(NS_NOESCAPE UIGraphicsImageDrawingActions)actions
{
	UIGraphicsImageRendererFormat *format = [self format];
	CGRect bounds = [format bounds];
	CGFloat scale = [format scale] > 0 ? [format scale] : 1;
	size_t width = (size_t)MAX(1, ceil(bounds.size.width * scale));
	size_t height = (size_t)MAX(1, ceil(bounds.size.height * scale));
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, width, height, 8, 0, space,
		kCGBitmapByteOrder32Host | ([format opaque] ? kCGImageAlphaNoneSkipFirst : kCGImageAlphaPremultipliedFirst));
	CGColorSpaceRelease(space);
	if (context == NULL)
		return nil;
	/* Top-left origin in points, as UIKit drawing expects. */
	CGContextTranslateCTM(context, 0, height);
	CGContextScaleCTM(context, scale, -scale);
	CGContextTranslateCTM(context, -bounds.origin.x, -bounds.origin.y);
	UIGraphicsImageRendererContext *rendererContext =
		[[UIGraphicsImageRendererContext alloc] _initWithContext:context format:format];
	UIGraphicsPushContext(context);
	@try {
		if (actions != nil)
			actions(rendererContext);
	} @finally {
		UIGraphicsPopContext();
	}
	UIImage *image = [rendererContext currentImage];
	CGContextRelease(context);
	return image;
}

/* ImageIO's PNG encoder writes only straight-alpha RGBA, so the drawing is
 * copied into such a bitmap first. */
- (NSData *)PNGDataWithActions:(NS_NOESCAPE UIGraphicsImageDrawingActions)actions
{
	UIImage *image = [self imageWithActions:actions];
	CGImageRef source = [image CGImage];
	if (source == NULL)
		return nil;
	size_t width = CGImageGetWidth(source), height = CGImageGetHeight(source);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, width, height, 8, width * 4, space,
	                                             kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
	CGColorSpaceRelease(space);
	if (context == NULL)
		return nil;
	CGContextDrawImage(context, CGRectMake(0, 0, width, height), source);
	uint8_t *pixels = CGBitmapContextGetData(context);
	for (size_t i = 0; i < width * height; i++) {
		uint8_t *p = pixels + i * 4;
		if (p[3] != 0 && p[3] != 255) {
			p[0] = (uint8_t)MIN(255, p[0] * 255 / p[3]);
			p[1] = (uint8_t)MIN(255, p[1] * 255 / p[3]);
			p[2] = (uint8_t)MIN(255, p[2] * 255 / p[3]);
		}
	}
	CGImageRef straight = NULL;
	CGDataProviderRef provider = CGDataProviderCreateWithData(NULL, pixels, width * height * 4, NULL);
	if (provider != NULL) {
		CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
		straight = CGImageCreate(width, height, 8, 32, width * 4, rgb, kCGImageAlphaLast | kCGBitmapByteOrder32Big,
		                         provider, NULL, false, kCGRenderingIntentDefault);
		CGColorSpaceRelease(rgb);
		CGDataProviderRelease(provider);
	}
	NSData *data = nil;
	if (straight != NULL) {
		data = UIImagePNGRepresentation([UIImage imageWithCGImage:straight]);
		CGImageRelease(straight);
	}
	CGContextRelease(context);
	return data;
}

@end
