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

@implementation CIContext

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
    CGImageRef source = [image CGImage];
    if (source == NULL) {
        return NULL;
    }
    CGRect extent = [image extent];
    CGRect area = CGRectIntersection(CGRectIntegral(rect), extent);
    if (CGRectIsNull(area) || CGRectIsEmpty(area)) {
        return NULL;
    }
    // A CGImage has its origin at the top left, a CIImage at the bottom left.
    CGRect top = CGRectMake(area.origin.x - extent.origin.x, CGRectGetMaxY(extent) - CGRectGetMaxY(area),
                            area.size.width, area.size.height);
    return CGImageCreateWithImageInRect(source, top);
}

// The extent's origin goes to the buffer's origin; a 32BGRA buffer is the only format supported.
- (void) render: (CIImage *) image toCVPixelBuffer: (CVPixelBufferRef) buffer {
#if !defined(__ppc__)
    CGImageRef source = [image CGImage];
    if (source == NULL || buffer == NULL || CVPixelBufferGetPixelFormatType(buffer) != kCVPixelFormatType_32BGRA) {
        return;
    }
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CVPixelBufferLockBaseAddress(buffer, 0);
    CGContextRef context = CGBitmapContextCreate(CVPixelBufferGetBaseAddress(buffer), CVPixelBufferGetWidth(buffer),
        CVPixelBufferGetHeight(buffer), 8, CVPixelBufferGetBytesPerRow(buffer), space,
        kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
    if (context != NULL) {
        CGContextClearRect(context, CGRectMake(0, 0, CVPixelBufferGetWidth(buffer), CVPixelBufferGetHeight(buffer)));
        CGContextDrawImage(context, CGRectMake(0, 0, CGImageGetWidth(source), CGImageGetHeight(source)), source);
        CGContextRelease(context);
    }
    CVPixelBufferUnlockBaseAddress(buffer, 0);
    CGColorSpaceRelease(space);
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
