/*
 * Copyright (C) 2026 Lubos Dolezel
 * Contract measurements from the public Vision API on macOS 26.7.3.
 */

#import <CoreGraphics/CoreGraphics.h>
#import <CoreImage/CIContext.h>
#import <CoreImage/CIImage.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#import <ImageIO/ImageIO.h>
#import <IOSurface/IOSurface.h>
#import <Vision/VNError.h>
#import <Vision/VNGeneratePersonSegmentationRequest.h>
#import <Vision/VNImageRequestHandler.h>
#import <Vision/VNPixelBufferObservation.h>
#import <Vision/VNSequenceRequestHandler.h>
#include <mach-o/getsect.h>
#include <mach-o/ldsyms.h>

#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

static const uint8_t *portraitRGB;

static void check(BOOL condition, const char *description)
{
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", description);
        exit(1);
    }
}

static void displayPoint(unsigned orientation, double u, double v, double *x, double *y)
{
    switch (orientation) {
    case 1: *x = u; *y = v; break;
    case 2: *x = 1 - u; *y = v; break;
    case 3: *x = 1 - u; *y = 1 - v; break;
    case 4: *x = u; *y = 1 - v; break;
    case 5: *x = v; *y = u; break;
    case 6: *x = 1 - v; *y = u; break;
    case 7: *x = 1 - v; *y = 1 - u; break;
    case 8: *x = v; *y = 1 - u; break;
    }
}

static CGImageRef makeImage(unsigned width, unsigned height, unsigned orientation, int mode)
{
    NSMutableData *data = [NSMutableData dataWithLength: (size_t)width * height * 3];
    uint8_t *bytes = [data mutableBytes];
    for (unsigned y = 0; y < height; ++y)
        for (unsigned x = 0; x < width; ++x) {
            double u = (x + 0.5) / width, v = (y + 0.5) / height;
            double px = 0, py = 0;
            displayPoint(orientation, u, v, &px, &py);
            if (mode == 2 && px < 0.5 && py >= 0.5) {
                px *= 2;
                py = (py - 0.5) * 2;
            } else if (mode != 1) {
                continue;
            }
            const uint8_t *src = portraitRGB + ((unsigned)(py * 256) * 256 + (unsigned)(px * 256)) * 3;
            memcpy(bytes + ((size_t)y * width + x) * 3, src, 3);
        }
    CGDataProviderRef provider = CGDataProviderCreateWithCFData((CFDataRef)data);
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGImageRef image = CGImageCreate(width, height, 8, 24, width * 3, space,
        (CGBitmapInfo)kCGImageAlphaNone, provider, NULL, false, kCGRenderingIntentDefault);
    CGColorSpaceRelease(space);
    CGDataProviderRelease(provider);
    check(image != NULL, "create test image");
    return image;
}

static VNGeneratePersonSegmentationRequest *requestFor(VNGeneratePersonSegmentationRequestQualityLevel level)
{
    VNGeneratePersonSegmentationRequest *request = [[[VNGeneratePersonSegmentationRequest alloc] init] autorelease];
    request.qualityLevel = level;
    return request;
}

static CVPixelBufferRef observation(VNGeneratePersonSegmentationRequest *request, OSType format,
    size_t width, size_t height)
{
    check(request.results.count == 1, "one observation");
    VNPixelBufferObservation *result = request.results.firstObject;
    check([result isKindOfClass: [VNPixelBufferObservation class]], "pixel buffer observation");
    check(result.confidence == 1 && result.featureName == nil, "confidence and feature name");
    CVPixelBufferRef buffer = result.pixelBuffer;
    check(buffer && CVPixelBufferGetIOSurface(buffer), "IOSurface-backed output");
    check(CVPixelBufferGetPixelFormatType(buffer) == format, "output format");
    check(CVPixelBufferGetWidth(buffer) == width && CVPixelBufferGetHeight(buffer) == height, "output dimensions");
    return buffer;
}

