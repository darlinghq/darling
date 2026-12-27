/*
 * Copyright (c) 2011, 2012, The Iconfactory. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 *
 * 3. Neither the name of The Iconfactory nor the names of its contributors may
 *    be used to endorse or promote products derived from this software without
 *    specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE ICONFACTORY BE LIABLE FOR ANY DIRECT,
 * INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
 * BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
 * LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE
 * OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#import <Foundation/Foundation.h>
#import <UIKit/UIImage.h>
#include <CoreGraphics/CGBitmapContext.h>
#include <CoreGraphics/CGContext.h>
#import <Foundation/NSException.h>
#import <ImageIO/CGImageDestination.h>
#import "UIImageExtrasPrivate.h"
#include <math.h>

@interface UIImage ()
- (instancetype)_initWithCGImage:(CGImageRef)image scale:(CGFloat)scale orientation:(UIImageOrientation)orientation;
@end

UIImage *_UIKitImageWithPixels(CGImageRef pixels, CGFloat scale, UIImageOrientation orientation)
{
    return [[UIImage alloc] _initWithCGImage:pixels scale:scale orientation:orientation];
}

@implementation UIImage
// An image made with init has no pixels and a size of zero, like UIImage() in Swift.
// QUIRK: -init (UIImage() in Swift) makes an empty image: no CGImage, a size of zero, scale 1, the up
// orientation and the automatic rendering mode; images derived from it are empty and it has no PNG data.
// Not documented. Evidence: black-box observation in a Mac Catalyst process on macOS 26.7.3 (tier 2).
// Test: tests/src/uikit_image_empty.m
- (instancetype)init
{
    return [self _initWithCGImage:NULL scale:1 orientation:UIImageOrientationUp];
}
- (instancetype)initWithCGImage:(CGImageRef)image
{
    return [self initWithCGImage:image scale:1 orientation:UIImageOrientationUp];
}
- (instancetype)initWithCGImage:(CGImageRef)image scale:(CGFloat)scale orientation:(UIImageOrientation)orientation
{
    if (image == NULL)
        return nil;
    return [self _initWithCGImage:image scale:scale orientation:orientation];
}
// Also takes the NULL image of an empty image.
- (instancetype)_initWithCGImage:(CGImageRef)image scale:(CGFloat)scale orientation:(UIImageOrientation)orientation
{
    if (!isfinite(scale) || scale <= 0) {
        self = nil;
        [NSException raise:NSInvalidArgumentException format:@"Image scale must be finite and positive"];
    }
    switch (orientation) {
        case UIImageOrientationUp:
        case UIImageOrientationDown:
        case UIImageOrientationLeft:
        case UIImageOrientationRight:
        case UIImageOrientationUpMirrored:
        case UIImageOrientationDownMirrored:
        case UIImageOrientationLeftMirrored:
        case UIImageOrientationRightMirrored:
            break;
        default:
            self = nil;
            [NSException raise:NSInvalidArgumentException format:@"Unknown image orientation"];
    }
    if ((self = [super init])) {
        _CGImage = image != NULL ? CGImageRetain(image) : NULL;
        _scale = scale;
        _orientation = orientation;
    }
    return self;
}
+ (UIImage *)imageWithCGImage:(CGImageRef)image
{
    return [[self alloc] initWithCGImage:image];
}
+ (UIImage *)imageWithCGImage:(CGImageRef)image scale:(CGFloat)scale orientation:(UIImageOrientation)orientation
{
    return [[self alloc] initWithCGImage:image scale:scale orientation:orientation];
}
- (void)dealloc { if (_CGImage != NULL) CGImageRelease(_CGImage); }
- (CGImageRef)CGImage { return _CGImage; }
- (CGFloat)scale { return _scale; }
- (UIImageOrientation)imageOrientation { return _orientation; }
- (CGSize)size
{
    CGFloat width = CGImageGetWidth(_CGImage) / _scale;
    CGFloat height = CGImageGetHeight(_CGImage) / _scale;
    switch (_orientation) {
        case UIImageOrientationLeft:
        case UIImageOrientationRight:
        case UIImageOrientationLeftMirrored:
        case UIImageOrientationRightMirrored:
            return CGSizeMake(height, width);
        default:
            return CGSizeMake(width, height);
    }
}
- (id)copyWithZone:(NSZone *)zone { return self; }
@end

/* ImageIO's PNG encoder writes only 8-bit straight-alpha RGBA.  Other bitmaps,
 * such as the premultiplied ones a renderer makes, are redrawn into that
 * layout first. */
