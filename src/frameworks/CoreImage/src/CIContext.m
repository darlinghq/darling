/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#import <CoreImage/CIContext.h>
#import <CoreImage/CIImage.h>
#import <ImageIO/ImageIO.h>
#import <darling-stub-forwarding.h>
#import "CIImageNode.h"
#import "CIPlanarBuffer.h"
#ifndef __ppc__
#include "CVPixelBufferGuard.h"
#endif
#include <math.h>

NSString * const kCIContextOutputColorSpace = @"output_color_space";
NSString * const kCIContextUseSoftwareRenderer = @"software_renderer";
NSString * const kCIContextWorkingColorSpace = @"working_color_space";

// Value observed on macOS 26.1 (Build 25B78) via black-box inspection.
// Test: tests/src/coreimage_sdk_constants.m
NSString *const kCIContextOutputPremultiplied = @"output_premultiplied";


/* The image drawn into a new bitmap of the given format in the given colour space, as a CGImage the caller releases.
   NULL for an empty image, a format that is not supported (8-bit RGBA, ARGB, BGRA and ABGR, and 8-bit
   luminance L8) or a colour space whose model does not match the format. */
static CGImageRef createImageInFormat(CIImage *image, CIFormat format, CGColorSpaceRef space)
{
    CGImageRef source = [image CGImage];
    if (source == NULL || space == NULL) {
        return NULL;
    }
    CGColorSpaceModel model = CGColorSpaceGetModel(space);
    CGBitmapInfo info;
    if (format == kCIFormatRGBA8) {
        info = kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big;
    } else if (format == kCIFormatARGB8) {
        info = kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Big;
    } else if (format == kCIFormatBGRA8) {
        info = kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little;
    } else if (format == kCIFormatABGR8) {
        info = kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Little;
    } else if (format == kCIFormatL8) {
        info = kCGImageAlphaNone;
    } else {
        return NULL;
    }
    if ((format == kCIFormatL8) != (model == kCGColorSpaceModelMonochrome) || (format != kCIFormatL8 && model != kCGColorSpaceModelRGB)) {
        return NULL;
    }
    size_t width = CGImageGetWidth(source), height = CGImageGetHeight(source);
    CGContextRef context = CGBitmapContextCreate(NULL, width, height, 8, 0, space, info);
    if (context == NULL) {
        return NULL;
    }
    CGContextClearRect(context, CGRectMake(0, 0, width, height));
    CGContextDrawImage(context, CGRectMake(0, 0, width, height), source);
    CGImageRef result = CGBitmapContextCreateImage(context);
    CGContextRelease(context);
    return result;
}

// One image in a file of the given type, or nil when the type cannot be written.
static NSData *encodeImage(CGImageRef image, CFStringRef type, NSDictionary *properties)
{
    if (image == NULL) {
        return nil;
    }
    NSMutableData *data = [NSMutableData data];
    CGImageDestinationRef destination = CGImageDestinationCreateWithData((CFMutableDataRef) data, type, 1, NULL);
    if (destination == NULL) {
        return nil;
    }
    CGImageDestinationAddImage(destination, image, (CFDictionaryRef) properties);
    BOOL written = CGImageDestinationFinalize(destination);
    CFRelease(destination);
    return written ? data : nil;
}

static NSData *representation(CIImage *image, CIFormat format, CGColorSpaceRef space, CFStringRef type, NSDictionary *properties)
{
    CGImageRef bitmap = createImageInFormat(image, format, space);
    NSData *data = encodeImage(bitmap, type, properties);
    CGImageRelease(bitmap);
    return data;
}

// Of the options, only the lossy compression quality reaches the encoder.
static NSDictionary *encoderProperties(NSDictionary *options)
{
    id quality = [options objectForKey: (id) kCGImageDestinationLossyCompressionQuality];
    return quality ? [NSDictionary dictionaryWithObject: quality forKey: (id) kCGImageDestinationLossyCompressionQuality] : nil;
}

/* The pixels of an area of the image in a new CGImage, transparent outside its extent. The area is the given
   rectangle with its origin and size rounded down, as macOS rounds it; NULL if it does not meet the extent. */