static void perform(VNImageRequestHandler *handler, VNGeneratePersonSegmentationRequest *request)
{
    NSError *error = nil;
    BOOL success = [handler performRequests: @[request] error: &error];
    if (!success)
        fprintf(stderr, "%s\n", error.description.UTF8String);
    check(success && error == nil && request.results != nil, "perform segmentation");
}

static float maskValue(const uint8_t *p, OSType format)
{
    if (format == kCVPixelFormatType_OneComponent8)
        return *p / 255.0f;
    if (format == kCVPixelFormatType_OneComponent16Half) {
        uint16_t bits;
        memcpy(&bits, p, sizeof(bits));
        unsigned exponent = (bits >> 10) & 31;
        unsigned fraction = bits & 1023;
        check(!(bits & 0x8000) && exponent < 31, "finite, nonnegative half");
        return exponent ? ldexpf((float)(1024 + fraction), (int)exponent - 25) : ldexpf((float)fraction, -24);
    }
    float value;
    memcpy(&value, p, sizeof(value));
    return value;
}

static void inspect(CVPixelBufferRef buffer, BOOL person, BOOL fast, BOOL soft)
{
    check(CVPixelBufferLockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly) == kCVReturnSuccess, "lock mask");
    OSType format = CVPixelBufferGetPixelFormatType(buffer);
    unsigned sample = format == kCVPixelFormatType_OneComponent8 ? 1 :
        (format == kCVPixelFormatType_OneComponent16Half ? 2 : 4);
    size_t width = CVPixelBufferGetWidth(buffer), height = CVPixelBufferGetHeight(buffer);
    size_t stride = CVPixelBufferGetBytesPerRow(buffer);
    const uint8_t *base = CVPixelBufferGetBaseAddress(buffer);
    check(base && stride >= width * sample, "readable mask");
    if (person) {
        check(maskValue(base + (size_t)(height * 0.40) * stride + (size_t)(width * 0.48) * sample, format)
            > 0.50f, "face is inside the mask");
        check(maskValue(base + width / 20 * sample, format) < 0.35f &&
            maskValue(base + (width - 1 - width / 20) * sample, format) < 0.35f, "upper corners are outside");
    }
    size_t intermediate = 0;
    for (size_t y = 0; y < height; ++y)
        for (size_t x = 0; x < width; ++x) {
            float value = maskValue(base + y * stride + x * sample, format);
            check(value >= 0 && value <= 1, "output range");
            if (!person)
                check(value <= 4.0f / 255, "empty picture has near-zero coverage");
            intermediate += value > 8.5f / 255 && value < 246.5f / 255;
        }
    if (fast)
        check(intermediate == 0, "fast mask is nearly binary");
    if (soft)
        check(intermediate > 10, "soft edge");
    CVPixelBufferUnlockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
}

static NSData *maskBytes(CVPixelBufferRef buffer)
{
    check(CVPixelBufferLockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly) == kCVReturnSuccess, "lock snapshot");
    size_t width = CVPixelBufferGetWidth(buffer), height = CVPixelBufferGetHeight(buffer);
    size_t stride = CVPixelBufferGetBytesPerRow(buffer);
    const uint8_t *base = CVPixelBufferGetBaseAddress(buffer);
    NSMutableData *packed = [NSMutableData dataWithLength: width * height];
    uint8_t *dst = [packed mutableBytes];
    for (size_t y = 0; y < height; ++y)
        memcpy(dst + y * width, base + y * stride, width);
    CVPixelBufferUnlockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
    return packed;
}

static double difference(NSData *left, NSData *right)
{
    check(left.length == right.length, "same mask sample count");
    const uint8_t *a = left.bytes, *b = right.bytes;
    double sum = 0;
    for (size_t i = 0; i < left.length; ++i)
        sum += abs(a[i] - b[i]);
    return sum / (left.length * 255);
}

