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

#import <CoreImage/CIImage.h>
#import <CoreImage/CIFilter.h>
#import <ImageIO/ImageIO.h>
#import <IOSurface/IOSurfaceRef.h>
#import <darling-stub-forwarding.h>
#import <CoreImage/CIColor.h>
#import "CIImageNode.h"
#import "CIFilterSupport.h"
#import "CIPlanarBuffer.h"
#ifndef __ppc__
#include "CVPixelBufferGuard.h"
#endif
#include <math.h>

// The most pixels a side of a computed image may have to be kept as a CGImage.
static BOOL isRenderable(CGRect extent)
{
    return !CGRectIsInfinite(extent) && !CGRectIsEmpty(extent) && extent.size.width <= 32768 && extent.size.height <= 32768;
}

// Value observed on macOS 26.1 (Build 25B78) via black-box inspection.
// Test: tests/src/coreimage_sdk_constants.m
NSString *const kCIImageColorSpace = @"CIImageColorSpace";

@implementation CIImage

+ (CIImage *) emptyImage {
    return [[[self alloc] initWithCGImage: NULL] autorelease];
}

- (instancetype) initWithCGImage: (CGImageRef) cgImage {
    if ((self = [super init])) {
        _cgImage = CGImageRetain(cgImage);
    }
    return self;
}

+ (CIImage *) imageWithCGImage: (CGImageRef) cgImage {
    return [[[self alloc] initWithCGImage: cgImage] autorelease];
}

+ (CIImage *) imageWithCVPixelBuffer: (CVPixelBufferRef) pixelBuffer {
    return [[[self alloc] initWithCVPixelBuffer: pixelBuffer] autorelease];
}

/* 32BGRA, 420v and 420f; any other format gives nil. The pixels are copied, so the buffer can be reused at once. The
   image is in the generic RGB space: of the buffer's colour attachments only the matrix of 4:2:0 pixels is read. */
