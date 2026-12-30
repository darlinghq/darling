/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import "VNPersonSegmentation.h"

static unsigned bytesPerSample(OSType format)
{
    switch (format) {
    case kCVPixelFormatType_OneComponent8: return 1;
    case kCVPixelFormatType_OneComponent16Half: return 2;
    case kCVPixelFormatType_OneComponent32Float: return 4;
    default: return 0;
    }
}

CVPixelBufferRef VNCreateMaskBuffer(unsigned width, unsigned height, OSType format)
{
    CVPixelBufferRef buffer = NULL;
    NSDictionary *attributes = @{ (id)kCVPixelBufferIOSurfacePropertiesKey: @{} };
    if (CVPixelBufferCreate(NULL, width, height, format, (CFDictionaryRef)attributes, &buffer) != kCVReturnSuccess &&
        CVPixelBufferCreate(NULL, width, height, format, NULL, &buffer) != kCVReturnSuccess)
        return NULL;
    return buffer;
}

@implementation VNPixelBufferObservation

@synthesize pixelBuffer = _maskBuffer;

- (instancetype)darlingInitWithPixelBuffer:(CVPixelBufferRef)buffer revision:(NSUInteger)revision
{
    if ((self = [super init])) {
        _maskBuffer = (CVPixelBufferRef)CFRetain(buffer);
        _requestRevision = revision;
    }
    return self;
}

// QUIRK: segmentation produces a confidence-one observation with no feature name.
// Evidence: black-box observation on macOS 26.7.3. Test: vision_person_segmentation_masks.
- (NSString *)featureName
{
    return nil;
}

- (void)dealloc
{
    if (_maskBuffer)
        CFRelease(_maskBuffer);
    [super dealloc];
}

// Archive tightly packed rows so the buffer can be recreated with a different stride.
- (void)encodeWithCoder:(NSCoder *)coder
{
    [super encodeWithCoder: coder];
    if (!_maskBuffer || CVPixelBufferLockBaseAddress(_maskBuffer, kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess)
        return;
    size_t width = CVPixelBufferGetWidth(_maskBuffer), height = CVPixelBufferGetHeight(_maskBuffer);
    OSType format = CVPixelBufferGetPixelFormatType(_maskBuffer);
    size_t row = width * bytesPerSample(format), stride = CVPixelBufferGetBytesPerRow(_maskBuffer);
    const uint8_t *base = CVPixelBufferGetBaseAddress(_maskBuffer);
    NSMutableData *data = [NSMutableData dataWithLength: row * height];
    uint8_t *dst = [data mutableBytes];
    if (base && dst && row <= stride)
        for (size_t y = 0; y < height; ++y)
            memcpy(dst + y * row, base + y * stride, row);
    CVPixelBufferUnlockBaseAddress(_maskBuffer, kCVPixelBufferLock_ReadOnly);
    if (base && dst && row <= stride) {
        [coder encodeInteger: width forKey: @"VNMaskWidth"];
        [coder encodeInteger: height forKey: @"VNMaskHeight"];
        [coder encodeInt64: format forKey: @"VNMaskFormat"];
        [coder encodeObject: data forKey: @"VNMaskBytes"];
    }
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if (!(self = [super initWithCoder: coder]))
        return nil;
    NSUInteger width = [coder decodeIntegerForKey: @"VNMaskWidth"];
    NSUInteger height = [coder decodeIntegerForKey: @"VNMaskHeight"];
    OSType format = (OSType)[coder decodeInt64ForKey: @"VNMaskFormat"];
    unsigned sample = bytesPerSample(format);
    if (!sample || !width || !height || width > 2016 || height > 2016) {
        [self release];
        return nil;
    }
    size_t row = width * sample;
    NSData *data = [coder decodeObjectOfClass: [NSData class] forKey: @"VNMaskBytes"];
    if ([data length] != row * height) {
        [self release];
        return nil;
    }
    _maskBuffer = VNCreateMaskBuffer((unsigned)width, (unsigned)height, format);
    if (!_maskBuffer || CVPixelBufferLockBaseAddress(_maskBuffer, 0) != kCVReturnSuccess) {
        [self release];
        return nil;
    }
    uint8_t *base = CVPixelBufferGetBaseAddress(_maskBuffer);
    size_t stride = CVPixelBufferGetBytesPerRow(_maskBuffer);
    const uint8_t *src = [data bytes];
    if (base && row <= stride)
        for (size_t y = 0; y < height; ++y)
            memcpy(base + y * stride, src + y * row, row);
    CVPixelBufferUnlockBaseAddress(_maskBuffer, 0);
    if (!base || row > stride) {
        [self release];
        return nil;
    }
    return self;
}

@end