static void testFloatBufferLayouts(void)
{
    const OSType formats[] = {kCVPixelFormatType_OneComponent16Half, kCVPixelFormatType_OneComponent32Float};
    for (unsigned i = 0; i < 2; ++i) {
        size_t element = i == 0 ? 2 : 4;
        for (unsigned withSurface = 0; withSurface < 2; ++withSurface) {
            NSMutableDictionary *attributes = [NSMutableDictionary dictionaryWithObject: @64
                forKey: (id)kCVPixelBufferBytesPerRowAlignmentKey];
            if (withSurface)
                [attributes setObject: @{} forKey: (id)kCVPixelBufferIOSurfacePropertiesKey];
            CVPixelBufferRef buffer = NULL;
            check(CVPixelBufferCreate(NULL, 19, 7, formats[i], (CFDictionaryRef)attributes, &buffer)
                == kCVReturnSuccess, "create single-component floating-point buffer");
            check(!CVPixelBufferIsPlanar(buffer) && CVPixelBufferGetWidth(buffer) == 19 &&
                CVPixelBufferGetHeight(buffer) == 7 && CVPixelBufferGetPixelFormatType(buffer) == formats[i],
                "float buffer geometry and format");
            size_t stride = CVPixelBufferGetBytesPerRow(buffer);
            check(stride >= 19 * element && stride % 64 == 0, "float buffer row stride");
            IOSurfaceRef surface = CVPixelBufferGetIOSurface(buffer);
            if (withSurface)
                check(surface && IOSurfaceGetBytesPerElement(surface) == element &&
                    IOSurfaceGetBytesPerRow(surface) == stride, "float IOSurface layout");
            check(CVPixelBufferLockBaseAddress(buffer, 0) == kCVReturnSuccess, "lock float buffer");
            uint8_t *base = CVPixelBufferGetBaseAddress(buffer);
            check(base != NULL, "float buffer storage");
            memset(base + 18 * element, 0x11, element);
            memset(base + stride, 0x22, element);
            memset(base + 6 * stride + 18 * element, 0x33, element);
            check(base[18 * element + element - 1] == 0x11 &&
                base[stride + element - 1] == 0x22 &&
                base[6 * stride + 19 * element - 1] == 0x33, "float rows do not overlap");
            CVPixelBufferUnlockBaseAddress(buffer, 0);
            CVPixelBufferRelease(buffer);
        }
    }
}

static void testLevels(void)
{
    VNGeneratePersonSegmentationRequest *request = [[[VNGeneratePersonSegmentationRequest alloc] init] autorelease];
    check(request.qualityLevel == VNGeneratePersonSegmentationRequestQualityLevelAccurate &&
        request.outputPixelFormat == kCVPixelFormatType_OneComponent8 && request.revision == 1,
        "accuracy, format and revision defaults");
    check([VNGeneratePersonSegmentationRequest.supportedRevisions isEqual: [NSIndexSet indexSetWithIndex: 1]] &&
        request.minimumLatencyFrameCount == 1 && CMTimeCompare(request.frameAnalysisSpacing, kCMTimeZero) == 0 &&
        request.frameAnalysisSpacing.timescale == 1, "supported revision and frame defaults");
    NSArray *expected = @[@(kCVPixelFormatType_OneComponent32Float), @(kCVPixelFormatType_OneComponent16Half),
        @(kCVPixelFormatType_OneComponent8)];
    check([[request supportedOutputPixelFormatsAndReturnError: NULL] isEqualToArray: expected], "format enumeration order");

    static const unsigned grids[][2] = {{2016, 1512}, {512, 384}, {256, 192}};
    static const unsigned shapes[][2] = {{640, 360}, {360, 640}, {256, 256}};
    for (unsigned shape = 0; shape < 3; ++shape) {
        CGImageRef image = makeImage(shapes[shape][0], shapes[shape][1], 1, 1);
        VNImageRequestHandler *handler = [[[VNImageRequestHandler alloc] initWithCGImage: image options: @{}] autorelease];
        CGImageRelease(image);
        for (unsigned level = 0; level < 3; ++level) {
            request.qualityLevel = level;
            BOOL portrait = shape == 1 || (shape == 2 && level == 2);
            perform(handler, request);
            CVPixelBufferRef mask = observation(request, kCVPixelFormatType_OneComponent8,
                grids[level][portrait ? 1 : 0], grids[level][portrait ? 0 : 1]);
            if (shape == 2)
                inspect(mask, YES, level == 2, level != 2);
        }
    }

    CGImageRef image = makeImage(256, 256, 1, 1);
    VNImageRequestHandler *handler = [[[VNImageRequestHandler alloc] initWithCGImage: image options: @{}] autorelease];
    CGImageRelease(image);
    request.qualityLevel = VNGeneratePersonSegmentationRequestQualityLevelBalanced;
    for (NSNumber *fourcc in expected) {
        request.outputPixelFormat = fourcc.unsignedIntValue;
        perform(handler, request);
        inspect(observation(request, request.outputPixelFormat, 512, 384), YES, NO, YES);
    }
    request.outputPixelFormat = kCVPixelFormatType_32BGRA;
    NSError *error = nil;
    check(![handler performRequests: @[request] error: &error] && error.code == VNErrorInternalError &&
        [error.domain isEqualToString: VNErrorDomain] && request.results == nil, "wrong format fails at perform time");
}

