/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel
 Copyright (C) 2026 Darling Developers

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

#import "AVPlaybackPrivate.h"
#include <mach/mach_time.h>
#include <libswscale/swscale.h>
#import <darling-stub-forwarding.h>

extern int darling_swscale_available(void);

@implementation AVPlayerItemVideoOutput

- (instancetype)initWithPixelBufferAttributes:(NSDictionary<NSString *, id> *)pixelBufferAttributes
{
    if ((self = [super init])) {
        _videoOutputInternal = [[AVPlayerItemVideoOutputInternal alloc] init];
        _videoOutputInternal->swsLock = [[NSLock alloc] init];
        id format = [pixelBufferAttributes objectForKey:(id)kCVPixelBufferPixelFormatTypeKey];
        if ([format isKindOfClass:[NSNumber class]])
            _videoOutputInternal->pixelFormat = (OSType)[format unsignedIntValue];
    }
    return self;
}

- (instancetype)initWithOutputSettings:(NSDictionary<NSString *, id> *)outputSettings
{
    // A nil dictionary selects the defaults; a dictionary naming nothing at all is rejected.
    if (outputSettings != nil && [outputSettings count] == 0) {
        [self release];
        [NSException raise:NSInvalidArgumentException
                    format:@"*** -[AVPlayerItemVideoOutput initWithOutputSettings:] Output settings dictionary does not contain any recognized keys"];
    }
    return [self initWithPixelBufferAttributes:outputSettings];
}

- (instancetype)init
{
    return [self initWithPixelBufferAttributes:nil];
}

- (void)dealloc
{
    if (_videoOutputInternal && _videoOutputInternal->delegateQueue) {
        dispatch_release(_videoOutputInternal->delegateQueue);
        _videoOutputInternal->delegateQueue = NULL;
    }
    if (_videoOutputInternal) {
        if (_videoOutputInternal->swsContext)
            sws_freeContext(_videoOutputInternal->swsContext);
        [_videoOutputInternal->swsLock release];
    }
    [_videoOutputInternal release];
    [super dealloc];
}

- (id<AVPlayerItemOutputPullDelegate>)delegate
{
    return _videoOutputInternal->delegate;
}

- (dispatch_queue_t)delegateQueue
{
    return _videoOutputInternal->delegateQueue;
}

- (void)setDelegate:(id<AVPlayerItemOutputPullDelegate>)delegate queue:(dispatch_queue_t)delegateQueue
{
    _videoOutputInternal->delegate = delegate;
    if (_videoOutputInternal->delegateQueue != delegateQueue) {
        if (_videoOutputInternal->delegateQueue)
            dispatch_release(_videoOutputInternal->delegateQueue);
        _videoOutputInternal->delegateQueue = delegateQueue;
        if (_videoOutputInternal->delegateQueue)
            dispatch_retain(_videoOutputInternal->delegateQueue);
    }
}

- (void)requestNotificationOfMediaDataChangeWithAdvanceInterval:(NSTimeInterval)interval
{
}

// The item time shown at a host time (seconds on the host clock, as CACurrentMediaTime counts):
// the player's current time advanced by the time left until then at the playback rate. Without
// an item to play the time is invalid.
- (CMTime)_itemTimeForHostSeconds:(double)hostSeconds
{
    AVPlayer *player = _videoOutputInternal->item ? [_videoOutputInternal->item _internal]->player : nil;
    if (!player)
        return kCMTimeInvalid;

    static mach_timebase_info_data_t timebase;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ mach_timebase_info(&timebase); });
    double now = (double)mach_absolute_time() * timebase.numer / timebase.denom / 1e9;

    CMTime current = [player currentTime];
    if (!CMTIME_IS_VALID(current))
        return kCMTimeInvalid;
    return CMTimeAdd(current, CMTimeMakeWithSeconds((hostSeconds - now) * [player rate], 1000000000));
}

- (CMTime)itemTimeForHostTime:(CFTimeInterval)hostTimeInSeconds
{
    return [self _itemTimeForHostSeconds:hostTimeInSeconds];
}

- (CMTime)itemTimeForCVTimeStamp:(CVTimeStamp)timestamp
{
    if (!(timestamp.flags & kCVTimeStampHostTimeValid))
        return kCMTimeInvalid;
    static mach_timebase_info_data_t timebase;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ mach_timebase_info(&timebase); });
    double seconds = (double)timestamp.hostTime * timebase.numer / timebase.denom / 1e9;
    return [self _itemTimeForHostSeconds:seconds];
}

