/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-or-later */
#import "VNImageInput.h"

#import <CoreGraphics/CoreGraphics.h>
#import <CoreImage/CIContext.h>
#import <CoreImage/CIImage.h>
#import <CoreVideo/CVImageBuffer.h>
#import <ImageIO/CGImageSource.h>
#import <math.h>

enum { VNMaxSourceSide = 16384, VNMaxStagingSide = 2 * VNMaxMaskSide };

static BOOL validSize(double width, double height)
{
    return width > 0 && height > 0 && width <= VNMaxSourceSide && height <= VNMaxSourceSide;
}

static CGContextRef createStagingBitmap(double originalWidth, double originalHeight, VNImagePixels *pixels)
{
    double scale = fmin(1, VNMaxStagingSide / fmax(originalWidth, originalHeight));
    size_t width = fmax(1, fmin(floor(originalWidth), floor(originalWidth * scale + 0.5)));
    size_t height = fmax(1, fmin(floor(originalHeight), floor(originalHeight * scale + 0.5)));
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    if (!space)
        return NULL;
    size_t stride = width * 4;
    uint8_t *data = calloc(height, stride);
    CGContextRef context = data ? CGBitmapContextCreate(data, width, height, 8, stride, space,
        kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big) : NULL;
    CGColorSpaceRelease(space);
    if (!context) {
        free(data);
        return NULL;
    }
    if (scale < 1)
        CGContextSetInterpolationQuality(context, kCGInterpolationHigh);
    pixels->owned = data;
    pixels->view = (VNImageView){.base = data, .width = width, .height = height, .stride = stride,
        .format = VNImageRGBA};
    return context;
}

static BOOL renderImage(CGImageRef image, VNImagePixels *pixels)
{
    if (!image)
        return NO;
    size_t width = CGImageGetWidth(image), height = CGImageGetHeight(image);
    if (!validSize(width, height))
        return NO;
    if (!pixels->originalWidth) {
        pixels->originalWidth = width;
        pixels->originalHeight = height;
    }
    CGContextRef context = createStagingBitmap(width, height, pixels);
    if (!context)
        return NO;
    CGContextDrawImage(context, CGRectMake(0, 0, pixels->view.width, pixels->view.height), image);
    CGContextRelease(context);
    return YES;
}

static BOOL renderCIImage(CIContext *context, CIImage *image, VNImagePixels *pixels)
{
    CGRect extent = [image extent];
    if (!validSize(extent.size.width, extent.size.height) ||
            !isfinite(CGRectGetMinX(extent)) || !isfinite(CGRectGetMinY(extent)) ||
            !isfinite(CGRectGetMaxX(extent)) || !isfinite(CGRectGetMaxY(extent)))
        return NO;
    if (!pixels->originalWidth) {
        pixels->originalWidth = extent.size.width;
        pixels->originalHeight = extent.size.height;
    }

    if (extent.size.width <= VNMaxStagingSide && extent.size.height <= VNMaxStagingSide) {
        CGImageRef rendered = [context createCGImage: image fromRect: extent];
        BOOL result = renderImage(rendered, pixels);
        if (rendered)
            CGImageRelease(rendered);
        return result;
    }

    CGContextRef staging = createStagingBitmap(extent.size.width, extent.size.height, pixels);
    if (!staging)
        return NO;

    // Render bounded source tiles through CIContext. Sample beyond tile edges so
    // high interpolation has neighboring pixels when drawing the clipped tile.
    const size_t width = pixels->view.width, height = pixels->view.height;
    const double sx = extent.size.width / width, sy = extent.size.height / height;
    const size_t tile = 256;
    const CGRect bounds = CGRectIntegral(extent);
    BOOL result = YES;
    for (size_t y = 0; y < height && result; y += tile)
        for (size_t x = 0; x < width; x += tile) {
            CGRect target = CGRectMake(x, y, fmin(tile, width - x), fmin(tile, height - y));
            CGRect crop = CGRectMake(extent.origin.x + x * sx, extent.origin.y + y * sy,
                target.size.width * sx, target.size.height * sy);
            crop = CGRectIntersection(bounds, CGRectIntegral(CGRectInset(crop, -16, -16)));
            CGImageRef rendered = [context createCGImage: image fromRect: crop];
            if (!rendered) {
                result = NO;
                break;
            }
            CGContextSaveGState(staging);
            CGContextClipToRect(staging, target);
            CGContextDrawImage(staging, CGRectMake((crop.origin.x - extent.origin.x) / sx,
                (crop.origin.y - extent.origin.y) / sy, crop.size.width / sx, crop.size.height / sy),
                rendered);
            CGContextRestoreGState(staging);
            CGImageRelease(rendered);
        }
    CGContextRelease(staging);
    return result;
}