static void testOrientationAndROI(void)
{
    VNGeneratePersonSegmentationRequest *request = requestFor(VNGeneratePersonSegmentationRequestQualityLevelBalanced);
    CGImageRef raw = makeImage(640, 360, 1, 1);
    NSData *original = nil;
    for (unsigned orientation = 1; orientation <= 8; ++orientation) {
        VNImageRequestHandler *handler = [[VNImageRequestHandler alloc] initWithCGImage: raw orientation: orientation options: @{}];
        perform(handler, request);
        BOOL swapped = orientation >= 5;
        observation(request, kCVPixelFormatType_OneComponent8, swapped ? 384 : 512, swapped ? 512 : 384);
        [handler release];

        // Rotate or reflect storage inversely, so every orientation describes the same upright picture.
        CGImageRef equivalent = makeImage(swapped ? 360 : 640, swapped ? 640 : 360, orientation, 1);
        handler = [[VNImageRequestHandler alloc] initWithCGImage: equivalent orientation: orientation options: @{}];
        CGImageRelease(equivalent);
        perform(handler, request);
        NSData *bytes = maskBytes(observation(request, kCVPixelFormatType_OneComponent8, 512, 384));
        if (original)
            check(difference(original, bytes) < 0.08, "all eight encodings give the same upright mask");
        else
            original = bytes;
        [handler release];
    }
    CGImageRelease(raw);

    CGImageRef inset = makeImage(512, 512, 1, 2);
    VNImageRequestHandler *handler = [[VNImageRequestHandler alloc] initWithCGImage: inset options: @{}];
    CGImageRelease(inset);
    request.regionOfInterest = CGRectMake(0, 0, 0.5, 0.5);
    perform(handler, request);
    inspect(observation(request, kCVPixelFormatType_OneComponent8, 512, 384), YES, NO, YES);
    request.regionOfInterest = CGRectMake(0.5, 0.5, 0.5, 0.5);
    perform(handler, request);
    inspect(observation(request, kCVPixelFormatType_OneComponent8, 512, 384), NO, NO, NO);
    [handler release];
}

static uint8_t byteValue(double value)
{
    return (uint8_t)lrint(fmin(255, fmax(value, 0)));
}