static CGImageRef createImageOfRect(CIImage *image, CGRect rect)
{
    if (CGRectIsNull(rect) || CGRectIsInfinite(rect)) {
        return NULL;
    }
    CGRect area = CGRectMake(floor(rect.origin.x), floor(rect.origin.y), floor(rect.size.width), floor(rect.size.height));
    CGRect extent = [image extent];
    CGRect shown = CGRectIntersection(area, extent);
    if (CGRectIsEmpty(area) || CGRectIsNull(shown) || CGRectIsEmpty(shown)) {
        return NULL;
    }
    // Part of a CGImage is cut from it, which keeps its format and colour space.
    if (![image _isComputed] && CGRectContainsRect(extent, area)) {
        // A CGImage has its origin at the top left, a CIImage at the bottom left.
        CGRect top = CGRectMake(area.origin.x - extent.origin.x, CGRectGetMaxY(extent) - CGRectGetMaxY(area),
                                area.size.width, area.size.height);
        return CGImageCreateWithImageInRect([image CGImage], top);
    }
    return CIImageNodeCreateCGImage([image _node], area);
}

@implementation CIContext

+ (CIContext *) contextWithCGContext: (CGContextRef) cgContext options: (NSDictionary *) options {
    CIContext *context = [[[self alloc] initWithOptions: options] autorelease];
    context->_cgContext = CGContextRetain(cgContext);
    return context;
}

- (void) dealloc {
    CGContextRelease(_cgContext);
    [super dealloc];
}

- (void) drawImage: (CIImage *) image atPoint: (CGPoint) point fromRect: (CGRect) fromRect {
    [self drawImage: image inRect: CGRectMake(point.x, point.y, fromRect.size.width, fromRect.size.height)
           fromRect: fromRect];
}

// fromRect of the image goes to inRect of the context; what lies outside the extent stays transparent. An
// infinite fromRect draws nothing, as on macOS 10.14.4 and 27.
- (void) drawImage: (CIImage *) image inRect: (CGRect) inRect fromRect: (CGRect) fromRect {
    if (_cgContext == NULL || CGRectIsInfinite(fromRect) || CGRectIsEmpty(fromRect)) {
        return;
    }
    CGRect part = CGRectIntersection(fromRect, [image extent]);
    if (CGRectIsNull(part) || CGRectIsEmpty(part)) {
        return;
    }
    part = CGRectIntegral(part);
    CGImageRef drawn = createImageOfRect(image, part);
    if (drawn == NULL) {
        return;
    }
    CGFloat sx = inRect.size.width / fromRect.size.width, sy = inRect.size.height / fromRect.size.height;
    CGContextSaveGState(_cgContext);
    CGContextClipToRect(_cgContext, inRect);
    CGContextDrawImage(_cgContext, CGRectMake(inRect.origin.x + (part.origin.x - fromRect.origin.x) * sx,
        inRect.origin.y + (part.origin.y - fromRect.origin.y) * sy, part.size.width * sx, part.size.height * sy), drawn);
    CGContextRestoreGState(_cgContext);
    CGImageRelease(drawn);
}

static BOOL isLinear(CGColorSpaceRef space)
{
    if (space == NULL) {
        return YES;
    }
    CFStringRef name = CGColorSpaceCopyName(space);
    if (name == NULL) {
        return NO;
    }
    BOOL linear = CFStringFind(name, CFSTR("Linear"), 0).location != kCFNotFound;
    CFRelease(name);
    return linear;
}

// Writes nothing if the bounds do not meet the extent, else all of the bounds, transparent outside it. A nil
// colour space leaves the values linear.
- (void) render: (CIImage *) image
       toBitmap: (void *) data
       rowBytes: (ptrdiff_t) rowBytes
         bounds: (CGRect) bounds
         format: (CIFormat) format
     colorSpace: (CGColorSpaceRef) colorSpace {
    if (data == NULL || CGRectIsInfinite(bounds) || CGRectIsEmpty(bounds) ||
        !CGRectIntersectsRect(bounds, [image extent]) || CGRectIsEmpty(CGRectIntersection(bounds, [image extent]))) {
        return;
    }
    CIImageNodeRender([image _node], CGRectIntegral(bounds), data, rowBytes, format, isLinear(colorSpace));
}

+ (CIContext *) context {
    return [self contextWithOptions: nil];
}

+ (CIContext *) contextWithOptions: (NSDictionary *) options {
    return [[[self alloc] initWithOptions: options] autorelease];
}

- (instancetype) initWithOptions: (NSDictionary *) options {
    return [super init];
}

- (CGImageRef) createCGImage: (CIImage *) image fromRect: (CGRect) rect {
    return createImageOfRect(image, rect);
}

/* A pixel of the image goes to its own place in the buffer, whose lower left corner is the origin. There are only
   32BGRA, 420v and 420f: into any other buffer nothing is written, which the methods have no way to report.
   QUIRK: what the image and the bounds do not cover keeps its values. Not documented. Evidence: black-box observation on
   macOS 26.7.3 (tier 2). Tests: coreimage_render_planar, coreimage_render_bounds. */