- (instancetype) initWithCVPixelBuffer: (CVPixelBufferRef) pixelBuffer {
#if defined(__ppc__)
    [self release];
    return nil;
#else
    BOOL planar = pixelBuffer != NULL && CIPlanarBufferIsSupported(pixelBuffer);
    if (pixelBuffer == NULL || (!planar && CVPixelBufferGetPixelFormatType(pixelBuffer) != kCVPixelFormatType_32BGRA)) {
        [self release];
        return nil;
    }
    if (planar) {
        uint8_t *rgba = CIPlanarBufferCopyRGBA(pixelBuffer);
        CIImageNode *node = rgba ? [CIImageNode nodeWithRGBA: rgba width: CVPixelBufferGetWidth(pixelBuffer)
                                                      height: CVPixelBufferGetHeight(pixelBuffer)] : nil;
        return [self _initWithNode: node];
    }
    CGImageRef image = NULL;
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CVPixelBufferLockBaseAddress(pixelBuffer, kCVPixelBufferLock_ReadOnly);
    uint8_t *base;
    size_t rowBytes;
    // A buffer around the caller's memory may have no address, which the context would replace with memory of its own.
    CGContextRef context = NULL;
    if (CVPixelBufferGuardPlane(pixelBuffer, 0, 4, CVPixelBufferGetWidth(pixelBuffer), CVPixelBufferGetHeight(pixelBuffer), &base, &rowBytes)) {
        context = CGBitmapContextCreate(base, CVPixelBufferGetWidth(pixelBuffer), CVPixelBufferGetHeight(pixelBuffer), 8, rowBytes,
            space, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
    }
    if (context != NULL) {
        image = CGBitmapContextCreateImage(context);
        CGContextRelease(context);
    }
    CVPixelBufferUnlockBaseAddress(pixelBuffer, kCVPixelBufferLock_ReadOnly);
    CGColorSpaceRelease(space);
    if (image == NULL) {
        [self release];
        return nil;
    }
    self = [self initWithCGImage: image];
    CGImageRelease(image);
    return self;
#endif
}

// There is no IOSurface framework for ppc (it came with 10.6).
#ifndef __ppc__
+ (CIImage *) imageWithIOSurface: (IOSurfaceRef) surface {
    return [[[self alloc] initWithIOSurface: surface options: nil] autorelease];
}

+ (CIImage *) imageWithIOSurface: (IOSurfaceRef) surface options: (NSDictionary *) options {
    return [[[self alloc] initWithIOSurface: surface options: options] autorelease];
}

- (instancetype) initWithIOSurface: (IOSurfaceRef) surface {
    return [self initWithIOSurface: surface options: nil];
}

/* The surface's pixels are copied when the image is made, so later changes to the surface do not show in it.
   Single-plane surfaces with 8-bit BGRA, RGBA, ARGB or ABGR pixels (premultiplied alpha) are supported; any
   other surface gives nil. Of the options only kCIImageColorSpace is read: a colour space to tag the pixels
   with, or NSNull for none (device RGB here); the default is sRGB. */
- (instancetype) initWithIOSurface: (IOSurfaceRef) surface options: (NSDictionary *) options {
    if (surface == NULL || IOSurfaceGetPlaneCount(surface) > 1 || IOSurfaceGetBytesPerElement(surface) != 4) {
        [self release];
        return nil;
    }
    CGBitmapInfo info;
    switch (IOSurfaceGetPixelFormat(surface)) {
        case 'BGRA': info = kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little; break;
        case 'RGBA': info = kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big; break;
        case 'ARGB': info = kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Big; break;
        case 'ABGR': info = kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Little; break;
        default:
            [self release];
            return nil;
    }
    size_t width = IOSurfaceGetWidth(surface), height = IOSurfaceGetHeight(surface);
    size_t bytesPerRow = IOSurfaceGetBytesPerRow(surface);
    if (width == 0 || height == 0 || IOSurfaceLock(surface, kIOSurfaceLockReadOnly, NULL) != KERN_SUCCESS) {
        [self release];
        return nil;
    }
    CFDataRef pixels = CFDataCreate(NULL, IOSurfaceGetBaseAddress(surface), bytesPerRow * height);
    IOSurfaceUnlock(surface, kIOSurfaceLockReadOnly, NULL);

    id requested = [options objectForKey: kCIImageColorSpace];
    CGColorSpaceRef space;
    if (requested == [NSNull null]) {
        space = CGColorSpaceCreateDeviceRGB();
    } else if (requested != nil && CFGetTypeID((CFTypeRef) requested) == CGColorSpaceGetTypeID()
            && CGColorSpaceGetModel((CGColorSpaceRef) requested) == kCGColorSpaceModelRGB) {
        space = CGColorSpaceRetain((CGColorSpaceRef) requested);
    } else {
        space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    }
    CGDataProviderRef provider = pixels ? CGDataProviderCreateWithCFData(pixels) : NULL;
    CGImageRef image = provider ? CGImageCreate(width, height, 8, 32, bytesPerRow, space, info, provider, NULL, false,
        kCGRenderingIntentDefault) : NULL;
    CGDataProviderRelease(provider);
    if (pixels) {
        CFRelease(pixels);
    }
    CGColorSpaceRelease(space);
    if (image == NULL) {
        [self release];
        return nil;
    }
    self = [self initWithCGImage: image];
    CGImageRelease(image);
    return self;
}
#endif

+ (CIImage *) imageWithContentsOfURL: (NSURL *) url {
    return [[[self alloc] initWithContentsOfURL: url] autorelease];
}

+ (CIImage *) imageWithContentsOfURL: (NSURL *) url options: (NSDictionary *) options {
    return [[[self alloc] initWithContentsOfURL: url options: options] autorelease];
}

- (instancetype) initWithContentsOfURL: (NSURL *) url {
    return [self initWithContentsOfURL: url options: nil];
}

- (instancetype) initWithContentsOfURL: (NSURL *) url options: (NSDictionary *) options {
    // GUESS: only file URLs are read, so that no image is fetched over the network; nil gives nil.
    CGImageSourceRef source = [url isFileURL] ? CGImageSourceCreateWithURL((CFURLRef) url, NULL) : NULL;
    if (source == NULL) {
        [self release];
        return nil;
    }
    // GUESS: a file with several images gives the first one.
    CGImageRef image = CGImageSourceCreateImageAtIndex(source, 0, NULL);
    int orientation = 1;
    if (image != NULL && [[options objectForKey: kCIImageApplyOrientationProperty] boolValue]) {
        NSDictionary *properties = (NSDictionary *) CGImageSourceCopyPropertiesAtIndex(source, 0, NULL);
        // GUESS: an EXIF tag with more than one value, read as an array or as data and not as a number, is ignored.
        id value = [properties objectForKey: (id) kCGImagePropertyOrientation];
        if ([value isKindOfClass: [NSNumber class]]) {
            orientation = [value intValue];
        }
        [properties release];
    }
    CFRelease(source);
    if (image == NULL) {
        [self release];
        return nil;
    }
    self = [self initWithCGImage: image];
    CGImageRelease(image);
    // 1 is upright already: the pixels stay as they were decoded.
    if (orientation > 1) {
        CIImage *upright = [self imageByApplyingCGOrientation: orientation];
        if (upright != self) {
            CGImageRelease(_cgImage);
            _cgImage = CGImageRetain([upright CGImage]);
            if (_cgImage == NULL) {
                [self release];
                return nil;
            }
        }
    }
    return self;
}

/* A computed image is rendered over its extent when its pixels are first asked for; an infinite one has none. */
- (CGImageRef) CGImage {
    if (_node != nil) {
        @synchronized (self) {
            if (_cgImage == NULL && isRenderable(_node->_extent)) {
                _cgImage = CIImageNodeCreateCGImage(_node, _node->_extent);
            }
        }
    }
    return _cgImage;
}

- (instancetype) _initWithNode: (CIImageNode *) node {
    if (node == nil) {
        [self release];
        return nil;
    }
    if ((self = [super init])) {
        _node = [node retain];
        _origin = node->_extent.origin;
    }
    return self;
}

- (CIImageNode *) _node {
    if (_node != nil) {
        return _node;
    }
    return _cgImage ? [CIImageNode nodeWithCGImage: _cgImage origin: _origin nearest: _samplesNearest] : nil;
}

- (BOOL) _isComputed {
    return _node != nil;
}

// An image of the node, or the empty image.
static CIImage *imageWithNode(CIImageNode *node)
{
    if (node == nil || CGRectIsNull(node->_extent)) {
        return [CIImage emptyImage];
    }
    return [[[CIImage alloc] _initWithNode: node] autorelease];
}

+ (CIImage *) imageWithColor: (CIColor *) color {
    return [[[self alloc] initWithColor: color] autorelease];
}

- (instancetype) initWithColor: (CIColor *) color {
    return [self _initWithNode: [CIImageNode nodeWithColor: color]];
}

- (CIImage *) imageByCroppingToRect: (CGRect) rect {
    if (CGRectIsInfinite(rect)) {
        return self;
    }
    CGRect area = CGRectIntersection([self extent], rect);
    if (CGRectIsNull(area) || CGRectIsEmpty(area)) {
        return [CIImage emptyImage];
    }
    return imageWithNode([[self _node] nodeByCroppingToRect: area]);
}

- (CIImage *) imageByCompositingOverImage: (CIImage *) background {
    CIImageNode *top = [self _node], *bottom = [background _node];
    if (top == nil) {
        return background;
    }
    if (bottom == nil) {
        return self;
    }
    return imageWithNode([top nodeByCompositingOverNode: bottom]);
}

- (CIImage *) imageByApplyingFilter: (NSString *) filterName {
    return [self imageByApplyingFilter: filterName withInputParameters: nil];
}

- (CIImage *) imageByApplyingFilter: (NSString *) filterName withInputParameters: (NSDictionary *) parameters {
    CIFilter *filter = [CIFilter filterWithName: filterName];
    if ([[filter inputKeys] containsObject: kCIInputImageKey]) {
        [filter setValue: self forKey: kCIInputImageKey];
    }
    for (NSString *key in parameters) {
        [filter setValue: [parameters objectForKey: key] forKey: key];
    }
    return [filter outputImage];
}

- (CIImage *) imageByApplyingGaussianBlurWithSigma: (double) sigma {
    CIImageNode *node = [self _node];
    CIImageNode *blurred = [node nodeByBlurringWithRadius: sigma];
    return blurred == node ? self : imageWithNode(blurred);
}

- (CIImage *) imageByClampingToExtent {
    CIImageNode *node = [self _node];
    if (node == nil || CGRectIsInfinite(node->_extent)) {
        return self;
    }
    CIImageNode *clamped = [node nodeByClampingToRect: node->_extent];
    return imageWithNode(clamped);
}

static void premultiply(CIPixel *pixels, long count, const void *context)
{
    for (long i = 0; i < count; i++) {
        pixels[i] = CIPremultiplied(pixels[i]);
    }
}

static void unpremultiply(CIPixel *pixels, long count, const void *context)
{
    for (long i = 0; i < count; i++) {
        pixels[i] = CIStraight(pixels[i]);
    }
}

static void makeOpaque(CIPixel *pixels, long count, const void *context)
{
    for (long i = 0; i < count; i++) {
        pixels[i].a = 1;
    }
}

- (CIImage *) imageByPremultiplyingAlpha {
    CIImageNode *node = [self _node];
    return node == nil ? self : imageWithNode([node nodeByMappingPixels: premultiply context: nil]);
}

- (CIImage *) imageByUnpremultiplyingAlpha {
    CIImageNode *node = [self _node];
    return node == nil ? self : imageWithNode([node nodeByMappingPixels: unpremultiply context: nil]);
}

- (CIImage *) imageBySettingAlphaOneInExtent: (CGRect) extent {
    CGRect area = CGRectIntersection([self extent], extent);
    if ([self _node] == nil || CGRectIsNull(area) || CGRectIsEmpty(area)) {
        return [CIImage emptyImage];
    }
    // Opaque first: the crop then clears what is outside.
    CIImageNode *opaque = [[self _node] nodeByMappingPixels: makeOpaque context: nil];
    return imageWithNode(CGRectIsInfinite(area) ? opaque : [opaque nodeByCroppingToRect: area]);
}

/* The matrices that bring an upright picture of the orientation's pixel layout to display orientation, for
   an image of width w and height h with the origin at the bottom left (the usual table for CIImage). They are
   not compared with a Mac yet. */
- (CIImage *) imageByApplyingCGOrientation: (int) orientation {
    if ((_cgImage == NULL && _node == nil) || orientation < 1 || orientation > 8) {
        return self;
    }
    CGFloat w = 0, h = 0;
    if (_node == nil) {
        w = CGImageGetWidth(_cgImage);
        h = CGImageGetHeight(_cgImage);
    } else if (!CGRectIsInfinite(_node->_extent)) {
        w = _node->_extent.size.width;
        h = _node->_extent.size.height;
    }
    CGAffineTransform t[9] = {
        CGAffineTransformIdentity, CGAffineTransformIdentity,
        CGAffineTransformMake(-1, 0, 0, 1, w, 0), CGAffineTransformMake(-1, 0, 0, -1, w, h),
        CGAffineTransformMake(1, 0, 0, -1, 0, h), CGAffineTransformMake(0, 1, 1, 0, 0, 0),
        CGAffineTransformMake(0, -1, 1, 0, 0, w), CGAffineTransformMake(0, -1, -1, 0, h, w),
        CGAffineTransformMake(0, 1, -1, 0, h, 0),
    };
    if (_node != nil) {
        CGAffineTransform transform = t[orientation];
        if (!CGRectIsInfinite(_node->_extent)) {
            transform = CGAffineTransformConcat(CGAffineTransformMakeTranslation(-_origin.x, -_origin.y), transform);
        }
        return [self imageByApplyingTransform: transform];
    }
    BOOL swaps = orientation >= 5;
    size_t width = swaps ? (size_t)h : (size_t)w, height = swaps ? (size_t)w : (size_t)h;
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(NULL, width, height, 8, 0, space, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
    CGColorSpaceRelease(space);
    if (context == NULL) {
        return nil;
    }
    CGContextConcatCTM(context, t[orientation]);
    CGContextDrawImage(context, CGRectMake(0, 0, w, h), _cgImage);
    CGImageRef image = CGBitmapContextCreateImage(context);
    CGContextRelease(context);
    CIImage *result = [CIImage imageWithCGImage: image];
    CGImageRelease(image);
    result->_samplesNearest = _samplesNearest;
    return result;
}

// The pixels are rendered at once. Transforms that keep pixels on the grid (whole
// scales and moves, quarter turns) copy them without blending.
- (CIImage *) imageByApplyingTransform: (CGAffineTransform) transform {
    if (_node != nil) {
        CIImageNode *node = [_node nodeByApplyingTransform: transform];
        // QUIRK: a transform without an inverse gives nil for an infinite image. Evidence: black-box observation
        // on macOS 10.14.4 (tier 2). Test: coreimage_generators ("degenerate transform").
        if (node == nil && CGRectIsInfinite(_node->_extent)) {
            return nil;
        }
        return imageWithNode(node);
    }
    if (_cgImage == NULL) {
        return self;
    }
    CGRect source = [self extent];
    CGRect area = CGRectIntegral(CGRectApplyAffineTransform(source, transform));
    CIImage *result = nil;
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(NULL, area.size.width, area.size.height, 8, 0, space,
        kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
    CGColorSpaceRelease(space);
    if (context == NULL) {
        return nil;
    }
    if (_samplesNearest || (transform.a == round(transform.a) && transform.b == round(transform.b) &&
        transform.c == round(transform.c) && transform.d == round(transform.d))) {
        CGContextSetInterpolationQuality(context, kCGInterpolationNone);
    }
    if (_samplesNearest) {
        // No blended pixels along the edges of an extent that is not whole.
        CGContextSetShouldAntialias(context, NO);
    }
    CGContextTranslateCTM(context, -area.origin.x, -area.origin.y);
    CGContextConcatCTM(context, transform);
    CGContextDrawImage(context, source, _cgImage);
    CGImageRef image = CGBitmapContextCreateImage(context);
    CGContextRelease(context);
    result = [CIImage imageWithCGImage: image];
    CGImageRelease(image);
    if (result != nil) {
        result->_origin = area.origin;
        result->_samplesNearest = _samplesNearest;
    }
    return result;
}

- (CIImage *) _imageSamplingNearest: (BOOL) nearest {
    // A computed image keeps the sampling of the images it was made from.
    if (_node != nil) {
        return self;
    }
    CIImage *result = [CIImage imageWithCGImage: _cgImage];
    result->_origin = _origin;
    result->_samplesNearest = nearest;
    return result;
}

- (CIImage *) imageBySamplingNearest {
    return [self _imageSamplingNearest: YES];
}

- (CIImage *) imageBySamplingLinear {
    return [self _imageSamplingNearest: NO];
}

- (CIImage *) imageByApplyingOrientation: (int) orientation {
    return [self imageByApplyingCGOrientation: orientation];
}

- (void) dealloc {
    CGImageRelease(_cgImage);
    [_node release];
    [super dealloc];
}

/* An image with no CGImage behind it has the null extent, which is what macOS reports for
   +[CIImage emptyImage]. Evidence: black-box observation on macOS 27 (the rectangle is
   CGRectNull, origin at infinity with zero size). Test: tests/src/coreimage_values.m. */
- (CGRect) extent {
    if (_node != nil) {
        return _node->_extent;
    }
    if (_cgImage == NULL) {
        return CGRectNull;
    }

    return CGRectMake(_origin.x, _origin.y, CGImageGetWidth(_cgImage), CGImageGetHeight(_cgImage));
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