static CVPixelBufferRef makePixelBuffer(OSType format)
{
    const unsigned size = 256;
    CVPixelBufferRef buffer = NULL;
    NSDictionary *attributes = @{ (id)kCVPixelBufferBytesPerRowAlignmentKey: @2048 };
    check(CVPixelBufferCreate(NULL, size, size, format, (CFDictionaryRef)attributes, &buffer)
        == kCVReturnSuccess, "create padded pixel input");
    check(CVPixelBufferLockBaseAddress(buffer, 0) == kCVReturnSuccess, "lock pixel input");
    if (format == kCVPixelFormatType_32BGRA) {
        size_t stride = CVPixelBufferGetBytesPerRow(buffer);
        uint8_t *base = CVPixelBufferGetBaseAddress(buffer);
        check(stride > size * 4 && base, "padded BGRA stride");
        for (unsigned y = 0; y < size; ++y)
            for (unsigned x = 0; x < size; ++x) {
                const uint8_t *p = portraitRGB + (y * size + x) * 3;
                uint8_t *out = base + y * stride + x * 4;
                out[0] = p[2];
                out[1] = p[1];
                out[2] = p[0];
                out[3] = 255;
            }
    } else {
        BOOL full = format == kCVPixelFormatType_420YpCbCr8BiPlanarFullRange;
        size_t lumaStride = CVPixelBufferGetBytesPerRowOfPlane(buffer, 0);
        size_t chromaStride = CVPixelBufferGetBytesPerRowOfPlane(buffer, 1);
        uint8_t *luma = CVPixelBufferGetBaseAddressOfPlane(buffer, 0);
        uint8_t *chroma = CVPixelBufferGetBaseAddressOfPlane(buffer, 1);
        check(lumaStride > size && chromaStride > size && luma && chroma, "padded YCbCr strides");
        const double kr = full ? 0.2126 : 0.299, kb = full ? 0.0722 : 0.114;
        for (unsigned y = 0; y < size; ++y)
            for (unsigned x = 0; x < size; ++x) {
                const uint8_t *p = portraitRGB + (y * size + x) * 3;
                double Y = (kr * p[0] + (1 - kr - kb) * p[1] + kb * p[2]) / 255;
                luma[y * lumaStride + x] = byteValue((full ? 0 : 16) + (full ? 255 : 219) * Y);
                if (y % 2 == 0 && x % 2 == 0) {
                    uint8_t *uv = chroma + y / 2 * chromaStride + x;
                    uv[0] = byteValue(128 + (p[2] / 255.0 - Y) * (full ? 255 : 224) / (2 * (1 - kb)));
                    uv[1] = byteValue(128 + (p[0] / 255.0 - Y) * (full ? 255 : 224) / (2 * (1 - kr)));
                }
            }
        CVBufferSetAttachment(buffer, kCVImageBufferYCbCrMatrixKey,
            full ? kCVImageBufferYCbCrMatrix_ITU_R_709_2 : kCVImageBufferYCbCrMatrix_ITU_R_601_4,
            kCVAttachmentMode_ShouldPropagate);
    }
    CVPixelBufferUnlockBaseAddress(buffer, 0);
    return buffer;
}