void VNReleaseImagePixels(VNImagePixels *pixels)
{
    free(pixels->owned);
    if (pixels->locked)
        CVPixelBufferUnlockBaseAddress(pixels->locked, kCVPixelBufferLock_ReadOnly);
}

static BOOL readPixelBuffer(CVPixelBufferRef buffer, VNImagePixels *pixels)
{
    if (CVPixelBufferLockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess)
        return NO;
    pixels->locked = buffer;
    VNImageView *view = &pixels->view;
    view->width = CVPixelBufferGetWidth(buffer);
    view->height = CVPixelBufferGetHeight(buffer);
    pixels->originalWidth = view->width;
    pixels->originalHeight = view->height;
    if (!view->width || !view->height)
        return NO;
    OSType format = CVPixelBufferGetPixelFormatType(buffer);
    if (format == kCVPixelFormatType_32BGRA) {
        view->format = VNImageBGRA;
        view->base = CVPixelBufferGetBaseAddress(buffer);
        view->stride = CVPixelBufferGetBytesPerRow(buffer);
        return view->base && view->width <= SIZE_MAX / 4 && view->stride >= view->width * 4 &&
            view->stride <= SIZE_MAX / view->height;
    }
    view->format = format == kCVPixelFormatType_420YpCbCr8BiPlanarFullRange ? VNImage420Full : VNImage420Video;
    size_t cw = view->width / 2 + view->width % 2, ch = view->height / 2 + view->height % 2;
    if (cw > SIZE_MAX / 2 || CVPixelBufferGetPlaneCount(buffer) != 2 ||
        CVPixelBufferGetWidthOfPlane(buffer, 0) < view->width ||
        CVPixelBufferGetHeightOfPlane(buffer, 0) < view->height ||
        CVPixelBufferGetWidthOfPlane(buffer, 1) < cw || CVPixelBufferGetHeightOfPlane(buffer, 1) < ch)
        return NO;
    view->base = CVPixelBufferGetBaseAddressOfPlane(buffer, 0);
    view->stride = CVPixelBufferGetBytesPerRowOfPlane(buffer, 0);
    view->chroma = CVPixelBufferGetBaseAddressOfPlane(buffer, 1);
    view->chromaStride = CVPixelBufferGetBytesPerRowOfPlane(buffer, 1);

    // GUESS: use BT.601 for absent or unrecognized YCbCr matrices.
    view->kr = 0.299f;
    view->kb = 0.114f;
    id matrix = (id)CVBufferGetAttachment(buffer, kCVImageBufferYCbCrMatrixKey, NULL);
    if ([matrix isEqual: (id)kCVImageBufferYCbCrMatrix_ITU_R_709_2]) {
        view->kr = 0.2126f;
        view->kb = 0.0722f;
    } else if ([matrix isEqual: (id)kCVImageBufferYCbCrMatrix_ITU_R_2020]) {
        view->kr = 0.2627f;
        view->kb = 0.0593f;
    } else if ([matrix isEqual: (id)kCVImageBufferYCbCrMatrix_SMPTE_240M_1995]) {
        view->kr = 0.212f;
        view->kb = 0.087f;
    }
    return view->base && view->chroma && view->stride >= view->width && view->chromaStride >= cw * 2 &&
        view->stride <= SIZE_MAX / view->height && view->chromaStride <= SIZE_MAX / ch;
}

static NSInteger metadataOrientation(id properties)
{
    if (![properties isKindOfClass: [NSDictionary class]])
        return VNImplicitOrientation;
    id value = [properties objectForKey: (id)kCGImagePropertyOrientation];
    NSInteger orientation = [value isKindOfClass: [NSNumber class]] ? [value integerValue] : VNImplicitOrientation;
    return orientation >= 1 && orientation <= 8 ? orientation : VNImplicitOrientation;
}

@implementation VNImageInput

