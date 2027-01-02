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
#import <CoreImage/CIVector.h>
#import <CoreImage/CIFilterShape.h>
#ifndef __ppc__
#include "CVPixelBufferGuard.h"
#endif
#include <math.h>
#import <objc/runtime.h>

// The most pixels a side of a computed image may have to be kept as a CGImage.
static BOOL isRenderable(CGRect extent)
{
    return !CGRectIsInfinite(extent) && !CGRectIsEmpty(extent) && extent.size.width <= 32768 && extent.size.height <= 32768;
}

// Value observed on macOS 26.1 (Build 25B78) via black-box inspection.
// Test: tests/src/coreimage_sdk_constants.m
NSString *const kCIImageColorSpace = @"CIImageColorSpace";

@interface CIImage ()
#ifndef __ppc__
- (void) _setSourceBuffer: (CVPixelBufferRef) buffer;
#endif
- (instancetype) _initWithNode: (CIImageNode *) node;
- (CIImage *) _imageByChangingMetadata: (NSDictionary *) changes;
- (CIImage *) _imageByMappingPixels: (CIPixelFunction) function;
@end

/* What an image knows about its source besides the pixels: an immutable dictionary, attached before the image is given to
   anybody, so that images can be used from several threads. */
static char CIImageMetadataKey;
static NSString *const CIImageSourceURLKey = @"SourceURL";
static NSString *const CIImageSourceBufferKey = @"SourceBuffer";
static NSString *const CIImageSourceOpaqueKey = @"SourceOpaque";

static NSDictionary *imageMetadata(CIImage *image) {
    return objc_getAssociatedObject(image, &CIImageMetadataKey);
}