- (void)_setItem:(AVPlayerItem *)item
{
    _videoOutputInternal->item = item;
    _videoOutputInternal->lastSerial = 0;
}

// The decoded frames are 32BGRA; -copyPixelBufferForItemTime:itemTimeForDisplay: converts them where the
// attributes ask for a bi-planar 4:2:0 format.
- (CVPixelBufferRef)_copyLatestAfterSerial:(uint64_t *)serial
{
    AVPlayer *player = _videoOutputInternal->item ? [_videoOutputInternal->item _internal]->player : nil;
    return player ? [[player _internal] copyLatestPixelBuffer:serial] : NULL;
}

- (BOOL)hasNewPixelBufferForItemTime:(CMTime)itemTime
{
    uint64_t serial = 0;
    CVPixelBufferRef buffer = [self _copyLatestAfterSerial:&serial];
    BOOL result = buffer != NULL && serial != _videoOutputInternal->lastSerial;
    if (buffer)
        CVPixelBufferRelease(buffer);
    return result;
}

static int clampByte(double value) { return value < 0 ? 0 : (value > 255 ? 255 : (int)(value + 0.5)); }

static const struct { const CFStringRef *name; double kr, kb; int swsColourspace; } kMatrices[] = {
    { &kCVImageBufferYCbCrMatrix_ITU_R_601_4, 0.299, 0.114, SWS_CS_ITU601 },
    { &kCVImageBufferYCbCrMatrix_ITU_R_709_2, 0.2126, 0.0722, SWS_CS_ITU709 },
    { &kCVImageBufferYCbCrMatrix_ITU_R_2020, 0.2627, 0.0593, SWS_CS_BT2020 },
    { &kCVImageBufferYCbCrMatrix_SMPTE_240M_1995, 0.212, 0.087, SWS_CS_SMPTE240M },
};

// The conversion of the 2x2 blocks of pixels at columns x0 to x1 and rows y0 to y1 (x0 and y0 even) of a 32BGRA
// picture to bi-planar 4:2:0, by the formulas of the standard in floating point. A chroma sample is the average
// of its block, which has fewer pixels at the right and bottom edge of the picture.
static void convertBlocks(const uint8_t *source, size_t sourceStride, size_t width, size_t height,
                          uint8_t *lumaPlane, size_t lumaStride, uint8_t *chromaPlane, size_t chromaStride,
                          double kr, double kb, BOOL fullRange, size_t x0, size_t x1, size_t y0, size_t y1)
{
    double kg = 1 - kr - kb;
    double lumaScale = fullRange ? 255 : 219, lumaOffset = fullRange ? 0 : 16, chromaScale = fullRange ? 255 : 224;
    for (size_t y = y0; y < y1 && y < height; y++) {
        const uint8_t *row = source + y * sourceStride;
        for (size_t x = x0; x < x1 && x < width; x++) {
            double luma = (kr * row[4 * x + 2] + kg * row[4 * x + 1] + kb * row[4 * x]) / 255;
            lumaPlane[y * lumaStride + x] = clampByte(lumaOffset + lumaScale * luma);
        }
    }
    for (size_t y = y0; y < y1 && y < height; y += 2) {
        for (size_t x = x0; x < x1 && x < width; x += 2) {
            int count = 0;
            double r = 0, g = 0, b = 0;
            for (size_t dy = 0; dy < 2 && y + dy < height; dy++)
                for (size_t dx = 0; dx < 2 && x + dx < width; dx++) {
                    const uint8_t *pixel = source + (y + dy) * sourceStride + 4 * (x + dx);
                    b += pixel[0]; g += pixel[1]; r += pixel[2];
                    count++;
                }
            r /= 255.0 * count; g /= 255.0 * count; b /= 255.0 * count;
            double luma = kr * r + kg * g + kb * b;
            uint8_t *chroma = chromaPlane + (y / 2) * chromaStride + x;
            chroma[0] = clampByte(128 + chromaScale * (b - luma) / (2 * (1 - kb)));
            chroma[1] = clampByte(128 + chromaScale * (r - luma) / (2 * (1 - kr)));
        }
    }
}

