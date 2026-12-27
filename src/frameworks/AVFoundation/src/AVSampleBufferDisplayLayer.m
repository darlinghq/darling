/*
 This file is part of Darling.

 Copyright (C) 2017-2026 Darling Developers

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

#import <AVFoundation/AVSampleBufferDisplayLayer.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>

// The layer makes its video renderer, a class of macOS 14, whatever version this is compiled for.
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

NSNotificationName const AVSampleBufferDisplayLayerFailedToDecodeNotification =
    @"AVSampleBufferDisplayLayerFailedToDecodeNotification";
NSString *const AVSampleBufferDisplayLayerFailedToDecodeNotificationErrorKey =
    @"AVSampleBufferDisplayLayerFailedToDecodeNotificationErrorKey";
NSNotificationName const AVSampleBufferDisplayLayerRequiresFlushToResumeDecodingDidChangeNotification =
    @"AVSampleBufferDisplayLayerRequiresFlushToResumeDecodingDidChangeNotification";

/* The 32-bit RGB layouts Core Graphics draws; 0 for the others. */
static CGBitmapInfo bitmapInfoForPixelFormat(OSType format)
{
    switch (format) {
    case kCVPixelFormatType_32BGRA: return kCGBitmapByteOrder32Little | kCGImageAlphaNoneSkipFirst;
    case kCVPixelFormatType_32ARGB: return kCGBitmapByteOrder32Big | kCGImageAlphaNoneSkipFirst;
    case kCVPixelFormatType_32RGBA: return kCGBitmapByteOrder32Big | kCGImageAlphaNoneSkipLast;
    case kCVPixelFormatType_32ABGR: return kCGBitmapByteOrder32Little | kCGImageAlphaNoneSkipLast;
    default: return 0;
    }
}

static CGImageRef createImageFromPixelBuffer(CVPixelBufferRef buffer)
{
    CGBitmapInfo info = bitmapInfoForPixelFormat(CVPixelBufferGetPixelFormatType(buffer));
    if (info == 0 || CVPixelBufferLockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess)
        return NULL;
    size_t width = CVPixelBufferGetWidth(buffer), height = CVPixelBufferGetHeight(buffer);
    size_t rowBytes = CVPixelBufferGetBytesPerRow(buffer);
    CFDataRef data = CFDataCreate(NULL, CVPixelBufferGetBaseAddress(buffer), rowBytes * height);
    CVPixelBufferUnlockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
    if (data == NULL)
        return NULL;
    CGDataProviderRef provider = CGDataProviderCreateWithCFData(data);
    CFRelease(data);
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGImageRef image = CGImageCreate(width, height, 8, 32, rowBytes, space, info, provider, NULL, false,
                                     kCGRenderingIntentDefault);
    CGColorSpaceRelease(space);
    CGDataProviderRelease(provider);
    return image;
}

/*
 * Shows each enqueued video frame as the layer's contents when it is enqueued: the frames of a
 * client that paces its own output (VLC does) appear on time. Frames whose pixels Core Graphics
 * cannot draw (biplanar YCbCr) fail the layer with an error, as an undecodable frame does.
 */
@interface _AVSampleBufferDisplayLayerState : NSObject {
@public
    CMTimebaseRef _controlTimebase;
    NSString *_videoGravity;
    AVQueuedSampleBufferRenderingStatus _status;
    NSError *_error;
    BOOL _preventsCapture;
    BOOL _preventsDisplaySleepDuringVideoPlayback;
    dispatch_queue_t _requestQueue;
    void (^_requestBlock)(void);
    AVSampleBufferVideoRenderer *_renderer;
    int _removals; // counts the removals of the image; a frame enqueued before one is not shown after it
}
@end
@implementation _AVSampleBufferDisplayLayerState
@end

@interface AVSampleBufferVideoRenderer (DisplayLayer)
- (instancetype)_initWithDisplayLayer:(AVSampleBufferDisplayLayer *)layer;
@end

#define STATE(self_) (((_AVSampleBufferDisplayLayerState *)(self_)->_internal))

@implementation AVSampleBufferDisplayLayer

- (instancetype)init
{
    if ((self = [super init]) != nil) {
        _internal = [[_AVSampleBufferDisplayLayerState alloc] init];
        STATE(self)->_videoGravity = [AVLayerVideoGravityResizeAspect copy];
        STATE(self)->_preventsDisplaySleepDuringVideoPlayback = YES;
        STATE(self)->_renderer = [[AVSampleBufferVideoRenderer alloc] _initWithDisplayLayer:self];
    }
    return self;
}

- (void)dealloc
{
    [self stopRequestingMediaData];
    if (STATE(self)->_controlTimebase != NULL)
        CFRelease(STATE(self)->_controlTimebase);
    [STATE(self)->_videoGravity release];
    [STATE(self)->_error release];
    [STATE(self)->_renderer release];
    [_internal release];
    [super dealloc];
}

- (CMTimebaseRef)controlTimebase { return STATE(self)->_controlTimebase; }

- (void)setControlTimebase:(CMTimebaseRef)timebase
{
    if (timebase != NULL)
        CFRetain(timebase);
    if (STATE(self)->_controlTimebase != NULL)
        CFRelease(STATE(self)->_controlTimebase);
    STATE(self)->_controlTimebase = timebase;
}

- (CMTimebaseRef)timebase { return STATE(self)->_controlTimebase; }

- (NSString *)videoGravity { return STATE(self)->_videoGravity; }