static void setImageMetadata(CIImage *image, NSDictionary *metadata) {
    if (metadata != nil)
        objc_setAssociatedObject(image, &CIImageMetadataKey, metadata, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

static void addImageMetadata(CIImage *image, NSDictionary *changes) {
    if (image == nil || [changes count] == 0)
        return;
    NSMutableDictionary *metadata = [NSMutableDictionary dictionaryWithDictionary: imageMetadata(image)];
    [metadata addEntriesFromDictionary: changes];
    setImageMetadata(image, [[metadata copy] autorelease]);
}

/* A new image made from another one keeps its properties, and while the colours are the same also its colour space,
   opacity and light levels, but not where it came from (black-box observation on macOS 10.14.4 and 26.7.3).
   Test: coreimage_image_color_apis ("derived"). */
static float ownHeadroom(CIImage *image);

static void inheritMetadata(CIImage *result, CIImage *source, BOOL sameColors) {
    NSDictionary *known = imageMetadata(source);
    if (result == nil || result == source)
        return;
    if (!sameColors) {
        NSDictionary *properties = [known objectForKey: kCIImageProperties];
        if (properties != nil)
            addImageMetadata(result, [NSDictionary dictionaryWithObject: properties forKey: kCIImageProperties]);
        return;
    }
    NSMutableDictionary *metadata = [NSMutableDictionary dictionaryWithDictionary: known];
    [metadata removeObjectForKey: CIImageSourceURLKey];
    [metadata removeObjectForKey: CIImageSourceBufferKey];
    CGColorSpaceRef space = [source colorSpace];
    if (space != NULL)
        [metadata setObject: (id) space forKey: kCIImageColorSpace];
    if ([source isOpaque])
        [metadata setObject: [NSNumber numberWithBool: YES] forKey: CIImageSourceOpaqueKey];
    if ([metadata objectForKey: kCIImageContentHeadroom] == nil && ownHeadroom(source) != 0)
        [metadata setObject: [NSNumber numberWithFloat: ownHeadroom(source)] forKey: kCIImageContentHeadroom];
    if ([metadata count] != 0)
        setImageMetadata(result, [[metadata copy] autorelease]);
}

@implementation CIImage

static float ownHeadroom(CIImage *image) {
    return image->_node == nil && image->_cgImage ? CGImageGetContentHeadroom(image->_cgImage) : 0;
}

+ (CIImage *) blackImage {
    return [self imageWithColor: [CIColor blackColor]];
}

+ (CIImage *) blueImage {
    return [self imageWithColor: [CIColor blueColor]];
}

+ (CIImage *) clearImage {
    return [self imageWithColor: [CIColor clearColor]];
}

+ (CIImage *) cyanImage {
    return [self imageWithColor: [CIColor cyanColor]];
}

+ (CIImage *) grayImage {
    return [self imageWithColor: [CIColor grayColor]];
}

+ (CIImage *) greenImage {
    return [self imageWithColor: [CIColor greenColor]];
}

+ (CIImage *) magentaImage {
    return [self imageWithColor: [CIColor magentaColor]];
}

+ (CIImage *) redImage {
    return [self imageWithColor: [CIColor redColor]];
}

+ (CIImage *) whiteImage {
    return [self imageWithColor: [CIColor whiteColor]];
}

+ (CIImage *) yellowImage {
    return [self imageWithColor: [CIColor yellowColor]];
}

+ (CIImage *) imageWithBitmapData: (NSData *) data bytesPerRow: (size_t) rowBytes size: (CGSize) size format: (CIFormat) format colorSpace: (CGColorSpaceRef _Nullable) space {
    return [[[self alloc] initWithBitmapData: data bytesPerRow: rowBytes size: size format: format colorSpace: space] autorelease];
}

+ (CIImage *) imageWithCGImage: (CGImageRef) image options: (NSDictionary * _Nullable) options {
    return [[[self alloc] initWithCGImage: image options: options] autorelease];
}

+ (CIImage *) imageWithCGImageSource: (CGImageSourceRef) source index: (size_t) index options: (NSDictionary * _Nullable) options {
    return [[[self alloc] initWithCGImageSource: source index: index options: options] autorelease];
}

+ (CIImage *) imageWithCGLayer: (CGLayerRef) layer {
    return [[[self alloc] initWithCGLayer: layer] autorelease];
}

+ (CIImage *) imageWithCGLayer: (CGLayerRef) layer options: (NSDictionary * _Nullable) options {
    return [[[self alloc] initWithCGLayer: layer options: options] autorelease];
}

+ (CIImage *) imageWithCVImageBuffer: (CVImageBufferRef) buffer {
    return [[[self alloc] initWithCVImageBuffer: buffer] autorelease];
}

+ (CIImage *) imageWithCVImageBuffer: (CVImageBufferRef) buffer options: (NSDictionary * _Nullable) options {
    return [[[self alloc] initWithCVImageBuffer: buffer options: options] autorelease];
}

+ (CIImage *) imageWithCVPixelBuffer: (CVPixelBufferRef) buffer options: (NSDictionary * _Nullable) options {
    return [[[self alloc] initWithCVPixelBuffer: buffer options: options] autorelease];
}

+ (CIImage *) imageWithData: (NSData *) data {
    return [[[self alloc] initWithData: data] autorelease];
}

+ (CIImage *) imageWithData: (NSData *) data options: (NSDictionary * _Nullable) options {
    return [[[self alloc] initWithData: data options: options] autorelease];
}

+ (CIImage *) imageWithDepthData: (AVDepthData *) depth {
    return [[[self alloc] initWithDepthData: depth] autorelease];
}

+ (CIImage *) imageWithDepthData: (AVDepthData *) depth options: (NSDictionary * _Nullable) options {
    return [[[self alloc] initWithDepthData: depth options: options] autorelease];
}

+ (CIImage *) imageWithMTLTexture: (id<MTLTexture>) texture options: (NSDictionary * _Nullable) options {
    return [[[self alloc] initWithMTLTexture: texture options: options] autorelease];
}

+ (CIImage *) imageWithPortaitEffectsMatte: (AVPortraitEffectsMatte *) matte {
    return [[[self alloc] initWithPortaitEffectsMatte: matte] autorelease];
}

+ (CIImage *) imageWithPortaitEffectsMatte: (AVPortraitEffectsMatte *) matte options: (NSDictionary * _Nullable) options {
    return [[[self alloc] initWithPortaitEffectsMatte: matte options: options] autorelease];
}

+ (CIImage *) imageWithSemanticSegmentationMatte: (AVSemanticSegmentationMatte *) matte {
    return [[[self alloc] initWithSemanticSegmentationMatte: matte] autorelease];
}

+ (CIImage *) imageWithSemanticSegmentationMatte: (AVSemanticSegmentationMatte *) matte options: (NSDictionary * _Nullable) options {
    return [[[self alloc] initWithSemanticSegmentationMatte: matte options: options] autorelease];
}

+ (CIImage *) imageWithTexture: (unsigned int) texture size: (CGSize) size flipped: (BOOL) flipped colorSpace: (CGColorSpaceRef _Nullable) space {
    return [[[self alloc] initWithTexture: texture size: size flipped: flipped colorSpace: space] autorelease];
}

+ (CIImage *) imageWithTexture: (unsigned int) texture size: (CGSize) size flipped: (BOOL) flipped options: (NSDictionary * _Nullable) options {
    return [[[self alloc] initWithTexture: texture size: size flipped: flipped options: options] autorelease];
}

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
        self = [self _initWithNode: node];
        [self _setSourceBuffer: pixelBuffer];
        return self;
    }
    CGImageRef image = NULL;
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    if (CVPixelBufferLockBaseAddress(pixelBuffer, kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess) {
        CGColorSpaceRelease(space);
        [self release];
        return nil;
    }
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
    [self _setSourceBuffer: pixelBuffer];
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
    // GUESS: a file with several images gives the first one.
    self = [self initWithCGImageSource: source index: 0 options: options];
    if (source != NULL)
        CFRelease(source);
    if (self != nil) {
        addImageMetadata(self, [NSDictionary dictionaryWithObject: url forKey: CIImageSourceURLKey]);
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
    self = [self _initWithNode: [CIImageNode nodeWithColor: color]];
    if (self != nil && [color alpha] == 1)
        setImageMetadata(self, [NSDictionary dictionaryWithObject: [NSNumber numberWithBool: YES] forKey: CIImageSourceOpaqueKey]);
    return self;
}

- (CIImage *) imageByCroppingToRect: (CGRect) rect {
    if (CGRectIsInfinite(rect)) {
        return self;
    }
    CGRect area = CGRectIntersection([self extent], rect);
    if (CGRectIsNull(area) || CGRectIsEmpty(area)) {
        return [CIImage emptyImage];
    }
    CIImage *result = imageWithNode([[self _node] nodeByCroppingToRect: area]);
    inheritMetadata(result, self, YES);
    return result;
}

- (CIImage *) imageByCompositingOverImage: (CIImage *) background {
    CIImageNode *top = [self _node], *bottom = [background _node];
    if (top == nil) {
        return background;
    }
    if (bottom == nil) {
        return self;
    }
    CIImage *result = imageWithNode([top nodeByCompositingOverNode: bottom]);
    inheritMetadata(result, self, NO);
    return result;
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
    CIImage *result = [filter outputImage];
    if (result != nil && imageMetadata(result) == nil && [imageMetadata(self) objectForKey: kCIImageProperties] != nil)
        result = [result _imageByChangingMetadata: [NSDictionary dictionaryWithObject: [self properties] forKey: kCIImageProperties]];
    return result;
}

- (CIImage *) imageByApplyingGaussianBlurWithSigma: (double) sigma {
    CIImageNode *node = [self _node];
    CIImageNode *blurred = [node nodeByBlurringWithRadius: sigma];
    if (blurred == node)
        return self;
    CIImage *result = imageWithNode(blurred);
    inheritMetadata(result, self, NO);
    return result;
}

- (CIImage *) imageByClampingToExtent {
    CIImageNode *node = [self _node];
    if (node == nil || CGRectIsInfinite(node->_extent)) {
        return self;
    }
    CIImageNode *clamped = [node nodeByClampingToRect: node->_extent];
    CIImage *result = imageWithNode(clamped);
    inheritMetadata(result, self, YES);
    return result;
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
    return [self _imageByMappingPixels: premultiply];
}

- (CIImage *) imageByUnpremultiplyingAlpha {
    return [self _imageByMappingPixels: unpremultiply];
}

- (CIImage *) imageBySettingAlphaOneInExtent: (CGRect) extent {
    CGRect area = CGRectIntersection([self extent], extent);
    if ([self _node] == nil || CGRectIsNull(area) || CGRectIsEmpty(area)) {
        return [CIImage emptyImage];
    }
    // Opaque first: the crop then clears what is outside.
    CIImageNode *opaque = [[self _node] nodeByMappingPixels: makeOpaque context: nil];
    CIImage *result = imageWithNode(CGRectIsInfinite(area) ? opaque : [opaque nodeByCroppingToRect: area]);
    inheritMetadata(result, self, NO);
    return result;
}

/* Turns the picture about the origin and moves it by its size, so that an upright picture at the origin stays there; the
   origin of any other extent is turned with it. An infinite image stays as it is. Compared with macOS 10.14.4, 26.7.3 and
   27.3 for all orientations. Test: coreimage_image_color_apis ("orientation"). */
- (CGAffineTransform) imageTransformForOrientation: (int) orientation {
    CGRect extent = [self extent];
    if (orientation < 2 || orientation > 8 || CGRectIsInfinite(extent))
        return CGAffineTransformIdentity;
    // The TIFF orientations 2 to 8 in coordinates whose origin is at the bottom left.
    static const signed char turns[][4] = {
        {-1, 0, 0, 1}, {-1, 0, 0, -1}, {1, 0, 0, -1}, {0, -1, -1, 0}, {0, -1, 1, 0}, {0, 1, 1, 0}, {0, 1, -1, 0}
    };
    const signed char *t = turns[orientation - 2];
    CGFloat width = CGRectGetWidth(extent), height = CGRectGetHeight(extent);
    return CGAffineTransformMake(t[0], t[1], t[2], t[3], (t[0] < 0 ? width : 0) + (t[2] < 0 ? height : 0),
        (t[1] < 0 ? width : 0) + (t[3] < 0 ? height : 0));
}

- (CGAffineTransform) imageTransformForCGOrientation: (CGImagePropertyOrientation) orientation {
    return [self imageTransformForOrientation: orientation];
}

- (CIImage *) imageByApplyingCGOrientation: (CGImagePropertyOrientation) orientation {
    if (orientation < 2 || orientation > 8 || CGRectIsInfinite([self extent]))
        return self;
    return [self imageByApplyingTransform: [self imageTransformForCGOrientation: orientation]];
}

// The pixels are rendered at once. Transforms that keep pixels on the grid (whole
// scales and moves, quarter turns) copy them without blending.
- (CIImage *) imageByApplyingTransform: (CGAffineTransform) transform {
    return [self imageByApplyingTransform: transform highQualityDownsample: NO];
}

- (CIImage *) imageByApplyingTransform: (CGAffineTransform) transform highQualityDownsample: (BOOL) highQualityDownsample {
    if (_node != nil) {
        CIImageNode *node = [_node nodeByApplyingTransform: transform];
        // QUIRK: a transform without an inverse gives nil for an infinite image. Evidence: black-box observation
        // on macOS 10.14.4 (tier 2). Test: coreimage_generators ("degenerate transform").
        if (node == nil && CGRectIsInfinite(_node->_extent)) {
            return nil;
        }
        CIImage *moved = imageWithNode(node);
        inheritMetadata(moved, self, YES);
        return moved;
    }
    if (_cgImage == NULL) {
        return self;
    }
    CGRect source = [self extent];
    CGRect area = CGRectIntegral(CGRectApplyAffineTransform(source, transform));
    if (CGRectIsEmpty(area))
        return [CIImage emptyImage];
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
    } else if (highQualityDownsample && (hypot(transform.a, transform.b) < 1 || hypot(transform.c, transform.d) < 1)) {
        CGContextSetInterpolationQuality(context, kCGInterpolationHigh);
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
        inheritMetadata(result, self, YES);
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
    inheritMetadata(result, self, YES);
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

typedef struct {
    size_t bitsPerComponent, components;
    CGBitmapInfo info;
    CGColorSpaceModel model;
    BOOL redOnly;   // one or two channels that are red and green
} CIBitmapLayout;

static BOOL bitmapLayoutForFormat(CIFormat format, CIBitmapLayout *layout) {
    enum { kBytes, kShorts, kHalves, kFloats } sample;
    const CGBitmapInfo last = (CGBitmapInfo) kCGImageAlphaPremultipliedLast;
    const CGBitmapInfo first = (CGBitmapInfo) kCGImageAlphaPremultipliedFirst;
    const CGBitmapInfo big = kCGBitmapByteOrder32Big, little = kCGBitmapByteOrder32Little;
    const struct { CIFormat format; CGBitmapInfo info; } eight[] = {
        {kCIFormatRGBA8, last | big}, {kCIFormatBGRA8, first | little}, {kCIFormatARGB8, first | big},
        {kCIFormatABGR8, last | little}, {kCIFormatRGBX8, kCGImageAlphaNoneSkipLast | big},
    };
    const struct { size_t components; BOOL skipsAlpha, gray; CIFormat formats[4]; } wide[] = {
        {4, NO, NO, {0, kCIFormatRGBA16, kCIFormatRGBAh, kCIFormatRGBAf}},
        {4, YES, NO, {0, kCIFormatRGBX16, kCIFormatRGBXh, kCIFormatRGBXf}},
        {1, NO, NO, {kCIFormatR8, kCIFormatR16, kCIFormatRh, kCIFormatRf}},
        {2, NO, NO, {kCIFormatRG8, kCIFormatRG16, kCIFormatRGh, kCIFormatRGf}},
        {1, NO, YES, {kCIFormatL8, kCIFormatL16, kCIFormatLh, kCIFormatLf}},
        {2, NO, YES, {kCIFormatLA8, kCIFormatLA16, kCIFormatLAh, kCIFormatLAf}},
    };

    memset(layout, 0, sizeof *layout);
    if (format == 0)
        return NO;
    for (size_t i = 0; i < sizeof eight / sizeof eight[0]; i++) {
        if (format == eight[i].format) {
            *layout = (CIBitmapLayout){8, 4, eight[i].info, kCGColorSpaceModelRGB, NO};
            return YES;
        }
    }
    if (format == kCIFormatA8) {
        *layout = (CIBitmapLayout){8, 1, (CGBitmapInfo) kCGImageAlphaOnly, kCGColorSpaceModelUnknown, NO};
        return YES;
    }
    for (size_t i = 0; i < sizeof wide / sizeof wide[0]; i++) {
        for (sample = kBytes; sample <= kFloats; sample++) {
            if (format != wide[i].formats[sample])
                continue;
            layout->bitsPerComponent = sample == kBytes ? 8 : sample == kFloats ? 32 : 16;
            layout->components = wide[i].components;
            layout->model = wide[i].gray ? kCGColorSpaceModelMonochrome : kCGColorSpaceModelRGB;
            layout->redOnly = !wide[i].gray && wide[i].components < 4;
            layout->info = wide[i].skipsAlpha || layout->redOnly ? (CGBitmapInfo) kCGImageAlphaNoneSkipLast :
                wide[i].components == 1 ? (CGBitmapInfo) kCGImageAlphaNone : last;
            if (sample != kBytes)
                layout->info |= sample == kFloats ? kCGBitmapByteOrder32Host : kCGBitmapByteOrder16Host;
            if (sample == kHalves || sample == kFloats)
                layout->info |= kCGBitmapFloatComponents;
            return YES;
        }
    }
    return NO;
}

/* Rows of one or two channels as RGBX pixels of the same depth whose other channels are zero. */
static NSData *pixelsFromRedGreen(NSData *data, size_t rowBytes, size_t width, size_t height, const CIBitmapLayout *layout) {
    size_t sample = layout->bitsPerComponent / 8;
    if (width > SIZE_MAX / (4 * sample) || height > SIZE_MAX / (4 * sample * width))
        return nil;
    NSMutableData *pixels = [NSMutableData dataWithLength: 4 * sample * width * height];
    const uint8_t *from = [data bytes];
    uint8_t *to = [pixels mutableBytes];
    if (to == NULL)
        return nil;
    for (size_t y = 0; y < height; y++) {
        for (size_t x = 0; x < width; x++)
            memcpy(to + 4 * sample * (y * width + x), from + y * rowBytes + x * sample * layout->components, sample * layout->components);
    }
    return pixels;
}

- (instancetype) initWithBitmapData: (NSData *) data bytesPerRow: (size_t) rowBytes size: (CGSize) size
                             format: (CIFormat) format colorSpace: (CGColorSpaceRef) space {
    CIBitmapLayout layout;
    double columns = ceil(size.width), rows = ceil(size.height);
    // A row must hold all its pixels and the data must hold every row.
    if (!bitmapLayoutForFormat(format, &layout) ||
        !(columns >= 1 && columns < (double) (SIZE_MAX / 16) && rows >= 1 && rows < (double) SIZE_MAX) ||
        rowBytes / (layout.bitsPerComponent / 8 * layout.components) < (size_t) columns ||
        [data length] / rowBytes < (size_t) rows) {
        [self release];
        return nil;
    }
    size_t width = columns, height = rows;
    NSData *snapshot;
    if (layout.redOnly) {
        snapshot = [pixelsFromRedGreen(data, rowBytes, width, height, &layout) retain];
        layout.components = 4;
        rowBytes = width * 4 * (layout.bitsPerComponent / 8);
    } else {
        snapshot = [data copy];
    }
    CGDataProviderRef provider = snapshot ? CGDataProviderCreateWithCFData((CFDataRef) snapshot) : NULL;
    [snapshot release];
    // Without a colour space the components are those of the working space, which is linear. One of another model than
    // the pixels is not used. A mask of alpha values has none.
    CGColorSpaceRef used = NULL;
    if (space != NULL && CGColorSpaceGetModel(space) == layout.model)
        used = CGColorSpaceRetain(space);
    else if (layout.model == kCGColorSpaceModelRGB)
        used = space == NULL ? CGColorSpaceCreateWithName(kCGColorSpaceLinearSRGB) : CGColorSpaceCreateDeviceRGB();
    else if (layout.model == kCGColorSpaceModelMonochrome)
        used = CGColorSpaceCreateDeviceGray();
    CGImageRef image = provider ? CGImageCreate(width, height, layout.bitsPerComponent,
        layout.bitsPerComponent * layout.components, rowBytes, used, layout.info, provider, NULL, false,
        kCGRenderingIntentDefault) : NULL;
    CGColorSpaceRelease(used);
    CGDataProviderRelease(provider);
    if (image == NULL) {
        [self release];
        return nil;
    }
    self = [self initWithCGImage: image];
    CGImageRelease(image);
    if (space == NULL)
        addImageMetadata(self, [NSDictionary dictionaryWithObject: [NSNull null] forKey: kCIImageColorSpace]);
    return self;
}

// The options that say something about an image, whatever it is made from.
static NSDictionary *metadataFromOptions(NSDictionary *options) {
    NSMutableDictionary *metadata = [NSMutableDictionary dictionary];
    NSDictionary *properties = [options objectForKey: kCIImageProperties];
    if ([properties isKindOfClass: [NSDictionary class]])
        [metadata setObject: [[properties copy] autorelease] forKey: kCIImageProperties];
    id level = [options objectForKey: kCIImageContentAverageLightLevel];
    id headroom = [options objectForKey: kCIImageContentHeadroom];
    if ([level isKindOfClass: [NSNumber class]])
        [metadata setObject: level forKey: kCIImageContentAverageLightLevel];
    if ([headroom isKindOfClass: [NSNumber class]])
        [metadata setObject: headroom forKey: kCIImageContentHeadroom];
    return metadata;
}

- (instancetype) initWithCGImage: (CGImageRef) image options: (NSDictionary *) options {
    if (image == NULL) {
        [self release];
        return nil;
    }
    // NSNull asks for no colour matching: the components are taken as those of the linear working space.
    id requested = [options objectForKey: kCIImageColorSpace];
    CGColorSpaceRef space = NULL;
    if (requested == [NSNull null] && CGImageGetBitsPerPixel(image) >= 24)
        space = CGColorSpaceCreateWithName(kCGColorSpaceLinearSRGB);
    else if (requested != nil && requested != [NSNull null] && CFGetTypeID((CFTypeRef) requested) == CGColorSpaceGetTypeID())
        space = CGColorSpaceRetain((CGColorSpaceRef) requested);
    // A space that does not fit the pixels leaves the image with its own.
    CGImageRef tagged = space ? CGImageCreateCopyWithColorSpace(image, space) : NULL;
    CGColorSpaceRelease(space);
    self = [self initWithCGImage: tagged ? tagged : image];
    CGImageRelease(tagged);
    if (self != nil) {
        if (requested == [NSNull null])
            addImageMetadata(self, [NSDictionary dictionaryWithObject: requested forKey: kCIImageColorSpace]);
        addImageMetadata(self, metadataFromOptions(options));
        _samplesNearest = [[options objectForKey: kCIImageNearestSampling] boolValue];
    }
    return self;
}

- (instancetype) initWithCGImageSource: (CGImageSourceRef) source index: (size_t) index
                                options: (NSDictionary *) options {
    CGImageRef image = source ? CGImageSourceCreateImageAtIndex(source, index, NULL) : NULL;
    if (image == NULL) {
        [self release];
        return nil;
    }
    NSDictionary *properties = [(NSDictionary *) CGImageSourceCopyPropertiesAtIndex(source, index, NULL) autorelease];
    NSMutableDictionary *all = [NSMutableDictionary dictionary];
    if (properties != nil)
        [all setObject: properties forKey: kCIImageProperties];
    if (options != nil)
        [all addEntriesFromDictionary: options];
    self = [self initWithCGImage: image options: all];
    CGImageRelease(image);
    id tag = [properties objectForKey: (id)kCGImagePropertyOrientation];
    int orientation = [tag isKindOfClass: [NSNumber class]] ? [tag intValue] : 1;
    if (orientation >= 2 && orientation <= 8 && [[options objectForKey: kCIImageApplyOrientationProperty] boolValue]) {
        // The properties say no more that the picture has to be turned.
        NSMutableDictionary *turned = [NSMutableDictionary dictionaryWithDictionary: [self properties]];
        NSDictionary *tiff = [turned objectForKey: (id) kCGImagePropertyTIFFDictionary];
        [turned removeObjectForKey: (id) kCGImagePropertyOrientation];
        if ([tiff isKindOfClass: [NSDictionary class]]) {
            NSMutableDictionary *rest = [NSMutableDictionary dictionaryWithDictionary: tiff];
            [rest removeObjectForKey: (id) kCGImagePropertyTIFFOrientation];
            [turned setObject: rest forKey: (id) kCGImagePropertyTIFFDictionary];
        }
        CIImage *upright = [[self imageByApplyingOrientation: orientation] retain];
        [self release];
        self = upright;
        addImageMetadata(self, [NSDictionary dictionaryWithObject: [[turned copy] autorelease] forKey: kCIImageProperties]);
    }
    return self;
}

- (instancetype) initWithData: (NSData *) data {
    return [self initWithData: data options: nil];
}

- (instancetype) initWithData: (NSData *) data options: (NSDictionary *) options {
    CGImageSourceRef source = data ? CGImageSourceCreateWithData((CFDataRef)data, NULL) : NULL;
    self = [self initWithCGImageSource: source index: 0 options: options];
    if (source != NULL)
        CFRelease(source);
    return self;
}

- (instancetype) initWithCGLayer: (CGLayerRef) layer {
    return [self initWithCGLayer: layer options: nil];
}

- (instancetype) initWithCGLayer: (CGLayerRef) layer options: (NSDictionary *) options {
    CGSize size = layer ? CGLayerGetSize(layer) : CGSizeZero;
    if (!(size.width > 0 && size.width <= 32768 && size.height > 0 && size.height <= 32768)) {
        [self release];
        return nil;
    }
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(NULL, ceil(size.width), ceil(size.height), 8, 0,
        space, kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    CGColorSpaceRelease(space);
    CGImageRef image = NULL;
    if (context != NULL) {
        CGContextDrawLayerAtPoint(context, CGPointZero, layer);
        image = CGBitmapContextCreateImage(context);
        CGContextRelease(context);
    }
    self = [self initWithCGImage: image options: options];
    CGImageRelease(image);
    return self;
}

- (instancetype) initWithCVImageBuffer: (CVImageBufferRef) buffer {
    return [self initWithCVImageBuffer: buffer options: nil];
}

- (instancetype) initWithCVImageBuffer: (CVImageBufferRef) buffer options: (NSDictionary *) options {
#if !defined(__ppc__)
    if (buffer != NULL && CFGetTypeID(buffer) == CVPixelBufferGetTypeID())
        return [self initWithCVPixelBuffer: (CVPixelBufferRef)buffer options: options];
#endif
    // There is no renderer for an image buffer that isn't a pixel buffer.
    [self release];
    return nil;
}

- (instancetype) initWithCVPixelBuffer: (CVPixelBufferRef) buffer options: (NSDictionary *) options {
    self = [self initWithCVPixelBuffer: buffer];
#if !defined(__ppc__)
    if (self != nil && options != nil && _node == nil) {
        CIImage *tagged = [[CIImage alloc] initWithCGImage: _cgImage options: options];
        [self release];
        self = tagged;
        [self _setSourceBuffer: buffer];
    } else if (self != nil) {
        addImageMetadata(self, metadataFromOptions(options));
    }
    if (self != nil && [[options objectForKey: kCIImageApplyCleanAperture] boolValue]) {
        CIImage *cropped = [[self imageByCroppingToRect: CVImageBufferGetCleanRect(buffer)] retain];
        [self release];
        self = cropped;
    }
#endif
    return self;
}

#ifndef __ppc__
- (void) _setSourceBuffer: (CVPixelBufferRef) buffer {
    addImageMetadata(self, [NSDictionary dictionaryWithObject: (id) buffer forKey: CIImageSourceBufferKey]);
}

- (instancetype) initWithIOSurface: (IOSurfaceRef) surface plane: (size_t) plane format: (CIFormat) format
                             options: (NSDictionary *) options {
    CIBitmapLayout layout;
    size_t planes = surface ? IOSurfaceGetPlaneCount(surface) : 0;
    if (!surface || (planes ? plane >= planes : plane != 0) || !bitmapLayoutForFormat(format, &layout) ||
        IOSurfaceLock(surface, kIOSurfaceLockReadOnly, NULL) != KERN_SUCCESS) {
        [self release];
        return nil;
    }
    size_t width = planes ? IOSurfaceGetWidthOfPlane(surface, plane) : IOSurfaceGetWidth(surface);
    size_t height = planes ? IOSurfaceGetHeightOfPlane(surface, plane) : IOSurfaceGetHeight(surface);
    size_t stride = planes ? IOSurfaceGetBytesPerRowOfPlane(surface, plane) : IOSurfaceGetBytesPerRow(surface);
    size_t element = planes ? IOSurfaceGetBytesPerElementOfPlane(surface, plane) : IOSurfaceGetBytesPerElement(surface);
    const void *address = planes ? IOSurfaceGetBaseAddressOfPlane(surface, plane) : IOSurfaceGetBaseAddress(surface);
    uintptr_t base = (uintptr_t)IOSurfaceGetBaseAddress(surface);
    uintptr_t offset = (uintptr_t)address - base;
    size_t allocation = IOSurfaceGetAllocSize(surface);
    // Compare offsets before copying so a plane cannot run past the backing allocation.
    NSData *pixels = base && address && (uintptr_t)address >= base && offset <= allocation &&
        element == layout.bitsPerComponent / 8 * layout.components && height > 0 && stride <= (allocation - offset) / height ?
        [NSData dataWithBytes: address length: stride * height] : nil;
    IOSurfaceUnlock(surface, kIOSurfaceLockReadOnly, NULL);
    id requested = [options objectForKey: kCIImageColorSpace];
    CGColorSpaceRef standard = NULL;
    if (requested == nil && layout.model == kCGColorSpaceModelRGB)
        standard = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    else if (requested == nil && layout.model == kCGColorSpaceModelMonochrome)
        standard = CGColorSpaceCreateDeviceGray();
    CGColorSpaceRef space = standard;
    if (requested != nil && requested != [NSNull null] && CFGetTypeID((CFTypeRef) requested) == CGColorSpaceGetTypeID())
        space = (CGColorSpaceRef) requested;
    self = [self initWithBitmapData: pixels bytesPerRow: stride size: CGSizeMake(width, height)
                            format: format colorSpace: space];
    CGColorSpaceRelease(standard);
    addImageMetadata(self, metadataFromOptions(options));
    return self;
}
#else
- (instancetype) initWithIOSurface: (IOSurfaceRef) surface plane: (size_t) plane format: (CIFormat) format
                             options: (NSDictionary *) options {
    // IOSurface has no PowerPC slice.
    [self release];
    return nil;
}
#endif

// The CPU renderer has no imported Metal or OpenGL texture source.
- (instancetype) initWithMTLTexture: (id<MTLTexture>) texture options: (NSDictionary *) options {
    [self release];
    return nil;
}

- (instancetype) initWithTexture: (unsigned int) texture size: (CGSize) size flipped: (BOOL) flipped
                       colorSpace: (CGColorSpaceRef) space {
    return [self initWithTexture: texture size: size flipped: flipped options: nil];
}

- (instancetype) initWithTexture: (unsigned int) texture size: (CGSize) size flipped: (BOOL) flipped
                          options: (NSDictionary *) options {
    [self release];
    return nil;
}

- (instancetype) initWithDepthData: (AVDepthData *) depth {
    return [self initWithDepthData: depth options: nil];
}

- (instancetype) initWithDepthData: (AVDepthData *) depth options: (NSDictionary *) options {
    // AVFoundation does not supply a depth data map here.
    [self release];
    return nil;
}

- (instancetype) initWithPortaitEffectsMatte: (AVPortraitEffectsMatte *) matte {
    return [self initWithPortaitEffectsMatte: matte options: nil];
}

- (instancetype) initWithPortaitEffectsMatte: (AVPortraitEffectsMatte *) matte options: (NSDictionary *) options {
    // There is no portrait effects matte pixel source.
    [self release];
    return nil;
}

- (instancetype) initWithSemanticSegmentationMatte: (AVSemanticSegmentationMatte *) matte {
    return [self initWithSemanticSegmentationMatte: matte options: nil];
}

- (instancetype) initWithSemanticSegmentationMatte: (AVSemanticSegmentationMatte *) matte options: (NSDictionary *) options {
    // There is no semantic segmentation matte pixel source.
    [self release];
    return nil;
}

- (id) copyWithZone: (NSZone *) zone {
    return [self retain];
}

- (CIImage *) _imageByChangingMetadata: (NSDictionary *) changes {
    CIImage *result = _node ? [[CIImage alloc] _initWithNode: _node] : [[CIImage alloc] initWithCGImage: _cgImage];
    inheritMetadata(result, self, YES);
    addImageMetadata(result, changes);
    result->_origin = _origin;
    result->_samplesNearest = _samplesNearest;
    return [result autorelease];
}

- (NSDictionary *) properties {
    NSDictionary *properties = [imageMetadata(self) objectForKey: kCIImageProperties];
    return properties ? properties : [NSDictionary dictionary];
}

- (CIImage *) imageBySettingProperties: (NSDictionary *) properties {
    // Nil changes nothing, as on macOS 10.14.4 and 26.7.3.
    if (properties == nil)
        return self;
    NSDictionary *snapshot = [[properties copy] autorelease];
    return [self _imageByChangingMetadata: [NSDictionary dictionaryWithObject: snapshot forKey: kCIImageProperties]];
}

- (NSURL *) url {
    return [imageMetadata(self) objectForKey: CIImageSourceURLKey];
}

- (CGColorSpaceRef) colorSpace {
    id space = [imageMetadata(self) objectForKey: kCIImageColorSpace];
    if (space != nil)
        return space == [NSNull null] ? NULL : (CGColorSpaceRef) space;
    return _node == nil && _cgImage ? CGImageGetColorSpace(_cgImage) : NULL;
}

- (CVPixelBufferRef) pixelBuffer {
    return (CVPixelBufferRef) [imageMetadata(self) objectForKey: CIImageSourceBufferKey];
}

- (AVDepthData *) depthData { return nil; }
- (AVPortraitEffectsMatte *) portraitEffectsMatte { return nil; }
- (AVSemanticSegmentationMatte *) semanticSegmentationMatte { return nil; }
- (id<MTLTexture>) metalTexture { return nil; }

- (BOOL) isOpaque {
    if (_node != nil || [imageMetadata(self) objectForKey: CIImageSourceOpaqueKey] != nil)
        return [[imageMetadata(self) objectForKey: CIImageSourceOpaqueKey] boolValue];
    if (_cgImage == NULL || CGImageIsMask(_cgImage))
        return NO;
    CGImageAlphaInfo alpha = CGImageGetAlphaInfo(_cgImage);
    return alpha == kCGImageAlphaNone || alpha == kCGImageAlphaNoneSkipFirst || alpha == kCGImageAlphaNoneSkipLast;
}

- (float) contentAverageLightLevel {
    return [[imageMetadata(self) objectForKey: kCIImageContentAverageLightLevel] floatValue];
}

- (float) contentHeadroom {
    NSNumber *headroom = [imageMetadata(self) objectForKey: kCIImageContentHeadroom];
    if (headroom != nil)
        return [headroom floatValue];
    return ownHeadroom(self);
}

// A level below 0 and a headroom below 1 are kept as 0, which says that it is not known (macOS 26.7.3).
- (CIImage *) imageBySettingContentAverageLightLevel: (float) level {
    return [self _imageByChangingMetadata: [NSDictionary dictionaryWithObject: [NSNumber numberWithFloat: level >= 0 ? level : 0]
        forKey: kCIImageContentAverageLightLevel]];
}

- (CIImage *) imageBySettingContentHeadroom: (float) headroom {
    return [self _imageByChangingMetadata: [NSDictionary dictionaryWithObject: [NSNumber numberWithFloat: headroom >= 1 ? headroom : 0]
        forKey: kCIImageContentHeadroom]];
}

- (NSArray *) autoAdjustmentFilters {
    return [self autoAdjustmentFiltersWithOptions: nil];
}

- (NSArray *) autoAdjustmentFiltersWithOptions: (NSDictionary *) options {
    // No enhancement analysis or feature detection is available to select corrections.
    return [NSArray array];
}

- (CIFilterShape *) definition {
    return [CIFilterShape shapeWithRect: [self extent]];
}

- (CGRect) regionOfInterestForImage: (CIImage *) image inRect: (CGRect) rect {
    CGRect drawn = CGRectIntersection([self extent], rect);
    if (image == nil || CGRectIsEmpty(drawn))
        return CGRectNull;
    // Which part of an input a computed image needs is not known here: it may need all of it. An image that is no
    // input gets the same answer, although nothing of it is needed.
    return image == self ? drawn : [image extent];
}

- (CIImage *) imageByClampingToRect: (CGRect) rect {
    if (CGRectIsInfinite(rect))
        return self;
    if (CGRectIsNull(rect) || CGRectIsEmpty(rect) || CGRectIsEmpty(CGRectIntersection([self extent], rect)))
        return [CIImage emptyImage];
    // The edges are those of the whole pixels around the rectangle. Where it goes beyond the image they are clear.
    CIImage *result = imageWithNode([[self _node] nodeByClampingToRect: CGRectIntegral(rect)]);
    inheritMetadata(result, self, YES);
    return result;
}

- (CIImage *) _imageByMatchingColorSpace: (CGColorSpaceRef) colorSpace toWorkingSpace: (BOOL) toWorking {
    CIImageNode *node = [self _node];
    if (node == nil || colorSpace == NULL)
        return self;
    CGColorSpaceModel model = CGColorSpaceGetModel(colorSpace);
    if (model != kCGColorSpaceModelRGB && model != kCGColorSpaceModelMonochrome)
        return nil;
    CGColorSpaceRef working = CGColorSpaceCreateWithName(kCGColorSpaceExtendedLinearSRGB);
    if (working == NULL)
        return nil;
    CIImage *result = imageWithNode([node nodeByMatchingColorSpace: toWorking ? colorSpace : working
                                                      toColorSpace: toWorking ? working : colorSpace]);
    CGColorSpaceRelease(working);
    inheritMetadata(result, self, NO);
    return result;
}

- (CIImage *) imageByColorMatchingColorSpaceToWorkingSpace: (CGColorSpaceRef) colorSpace {
    return [self _imageByMatchingColorSpace: colorSpace toWorkingSpace: YES];
}

- (CIImage *) imageByColorMatchingWorkingSpaceToColorSpace: (CGColorSpaceRef) colorSpace {
    return [self _imageByMatchingColorSpace: colorSpace toWorkingSpace: NO];
}

/* CIE 1976 L*a*b* with the white point D50, from linear sRGB by way of the usual matrix (chromatic adaptation after
   Bradford). The components multiplied with the alpha are converted, not the straight ones: black-box observation on
   macOS 26.7.3. Test: coreimage_image_color_apis ("lab"). */
static const double whiteX = 0.96422, whiteZ = 0.82521;

static double labCurve(double t)
{
    return t > 216.0 / 24389 ? cbrt(t) : (24389.0 / 27 * t + 16) / 116;
}

static double labCurveInverse(double f)
{
    return f > 6.0 / 29 ? f * f * f : (116 * f - 16) * 27 / 24389;
}

static void convertToLab(CIPixel *pixels, long count, const void *context)
{
    for (long i = 0; i < count; i++) {
        double r = pixels[i].r, g = pixels[i].g, b = pixels[i].b;
        double x = labCurve((0.4360747 * r + 0.3850649 * g + 0.1430804 * b) / whiteX);
        double y = labCurve(0.2225045 * r + 0.7168786 * g + 0.0606169 * b);
        double z = labCurve((0.0139322 * r + 0.0971045 * g + 0.7141733 * b) / whiteZ);
        pixels[i].r = 116 * y - 16;
        pixels[i].g = 500 * (x - y);
        pixels[i].b = 200 * (y - z);
    }
}

static void convertFromLab(CIPixel *pixels, long count, const void *context)
{
    for (long i = 0; i < count; i++) {
        double fy = (pixels[i].r + 16) / 116;
        double x = whiteX * labCurveInverse(fy + pixels[i].g / 500), y = labCurveInverse(fy);
        double z = whiteZ * labCurveInverse(fy - pixels[i].b / 200);
        pixels[i].r = 3.1338561 * x - 1.6168667 * y - 0.4906146 * z;
        pixels[i].g = -0.9787684 * x + 1.9161415 * y + 0.0334540 * z;
        pixels[i].b = 0.0719453 * x - 0.2289914 * y + 1.4052427 * z;
    }
}

- (CIImage *) _imageByMappingPixels: (CIPixelFunction) function {
    CIImageNode *node = [self _node];
    if (node == nil)
        return self;
    CIImage *result = imageWithNode([node nodeByMappingPixels: function context: nil]);
    inheritMetadata(result, self, NO);
    return result;
}

- (CIImage *) imageByConvertingLabToWorkingSpace {
    return [self _imageByMappingPixels: convertFromLab];
}

- (CIImage *) imageByConvertingWorkingSpaceToLab {
    return [self _imageByMappingPixels: convertToLab];
}

// The CPU renderer does not use a graph optimizer or intermediate texture cache.
- (CIImage *) imageByInsertingIntermediate { return [self imageByInsertingIntermediate: YES]; }
- (CIImage *) imageByInsertingIntermediate: (BOOL) cache { return self; }
- (CIImage *) imageByInsertingTiledIntermediate { return self; }

- (CIImage *) imageByApplyingGainMap: (CIImage *) gainMap {
    return [self imageByApplyingGainMap: gainMap headroom: [gainMap contentHeadroom]];
}

- (CIImage *) imageByApplyingGainMap: (CIImage *) gainMap headroom: (float) headroom {
    // The renderer does not decode HDR gain map metadata.
    return nil;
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
