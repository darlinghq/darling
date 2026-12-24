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

+ (Class)rendererContextClass
{
	return [UIGraphicsRendererContext class];
}

+ (CGContextRef)contextWithFormat:(UIGraphicsRendererFormat *)format
{
	return NULL;
}

+ (void)prepareCGContext:(CGContextRef)context withRendererContext:(UIGraphicsRendererContext *)rendererContext
{
}

- (BOOL)runDrawingActions:(NS_NOESCAPE UIGraphicsDrawingActions)actions
        completionActions:(NS_NOESCAPE UIGraphicsDrawingActions)completion
                    error:(NSError **)error
{
	CGContextRef context = [[self class] contextWithFormat:_format];
	if (context == NULL) {
		if (error != NULL)
			*error = [NSError errorWithDomain:NSCocoaErrorDomain code:NSFeatureUnsupportedError userInfo:nil];
		return NO;
	}
	UIGraphicsRendererContext *rendererContext =
		[[[[self class] rendererContextClass] alloc] _initWithContext:context format:_format];
	[[self class] prepareCGContext:context withRendererContext:rendererContext];
	UIGraphicsPushContext(context);
	@try {
		if (actions != nil)
			actions(rendererContext);
		if (completion != nil)
			completion(rendererContext);
	} @finally {
		UIGraphicsPopContext();
	}
	CGContextRelease(context);
	return YES;
}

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

+ (Class)rendererContextClass
{
	return [UIGraphicsImageRendererContext class];
}

+ (CGContextRef)contextWithFormat:(UIGraphicsImageRendererFormat *)format
{
	CGRect bounds = [format bounds];
	CGFloat scale = [format scale] > 0 ? [format scale] : 1;
	size_t width = (size_t)MAX(1, ceil(bounds.size.width * scale));
	size_t height = (size_t)MAX(1, ceil(bounds.size.height * scale));
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, width, height, 8, 0, space,
		kCGBitmapByteOrder32Host | ([format opaque] ? kCGImageAlphaNoneSkipFirst : kCGImageAlphaPremultipliedFirst));
	CGColorSpaceRelease(space);
	return context;
}

/* Top-left origin in points, as UIKit drawing expects. */
+ (void)prepareCGContext:(CGContextRef)context withRendererContext:(UIGraphicsImageRendererContext *)rendererContext
{
	UIGraphicsImageRendererFormat *format = [rendererContext format];
	CGRect bounds = [format bounds];
	CGFloat scale = [format scale] > 0 ? [format scale] : 1;
	CGContextTranslateCTM(context, 0, CGBitmapContextGetHeight(context));
	CGContextScaleCTM(context, scale, -scale);
	CGContextTranslateCTM(context, -bounds.origin.x, -bounds.origin.y);
}

- (UIImage *)imageWithActions:(NS_NOESCAPE UIGraphicsImageDrawingActions)actions
{
	__block UIImage *image = nil;
	[self runDrawingActions:(UIGraphicsDrawingActions)actions completionActions:^(UIGraphicsRendererContext *context) {
		image = [(UIGraphicsImageRendererContext *)context currentImage];
	} error:NULL];
	return image;
}

- (NSData *)PNGDataWithActions:(NS_NOESCAPE UIGraphicsImageDrawingActions)actions
{
	UIImage *image = [self imageWithActions:actions];
	return image != nil ? UIImagePNGRepresentation(image) : nil;
}

@end