- (void)setVideoGravity:(NSString *)gravity
{
    NSString *old = STATE(self)->_videoGravity;
    STATE(self)->_videoGravity = [gravity copy];
    [old release];
    if ([gravity isEqualToString:AVLayerVideoGravityResize])
        self.contentsGravity = kCAGravityResize;
    else if ([gravity isEqualToString:AVLayerVideoGravityResizeAspectFill])
        self.contentsGravity = kCAGravityResizeAspectFill;
    else
        self.contentsGravity = kCAGravityResizeAspect;
}

- (AVQueuedSampleBufferRenderingStatus)status { return STATE(self)->_status; }

- (NSError *)error
{
    @synchronized (STATE(self)) {
        return [[STATE(self)->_error retain] autorelease];
    }
}

- (AVSampleBufferVideoRenderer *)sampleBufferRenderer { return STATE(self)->_renderer; }

// The renderer reports the same status, and it may be told to enqueue on any thread.
- (void)setStatus:(AVQueuedSampleBufferRenderingStatus)status error:(NSError *)error
{
    AVSampleBufferVideoRenderer *renderer = STATE(self)->_renderer;
    [self willChangeValueForKey:@"status"];
    [renderer willChangeValueForKey:@"status"];
    @synchronized (STATE(self)) {
        STATE(self)->_status = status;
        [STATE(self)->_error autorelease];
        STATE(self)->_error = [error retain];
    }
    [renderer didChangeValueForKey:@"status"];
    [self didChangeValueForKey:@"status"];
}

- (BOOL)preventsCapture { return STATE(self)->_preventsCapture; }
- (void)setPreventsCapture:(BOOL)prevents { STATE(self)->_preventsCapture = prevents; }
- (BOOL)preventsDisplaySleepDuringVideoPlayback { return STATE(self)->_preventsDisplaySleepDuringVideoPlayback; }
- (void)setPreventsDisplaySleepDuringVideoPlayback:(BOOL)prevents { STATE(self)->_preventsDisplaySleepDuringVideoPlayback = prevents; }

- (BOOL)requiresFlushToResumeDecoding { return NO; }
- (BOOL)isReadyForMoreMediaData { return STATE(self)->_status != AVQueuedSampleBufferRenderingStatusFailed; }
- (BOOL)hasSufficientMediaDataForReliablePlaybackStart { return YES; }

- (void)failWithDescription:(NSString *)description
{
    NSError *error = [NSError errorWithDomain:@"AVFoundationErrorDomain" code:-11821 /* AVErrorDecodeFailed */
                                     userInfo:@{ NSLocalizedDescriptionKey: description }];
    [self setStatus:AVQueuedSampleBufferRenderingStatusFailed error:error];
    [[NSNotificationCenter defaultCenter]
        postNotificationName:AVSampleBufferVideoRendererDidFailToDecodeNotification object:STATE(self)->_renderer
                    userInfo:@{ AVSampleBufferVideoRendererDidFailToDecodeNotificationErrorKey: error }];
    [[NSNotificationCenter defaultCenter]
        postNotificationName:AVSampleBufferDisplayLayerFailedToDecodeNotification object:self
                    userInfo:@{ AVSampleBufferDisplayLayerFailedToDecodeNotificationErrorKey: error }];
}

- (void)enqueueSampleBuffer:(CMSampleBufferRef)sampleBuffer
{
    if (sampleBuffer == NULL || STATE(self)->_status == AVQueuedSampleBufferRenderingStatusFailed)
        return;
    CVImageBufferRef imageBuffer = CMSampleBufferGetImageBuffer(sampleBuffer);
    if (imageBuffer == NULL) {
        [self failWithDescription:@"The sample buffer has no image buffer to display"];
        return;
    }
    int removals = __atomic_load_n(&STATE(self)->_removals, __ATOMIC_SEQ_CST);
    CGImageRef image = createImageFromPixelBuffer(imageBuffer);
    if (image == NULL) {
        [self failWithDescription:@"The image buffer's pixel format cannot be displayed"];
        return;
    }
    if (STATE(self)->_status != AVQueuedSampleBufferRenderingStatusRendering)
        [self setStatus:AVQueuedSampleBufferRenderingStatusRendering error:nil];
    dispatch_async(dispatch_get_main_queue(), ^{
        if (removals == __atomic_load_n(&STATE(self)->_removals, __ATOMIC_SEQ_CST)) {
            [CATransaction begin];
            [CATransaction setDisableActions:YES];
            self.contents = (id)image;
            [CATransaction commit];
        }
        CGImageRelease(image);
    });
}

- (void)flush
{
    if (STATE(self)->_status == AVQueuedSampleBufferRenderingStatusFailed)
        [self setStatus:AVQueuedSampleBufferRenderingStatusUnknown error:nil];
}

- (void)flushAndRemoveImage
{
    [self flush];
    __atomic_add_fetch(&STATE(self)->_removals, 1, __ATOMIC_SEQ_CST);
    // At once on the main thread, which may wait for the completion handler of the renderer's flush.
    if ([NSThread isMainThread]) {
        self.contents = nil;
        return;
    }
    dispatch_async(dispatch_get_main_queue(), ^{
        self.contents = nil;
    });
}

- (void)requestMediaDataWhenReadyOnQueue:(dispatch_queue_t)queue usingBlock:(void (^)(void))block
{
    [self stopRequestingMediaData];
    STATE(self)->_requestQueue = queue;
    dispatch_retain(queue);
    STATE(self)->_requestBlock = [block copy];
    void (^request)(void) = [STATE(self)->_requestBlock retain];
    dispatch_async(queue, ^{
        request();
        [request release];
    });
}

- (void)stopRequestingMediaData
{
    if (STATE(self)->_requestQueue != NULL) {
        dispatch_release(STATE(self)->_requestQueue);
        STATE(self)->_requestQueue = NULL;
    }
    [STATE(self)->_requestBlock release];
    STATE(self)->_requestBlock = nil;
}

@end