#ifndef __ppc__
static void renderToPixelBuffer(CIImage *image, CVPixelBufferRef buffer, CGRect bounds, BOOL linear)
{
    if (image == nil || buffer == NULL) {
        return;
    }
    BOOL planar = CIPlanarBufferIsSupported(buffer);
    if (!planar && CVPixelBufferGetPixelFormatType(buffer) != kCVPixelFormatType_32BGRA) {
        return;
    }
    CGRect whole = CGRectMake(0, 0, CVPixelBufferGetWidth(buffer), CVPixelBufferGetHeight(buffer));
    CGRect area = CGRectIntersection(CGRectIntersection(whole, [image extent]), bounds);
    if (CGRectIsNull(area) || CGRectIsEmpty(area)) {
        return;
    }
    area = CGRectIntegral(area);
    size_t x = area.origin.x, y = CGRectGetMaxY(whole) - CGRectGetMaxY(area), width = area.size.width, height = area.size.height;
    if (planar) {
        uint8_t *rgba = malloc(width * height * 4);
        if (rgba != NULL) {
            CIImageNodeRender([image _node], area, rgba, width * 4, kCIFormatRGBA8, linear);
            CIPlanarBufferWriteRGBA(buffer, rgba, x, y, width, height);
            free(rgba);
        }
        return;
    }
    CVPixelBufferLockBaseAddress(buffer, 0);
    uint8_t *base;
    size_t rowBytes;
    // A buffer around the caller's memory may have no address or a stride below a row: nothing is written then.
    if (!CVPixelBufferGuardPlane(buffer, 0, 4, CVPixelBufferGetWidth(buffer), CVPixelBufferGetHeight(buffer), &base, &rowBytes)) {
        CVPixelBufferUnlockBaseAddress(buffer, 0);
        return;
    }
    if ([image _isComputed] || linear) {
        CIImageNodeRender([image _node], area, base + y * rowBytes + x * 4, rowBytes, kCIFormatBGRA8, linear);
    } else {
        CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
        CGContextRef context = CGBitmapContextCreate(base, whole.size.width, whole.size.height, 8, rowBytes, space,
            kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
        if (context != NULL) {
            CGContextClipToRect(context, area);
            CGContextClearRect(context, area);
            CGContextDrawImage(context, [image extent], [image CGImage]);
            CGContextRelease(context);
        }
        CGColorSpaceRelease(space);
    }
    CVPixelBufferUnlockBaseAddress(buffer, 0);
}
#endif

- (void) render: (CIImage *) image toCVPixelBuffer: (CVPixelBufferRef) buffer {
#ifndef __ppc__
    renderToPixelBuffer(image, buffer, CGRectInfinite, NO);
#endif
}

// The bounds are in the coordinates of the image and leave out pixels, they do not move them. A nil colour space
// leaves the values linear.
- (void) render: (CIImage *) image toCVPixelBuffer: (CVPixelBufferRef) buffer bounds: (CGRect) bounds colorSpace: (CGColorSpaceRef) colorSpace {
#ifndef __ppc__
    renderToPixelBuffer(image, buffer, bounds, isLinear(colorSpace));
#endif
}

- (NSData *) PNGRepresentationOfImage: (CIImage *) image format: (CIFormat) format colorSpace: (CGColorSpaceRef) colorSpace options: (NSDictionary *) options {
    return representation(image, format, colorSpace, CFSTR("public.png"), nil);
}

- (NSData *) TIFFRepresentationOfImage: (CIImage *) image format: (CIFormat) format colorSpace: (CGColorSpaceRef) colorSpace options: (NSDictionary *) options {
    return representation(image, format, colorSpace, CFSTR("public.tiff"), nil);
}

// JPEG has no alpha: the pixels are written as 8-bit RGB (or luminance for a monochrome colour space).
- (NSData *) JPEGRepresentationOfImage: (CIImage *) image colorSpace: (CGColorSpaceRef) colorSpace options: (NSDictionary *) options {
    CIFormat format = colorSpace && CGColorSpaceGetModel(colorSpace) == kCGColorSpaceModelMonochrome ? kCIFormatL8 : kCIFormatRGBA8;
    return representation(image, format, colorSpace, CFSTR("public.jpeg"), encoderProperties(options));
}

- (NSData *) HEIFRepresentationOfImage: (CIImage *) image format: (CIFormat) format colorSpace: (CGColorSpaceRef) colorSpace options: (NSDictionary *) options {
    return representation(image, format, colorSpace, CFSTR("public.heic"), encoderProperties(options));
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