static void testInputForms(void)
{
    VNGeneratePersonSegmentationRequest *request = requestFor(VNGeneratePersonSegmentationRequestQualityLevelBalanced);
    const OSType formats[] = {kCVPixelFormatType_32BGRA, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange,
        kCVPixelFormatType_420YpCbCr8BiPlanarFullRange};
    NSData *baseline = nil;
    for (unsigned i = 0; i < 3; ++i) {
        CVPixelBufferRef buffer = makePixelBuffer(formats[i]);
        VNImageRequestHandler *handler = [[VNImageRequestHandler alloc] initWithCVPixelBuffer: buffer options: @{}];
        CVPixelBufferRelease(buffer);
        perform(handler, request);
        CVPixelBufferRef mask = observation(request, kCVPixelFormatType_OneComponent8, 512, 384);
        inspect(mask, YES, NO, YES);
        NSData *bytes = maskBytes(mask);
        if (baseline)
            check(difference(baseline, bytes) < 0.09, "padded YCbCr and BGRA give similar masks");
        else
            baseline = bytes;
        [handler release];
    }

    CVPixelBufferRef buffer = makePixelBuffer(kCVPixelFormatType_32BGRA);
    CMVideoFormatDescriptionRef description = NULL;
    CMSampleBufferRef sample = NULL;
    CMSampleTimingInfo timing = {kCMTimeInvalid, kCMTimeZero, kCMTimeInvalid};
    check(CMVideoFormatDescriptionCreateForImageBuffer(NULL, buffer, &description) == noErr &&
        CMSampleBufferCreateReadyWithImageBuffer(NULL, buffer, description, &timing, &sample) == noErr, "create sample input");
    VNImageRequestHandler *handler = [[VNImageRequestHandler alloc] initWithCMSampleBuffer: sample options: @{}];
    CFRelease(sample);
    CFRelease(description);
    CVPixelBufferRelease(buffer);
    perform(handler, request);
    check(difference(baseline, maskBytes(observation(request, kCVPixelFormatType_OneComponent8, 512, 384))) < 0.08,
        "retained sample buffer input");
    [handler release];

    CGImageRef image = makeImage(256, 256, 1, 1);
    CIImage *ci = [CIImage imageWithCGImage: image];
    handler = [[VNImageRequestHandler alloc] initWithCIImage: ci
        options: @{VNImageOptionCIContext: [CIContext contextWithOptions: nil]}];
    perform(handler, request);
    check(difference(baseline, maskBytes(observation(request, kCVPixelFormatType_OneComponent8, 512, 384))) < 0.08,
        "rendered CIImage input");
    [handler release];

    NSMutableData *data = [NSMutableData data];
    CGImageDestinationRef destination = CGImageDestinationCreateWithData((CFMutableDataRef)data, CFSTR("public.png"), 1, NULL);
    check(destination != NULL, "create data destination");
    CGImageDestinationAddImage(destination, image, NULL);
    check(CGImageDestinationFinalize(destination), "encode test image");
    CFRelease(destination);
    CGImageRelease(image);

    NSString *path = [NSTemporaryDirectory() stringByAppendingPathComponent: [[NSUUID UUID] UUIDString]];
    check([data writeToFile: path atomically: YES], "save image input for URL form");
    NSURL *url = [NSURL fileURLWithPath: path];
    handler = [[VNImageRequestHandler alloc] initWithURL: url options: @{}];
    perform(handler, request);
    check(difference(baseline, maskBytes(observation(request, kCVPixelFormatType_OneComponent8, 512, 384))) < 0.08,
        "URL input");
    [handler release];
    [[NSFileManager defaultManager] removeItemAtURL: url error: NULL];

    handler = [[VNImageRequestHandler alloc] initWithData: data options: @{}];
    [data setLength: 0];
    perform(handler, request);
    check(difference(baseline, maskBytes(observation(request, kCVPixelFormatType_OneComponent8, 512, 384))) < 0.08,
        "copied mutable data input");
    [handler release];
}

static void checkPortraitOnLeft(VNGeneratePersonSegmentationRequest *request)
{
    NSData *packed = maskBytes(observation(request, kCVPixelFormatType_OneComponent8, 512, 384));
    const uint8_t *bytes = packed.bytes;
    unsigned row = (unsigned)(384 * 0.43);
    check(bytes[row * 512 + (unsigned)(512 * 0.24)] > 127, "large photo: face in the left half");
    check(bytes[row * 512 + (unsigned)(512 * 0.76)] < 80, "large photo: right half is background");
}