static CGImageRef createStraightRGBA(CGImageRef source)
{
    if (CGImageGetBitsPerComponent(source) == 8 && CGImageGetBitsPerPixel(source) == 32 &&
        CGImageGetAlphaInfo(source) == kCGImageAlphaLast &&
        (CGImageGetBitmapInfo(source) & kCGBitmapByteOrderMask) == kCGBitmapByteOrder32Big &&
        CGColorSpaceGetModel(CGImageGetColorSpace(source)) == kCGColorSpaceModelRGB)
        return CGImageRetain(source);

    size_t width = CGImageGetWidth(source), height = CGImageGetHeight(source);
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(NULL, width, height, 8, width * 4, space,
                                                 kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    CGImageRef result = NULL;
    if (context != NULL) {
        CGContextDrawImage(context, CGRectMake(0, 0, width, height), source);
        uint8_t *pixels = CGBitmapContextGetData(context);
        for (size_t i = 0; i < width * height; i++) {
            uint8_t *p = pixels + i * 4;
            if (p[3] != 0 && p[3] != 255) {
                p[0] = (uint8_t)MIN(255, (p[0] * 255 + p[3] / 2) / p[3]);
                p[1] = (uint8_t)MIN(255, (p[1] * 255 + p[3] / 2) / p[3]);
                p[2] = (uint8_t)MIN(255, (p[2] * 255 + p[3] / 2) / p[3]);
            }
        }
        CFDataRef data = CFDataCreate(NULL, pixels, width * height * 4);
        CGDataProviderRef provider = data != NULL ? CGDataProviderCreateWithCFData(data) : NULL;
        if (provider != NULL) {
            result = CGImageCreate(width, height, 8, 32, width * 4, space,
                                   kCGImageAlphaLast | kCGBitmapByteOrder32Big, provider, NULL, false,
                                   kCGRenderingIntentDefault);
            CGDataProviderRelease(provider);
        }
        if (data != NULL)
            CFRelease(data);
        CGContextRelease(context);
    }
    CGColorSpaceRelease(space);
    return result;
}

static NSData *encodedImage(UIImage *image, CFStringRef type, NSDictionary *properties)
{
    if (image.CGImage == NULL || image.imageOrientation != UIImageOrientationUp)
        return nil;
    CGImageRef bitmap = createStraightRGBA(image.CGImage);
    if (bitmap == NULL)
        return nil;
    CFMutableDataRef data = CFDataCreateMutable(NULL, 0);
    if (data == NULL) {
        CGImageRelease(bitmap);
        return nil;
    }
    CGImageDestinationRef destination = CGImageDestinationCreateWithData(data, type, 1, NULL);
    if (destination == NULL) {
        CGImageRelease(bitmap);
        CFRelease(data);
        return nil;
    }
    BOOL success;
    @try {
        CGImageDestinationAddImage(destination, bitmap, (__bridge CFDictionaryRef)properties);
        success = CGImageDestinationFinalize(destination);
    } @catch (NSException *exception) {
        CGImageRelease(bitmap);
        CFRelease(destination);
        CFRelease(data);
        return nil;
    }
    CGImageRelease(bitmap);
    CFRelease(destination);
    if (!success || CFDataGetLength(data) == 0) {
        CFRelease(data);
        return nil;
    }
    return CFBridgingRelease(data);
}

NSData *UIImagePNGRepresentation(UIImage *image)
{
    return encodedImage(image, CFSTR("public.png"), nil);
}

/* nil when ImageIO has no JPEG encoder. */
NSData *UIImageJPEGRepresentation(UIImage *image, CGFloat compressionQuality)
{
    CGFloat quality = MAX(0, MIN(1, compressionQuality));
    return encodedImage(image, CFSTR("public.jpeg"),
                        @{(__bridge NSString *)kCGImageDestinationLossyCompressionQuality : @(quality)});
}