- (instancetype)initWithKind:(VNImageInputKind)kind input:(const void *)input
    orientation:(int64_t)orientation options:(NSDictionary *)options depth:(id)depth
{
    if ((self = [super init])) {
        _kind = kind;
        _orientation = orientation;
        _options = [options copy];
        _depth = [depth retain];
        switch (kind) {
        case VNInputCGImage:
        case VNInputPixelBuffer:
        case VNInputSampleBuffer:
            _input = input ? CFRetain(input) : NULL;
            break;
        case VNInputData:
        case VNInputURL:
            _input = [(id)input copy];
            break;
        case VNInputCIImage:
            _input = [(id)input retain];
            break;
        }
    }
    return self;
}

- (void)dealloc
{
    if (_input) {
        switch (_kind) {
        case VNInputCGImage:
        case VNInputPixelBuffer:
        case VNInputSampleBuffer:
            CFRelease(_input);
            break;
        default:
            [(id)_input release];
            break;
        }
    }
    [_options release];
    [_depth release];
    [super dealloc];
}

- (BOOL)readPixels:(VNImagePixels *)pixels
{
    if (!_input)
        return NO;
    int64_t orientation = _orientation;
    if (orientation == VNImplicitOrientation)
        orientation = metadataOrientation([_options objectForKey: VNImageOptionProperties]);
    if (orientation != VNImplicitOrientation && (orientation < 1 || orientation > 8))
        return NO;

    CVPixelBufferRef buffer = NULL;
    CGImageRef image = NULL;
    CIImage *ciImage = nil;
    switch (_kind) {
    case VNInputCGImage:
        image = CGImageRetain((CGImageRef)_input);
        break;
    case VNInputSampleBuffer: {
        CMSampleBufferRef sample = (CMSampleBufferRef)_input;
        CFTypeRef candidate = CMSampleBufferGetImageBuffer(sample);
        if (candidate && CFGetTypeID(candidate) == CVPixelBufferGetTypeID())
            buffer = (CVPixelBufferRef)candidate;
        break;
    }
    case VNInputPixelBuffer:
        buffer = (CVPixelBufferRef)_input;
        break;
    case VNInputCIImage:
        ciImage = (CIImage *)_input;
        if (orientation == VNImplicitOrientation && [ciImage respondsToSelector: @selector(properties)])
            orientation = metadataOrientation([ciImage performSelector: @selector(properties)]);
        break;
    case VNInputData:
    case VNInputURL: {
        CGImageSourceRef source = _kind == VNInputData
            ? CGImageSourceCreateWithData((CFDataRef)_input, NULL)
            : CGImageSourceCreateWithURL((CFURLRef)_input, NULL);
        if (source) {
            CFDictionaryRef properties = CGImageSourceCopyPropertiesAtIndex(source, 0, NULL);
            if (orientation == VNImplicitOrientation)
                orientation = metadataOrientation((id)properties);
            NSNumber *w = [(NSDictionary *)properties objectForKey: (id)kCGImagePropertyPixelWidth];
            NSNumber *h = [(NSDictionary *)properties objectForKey: (id)kCGImagePropertyPixelHeight];
            uint64_t width = [w unsignedLongLongValue], height = [h unsignedLongLongValue];
            BOOL fits = !w || !h || validSize(width, height);
            if (properties)
                CFRelease(properties);
            if (fits)
                image = CGImageSourceCreateImageAtIndex(source, 0, NULL);
            CFRelease(source);
        }
        break;
    }
    }
    pixels->orientation = orientation == VNImplicitOrientation ? kCGImagePropertyOrientationUp : orientation;
    if (buffer) {
        OSType format = CVPixelBufferGetPixelFormatType(buffer);
        if (format == kCVPixelFormatType_32BGRA || format == kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange ||
            format == kCVPixelFormatType_420YpCbCr8BiPlanarFullRange)
            return readPixelBuffer(buffer, pixels);
        pixels->originalWidth = CVPixelBufferGetWidth(buffer);
        pixels->originalHeight = CVPixelBufferGetHeight(buffer);
        if (validSize(pixels->originalWidth, pixels->originalHeight))
            ciImage = [CIImage imageWithCVPixelBuffer: buffer];
    }
    if (ciImage) {
        CIContext *context = [_options objectForKey: VNImageOptionCIContext];
        if (!context)
            context = [CIContext contextWithOptions: nil];
        return [context isKindOfClass: [CIContext class]] && renderCIImage(context, ciImage, pixels);
    }
    BOOL result = renderImage(image, pixels);
    if (image)
        CGImageRelease(image);
    return result;
}

@end