static void testLargeInputs(CGImageRef portrait)
{
    @autoreleasepool {
        CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        CGContextRef context = CGBitmapContextCreate(NULL, 6000, 4000, 8, 0, space,
            kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
        CGColorSpaceRelease(space);
        check(context != NULL, "create 24 megapixel context");
        CGContextSetRGBFillColor(context, 0, 0, 0, 1);
        CGContextFillRect(context, CGRectMake(0, 0, 6000, 4000));
        CGContextDrawImage(context, CGRectMake(0, 500, 3000, 3000), portrait);
        CGImageRef large = CGBitmapContextCreateImage(context);
        CGContextRelease(context);
        check(large != NULL, "create 6000 by 4000 CGImage");
        VNGeneratePersonSegmentationRequest *request = requestFor(VNGeneratePersonSegmentationRequestQualityLevelBalanced);
        VNImageRequestHandler *handler = [[VNImageRequestHandler alloc] initWithCGImage: large options: @{}];
        perform(handler, request);
        checkPortraitOnLeft(request);
        [handler release];

        CIImage *ci = [CIImage imageWithCGImage: large];
        CGImageRelease(large);
        handler = [[VNImageRequestHandler alloc] initWithCIImage: ci
            options: @{VNImageOptionCIContext: [CIContext contextWithOptions: nil]}];
        perform(handler, request);
        checkPortraitOnLeft(request);
        [handler release];
    }

    @autoreleasepool {
        CVPixelBufferRef frame = NULL;
        NSDictionary *attributes = @{ (id)kCVPixelBufferBytesPerRowAlignmentKey: @256 };
        check(CVPixelBufferCreate(NULL, 8064, 6048, kCVPixelFormatType_420YpCbCr8BiPlanarFullRange,
            (CFDictionaryRef)attributes, &frame) == kCVReturnSuccess, "create 48 megapixel 420f input");
        check(CVPixelBufferLockBaseAddress(frame, 0) == kCVReturnSuccess, "lock 48 megapixel input");
        for (size_t plane = 0; plane < 2; ++plane) {
            uint8_t *base = CVPixelBufferGetBaseAddressOfPlane(frame, plane);
            size_t stride = CVPixelBufferGetBytesPerRowOfPlane(frame, plane);
            size_t rows = CVPixelBufferGetHeightOfPlane(frame, plane);
            check(base && stride >= 8064 && rows != 0, "48 megapixel plane layout");
            for (size_t y = 0; y < rows; ++y)
                memset(base + y * stride, plane == 0 ? 0 : 128, 8064);
        }
        CVPixelBufferUnlockBaseAddress(frame, 0);
        VNImageRequestHandler *handler = [[VNImageRequestHandler alloc] initWithCVPixelBuffer: frame options: @{}];
        CVPixelBufferRelease(frame);
        VNGeneratePersonSegmentationRequest *request = requestFor(VNGeneratePersonSegmentationRequestQualityLevelFast);
        perform(handler, request);
        observation(request, kCVPixelFormatType_OneComponent8, 256, 192);
        [handler release];
    }
}

static void testHistoryIsolation(CGImageRef first)
{
    CGImageRef second = makeImage(256, 256, 2, 1);
    const unsigned widths[] = {2016, 512, 192}, heights[] = {1512, 384, 256};
    for (unsigned level = 0; level < 3; ++level) {
        @autoreleasepool {
            VNGeneratePersonSegmentationRequest *reused = requestFor(level);
            VNGeneratePersonSegmentationRequest *fresh = requestFor(level);
            VNImageRequestHandler *onFirst = [[VNImageRequestHandler alloc] initWithCGImage: first options: @{}];
            VNImageRequestHandler *onSecond = [[VNImageRequestHandler alloc] initWithCGImage: second options: @{}];
            perform(onFirst, reused);
            perform(onSecond, reused);
            perform(onSecond, fresh);
            NSData *actual = maskBytes(observation(reused, kCVPixelFormatType_OneComponent8, widths[level], heights[level]));
            NSData *expected = maskBytes(observation(fresh, kCVPixelFormatType_OneComponent8, widths[level], heights[level]));
            check([actual isEqualToData: expected], "image requests must not blend unrelated photographs");
            [onFirst release];
            [onSecond release];

            if (level != VNGeneratePersonSegmentationRequestQualityLevelFast) {
                reused = requestFor(level);
                fresh = requestFor(level);
                VNSequenceRequestHandler *sequence = [[VNSequenceRequestHandler alloc] init];
                check([sequence performRequests: @[reused] onCGImage: first error: NULL], "first frame");
                check([sequence performRequests: @[reused, fresh] onCGImage: second error: NULL], "second frame");
                actual = maskBytes(observation(reused, kCVPixelFormatType_OneComponent8, widths[level], heights[level]));
                expected = maskBytes(observation(fresh, kCVPixelFormatType_OneComponent8, widths[level], heights[level]));
                check([actual isEqualToData: expected], "accurate and balanced sequence requests use only the current frame");
                [sequence release];
            }
        }
    }
    CGImageRelease(second);
}

static void testSequenceAndBatch(CGImageRef image)
{
    pthread_t caller = pthread_self();
    __block unsigned completed = 0;
    VNGeneratePersonSegmentationRequest *fast = [[VNGeneratePersonSegmentationRequest alloc]
        initWithCompletionHandler: ^(VNRequest *finished, NSError *error) {
            check(pthread_equal(caller, pthread_self()) && !error && finished.results.count == 1, "sequence completion");
            ++completed;
        }];
    fast.qualityLevel = VNGeneratePersonSegmentationRequestQualityLevelFast;
    VNSequenceRequestHandler *handler = [[VNSequenceRequestHandler alloc] init];
    NSData *prior = nil;
    for (unsigned frame = 0; frame < 3; ++frame) {
        check([handler performRequests: @[fast] onCGImage: image error: NULL], "sequence frame");
        NSData *bytes = maskBytes(observation(fast, kCVPixelFormatType_OneComponent8, 192, 256));
        if (frame == 1)
            check(![prior isEqualToData: bytes] && difference(prior, bytes) < 0.05, "second frame changes slightly");
        if (frame == 2)
            check(difference(prior, bytes) < 0.005, "repeated sequence stabilizes");
        prior = bytes;
    }
    check(completed == 3, "one completion per sequence frame");
    [handler release];
    [fast release];

    __block unsigned order = 0;
    VNGeneratePersonSegmentationRequest *one = [[VNGeneratePersonSegmentationRequest alloc]
        initWithCompletionHandler: ^(VNRequest *finished, NSError *error) {
            check(!error && order == 0 && finished.results.count == 1, "first batch completion");
            ++order;
        }];
    VNGeneratePersonSegmentationRequest *two = [[VNGeneratePersonSegmentationRequest alloc]
        initWithCompletionHandler: ^(VNRequest *finished, NSError *error) {
            check(!error && order == 1 && finished.results.count == 1, "second batch completion");
            ++order;
        }];
    one.qualityLevel = VNGeneratePersonSegmentationRequestQualityLevelFast;
    two.qualityLevel = VNGeneratePersonSegmentationRequestQualityLevelBalanced;
    VNImageRequestHandler *batch = [[VNImageRequestHandler alloc] initWithCGImage: image options: @{}];
    check([batch performRequests: @[one, two] error: NULL] && order == 2, "two requests in one batch");
    observation(one, kCVPixelFormatType_OneComponent8, 192, 256);
    observation(two, kCVPixelFormatType_OneComponent8, 512, 384);
    [batch release];
    [one release];
    [two release];
}

static void *threaded(void *image)
{
    @autoreleasepool {
        VNGeneratePersonSegmentationRequest *request = requestFor(VNGeneratePersonSegmentationRequestQualityLevelBalanced);
        VNImageRequestHandler *handler = [[VNImageRequestHandler alloc] initWithCGImage: image options: @{}];
        perform(handler, request);
        inspect(observation(request, kCVPixelFormatType_OneComponent8, 512, 384), YES, NO, YES);
        [handler release];
    }
    return NULL;
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        unsigned long portraitSize = 0;
        NSData *external = nil;
        if (argc == 2) {
            external = [NSData dataWithContentsOfFile: [NSString stringWithUTF8String: argv[1]]];
            portraitRGB = external.bytes;
            portraitSize = external.length;
        } else {
            portraitRGB = getsectiondata(&_mh_execute_header, "__DATA", "__vnportrait", &portraitSize);
        }
        check(portraitRGB && portraitSize == 256 * 256 * 3, "read shared RGB fixture");
        testFloatBufferLayouts();
        CGImageRef portrait = makeImage(256, 256, 1, 1);
        pthread_t thread;
        check(pthread_create(&thread, NULL, threaded, portrait) == 0, "start concurrent request");
        threaded(portrait);
        check(pthread_join(thread, NULL) == 0, "finish concurrent request");
        testLevels();
        testOrientationAndROI();
        testInputForms();
        testLargeInputs(portrait);
        testHistoryIsolation(portrait);
        testSequenceAndBatch(portrait);
        CGImageRelease(portrait);
    }
    puts("PASS");
}