// Converts the 32BGRA picture to the planes with libswscale, which is a few times faster at -O2 and far faster
// at -O0. With its box filter for the chroma it matches convertBlocks to within 1 level (it rounds in fixed
// point at each stage, the loop once in floating point). It writes up to 32 bytes past the end of a row (its vector
// loops work on whole blocks), takes only even sizes and gets the chroma of a picture of two rows wrong, so it
// is given the largest even-sized part of the picture that leaves the last two rows and, for an odd width, the last
// column, and convertBlocks does the rest. Returns NO, with nothing written, when libswscale is missing or refuses the
// conversion, when that part is smaller than 2 columns by 4 rows, or when the rows of the planes have no room for the overrun (which then stays in the padding of its own row).
static BOOL convertWithSws(AVPlayerItemVideoOutputInternal *state, const uint8_t *source, size_t sourceStride,
                           size_t width, size_t height, uint8_t *lumaPlane, size_t lumaStride,
                           uint8_t *chromaPlane, size_t chromaStride, int swsColourspace, BOOL fullRange,
                           size_t *coreWidth, size_t *coreHeight)
{
    *coreWidth = width & ~(size_t)1;
    *coreHeight = height >= 2 ? (height - 2) & ~(size_t)1 : 0;
    size_t paddedWidth = (*coreWidth + 31) & ~(size_t)31;
    if (*coreWidth < 2 || *coreHeight < 4 || lumaStride < paddedWidth || chromaStride < paddedWidth)
        return NO;
    if (!darling_swscale_available()) {
        static dispatch_once_t reported;
        dispatch_once(&reported, ^{ NSLog(@"AVFoundation: libswscale is not installed on the host, converting video frames with the slow built-in loop"); });
        return NO;
    }
    BOOL done = NO;
    [state->swsLock lock];
    state->swsContext = sws_getCachedContext(state->swsContext, (int)*coreWidth, (int)*coreHeight, AV_PIX_FMT_BGRA,
        (int)*coreWidth, (int)*coreHeight, AV_PIX_FMT_NV12, SWS_AREA, NULL, NULL, NULL);
    if (state->swsContext &&
        sws_setColorspaceDetails(state->swsContext, sws_getCoefficients(SWS_CS_DEFAULT), 1,
            sws_getCoefficients(swsColourspace), fullRange, 0, 1 << 16, 1 << 16) >= 0) {
        const uint8_t *sourcePlanes[4] = { source, NULL, NULL, NULL };
        int sourceStrides[4] = { (int)sourceStride, 0, 0, 0 };
        uint8_t *planes[4] = { lumaPlane, chromaPlane, NULL, NULL };
        int strides[4] = { (int)lumaStride, (int)chromaStride, 0, 0 };
        done = sws_scale(state->swsContext, sourcePlanes, sourceStrides, 0, (int)*coreHeight, planes, strides) == (int)*coreHeight;
    }
    [state->swsLock unlock];
    if (!done) {
        static dispatch_once_t reported;
        dispatch_once(&reported, ^{ NSLog(@"AVFoundation: libswscale could not convert a video frame, using the slow built-in loop"); });
    }
    return done;
}

// A new IOSurface-backed buffer of the bi-planar 4:2:0 format (video or full range) with the pixels of the
// 32BGRA buffer, or NULL. The conversion follows the buffer's YCbCr matrix attachment (ITU-R BT.601 if it
// has none; NULL for a matrix that is not in the table); the new buffer gets the attachments of the old one and names the
// matrix it was made with. A chroma sample is the average of the 2x2 block of pixels it covers (fewer at
// the right and bottom edge).
static CVPixelBufferRef createBiPlanar420(AVPlayerItemVideoOutputInternal *state, CVPixelBufferRef bgra, OSType format)
{
    CFTypeRef matrix = CVBufferGetAttachment(bgra, kCVImageBufferYCbCrMatrixKey, NULL);
    if (!matrix)
        matrix = kCVImageBufferYCbCrMatrix_ITU_R_601_4;
    double kr = 0, kb = 0;
    int swsColourspace = 0;
    for (size_t i = 0; i < sizeof kMatrices / sizeof kMatrices[0]; i++)
        if (CFEqual(matrix, *kMatrices[i].name)) {
            kr = kMatrices[i].kr;
            kb = kMatrices[i].kb;
            swsColourspace = kMatrices[i].swsColourspace;
        }
    if (kr == 0)
        return NULL;

    size_t width = CVPixelBufferGetWidth(bgra), height = CVPixelBufferGetHeight(bgra);
    BOOL fullRange = format == kCVPixelFormatType_420YpCbCr8BiPlanarFullRange;
    NSDictionary *attributes = @{ (id)kCVPixelBufferIOSurfacePropertiesKey: @{} };
    CVPixelBufferRef yuv = NULL;
    if (CVPixelBufferCreate(kCFAllocatorDefault, width, height, format, (CFDictionaryRef)attributes, &yuv) != kCVReturnSuccess)
        return NULL;
    if (CVPixelBufferLockBaseAddress(bgra, kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess) {
        CVPixelBufferRelease(yuv);
        return NULL;
    }
    if (CVPixelBufferLockBaseAddress(yuv, 0) != kCVReturnSuccess) {
        CVPixelBufferUnlockBaseAddress(bgra, kCVPixelBufferLock_ReadOnly);
        CVPixelBufferRelease(yuv);
        return NULL;
    }
    const uint8_t *source = CVPixelBufferGetBaseAddress(bgra);
    size_t sourceStride = CVPixelBufferGetBytesPerRow(bgra);
    uint8_t *lumaPlane = CVPixelBufferGetBaseAddressOfPlane(yuv, 0);
    size_t lumaStride = CVPixelBufferGetBytesPerRowOfPlane(yuv, 0);
    uint8_t *chromaPlane = CVPixelBufferGetBaseAddressOfPlane(yuv, 1);
    size_t chromaStride = CVPixelBufferGetBytesPerRowOfPlane(yuv, 1);

    size_t coreWidth = 0, coreHeight = 0;
    if (convertWithSws(state, source, sourceStride, width, height, lumaPlane, lumaStride, chromaPlane, chromaStride,
                       swsColourspace, fullRange, &coreWidth, &coreHeight)) {
        if (coreWidth < width)
            convertBlocks(source, sourceStride, width, height, lumaPlane, lumaStride, chromaPlane, chromaStride,
                          kr, kb, fullRange, coreWidth, width, 0, coreHeight);
        convertBlocks(source, sourceStride, width, height, lumaPlane, lumaStride, chromaPlane, chromaStride,
                      kr, kb, fullRange, 0, width, coreHeight, height);
    } else {
        convertBlocks(source, sourceStride, width, height, lumaPlane, lumaStride, chromaPlane, chromaStride,
                      kr, kb, fullRange, 0, width, 0, height);
    }
    CVPixelBufferUnlockBaseAddress(yuv, 0);
    CVPixelBufferUnlockBaseAddress(bgra, kCVPixelBufferLock_ReadOnly);
    CVBufferPropagateAttachments(bgra, yuv);
    CVBufferSetAttachment(yuv, kCVImageBufferYCbCrMatrixKey, matrix, kCVAttachmentMode_ShouldPropagate);
    return yuv;
}

// What the output hands out for a decoded frame: the frame itself, or a converted copy where the attributes
// ask for a bi-planar 4:2:0 format (NULL if that cannot be made, also for a frame that is not 32BGRA). Either
// way the frame counts as seen, so a frame that cannot be converted is not offered again as a new one.
- (CVPixelBufferRef)_copyOutputBufferForFrame:(CVPixelBufferRef)frame serial:(uint64_t)serial
{
    OSType format = _videoOutputInternal->pixelFormat;
    _videoOutputInternal->lastSerial = serial;
    if (format != kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange && format != kCVPixelFormatType_420YpCbCr8BiPlanarFullRange)
        return CVPixelBufferRetain(frame);
    if (CVPixelBufferGetPixelFormatType(frame) != kCVPixelFormatType_32BGRA)
        return NULL;
    return createBiPlanar420(_videoOutputInternal, frame, format);
}

- (CVPixelBufferRef)copyPixelBufferForItemTime:(CMTime)itemTime itemTimeForDisplay:(CMTime *)outItemTimeForDisplay
{
    uint64_t serial = 0;
    CVPixelBufferRef frame = [self _copyLatestAfterSerial:&serial];
    if (!frame)
        return NULL;
    if (serial == _videoOutputInternal->lastSerial) {
        CVPixelBufferRelease(frame);
        return NULL;
    }
    CVPixelBufferRef buffer = [self _copyOutputBufferForFrame:frame serial:serial];
    CVPixelBufferRelease(frame);
    if (buffer && outItemTimeForDisplay)
        *outItemTimeForDisplay = [[_videoOutputInternal->item _internal]->player currentTime];
    return buffer;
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
