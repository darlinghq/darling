/*
 This file is part of Darling.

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

#import <AVFoundation/AVSampleBufferDisplayLayer.h>
#import <AVFoundation/AVSampleBufferVideoRenderer.h>
#import <objc/runtime.h>

/*
 * The enqueueing side of a display layer. The layer owns its renderer and has the state of both;
 * once the layer is gone, frames are dropped and the status is unknown.
 */
@implementation AVSampleBufferVideoRenderer

- (instancetype)_initWithDisplayLayer:(AVSampleBufferDisplayLayer *)layer
{
    if ((self = [super init]) != nil) {
        objc_storeWeak(&_layer, layer);
        _hadLayer = YES;
    }
    return self;
}

- (void)dealloc
{
    objc_storeWeak(&_layer, nil);
    [super dealloc];
}

- (AVSampleBufferDisplayLayer *)_displayLayer { return objc_loadWeak(&_layer); }

- (AVQueuedSampleBufferRenderingStatus)status { return [self _displayLayer].status; }
- (NSError *)error { return [self _displayLayer].error; }
- (CMTimebaseRef)timebase { return [self _displayLayer].timebase; }
- (BOOL)requiresFlushToResumeDecoding { return [self _displayLayer].requiresFlushToResumeDecoding; }
- (BOOL)isReadyForMoreMediaData { return [self _displayLayer].isReadyForMoreMediaData; }
- (BOOL)hasSufficientMediaDataForReliablePlaybackStart { return [self _displayLayer].hasSufficientMediaDataForReliablePlaybackStart; }

// QUIRK: a renderer that was not made by a layer raises NSInvalidArgumentException, one whose layer has
// been deallocated does not. Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2).
// Test: avfoundation_sample_buffer_video_renderer (quirk_enqueue_without_layer)
- (void)enqueueSampleBuffer:(CMSampleBufferRef)sampleBuffer
{
    if (!_hadLayer)
        [NSException raise:NSInvalidArgumentException format:@"The video renderer has no display layer to enqueue sample buffers for"];
    [[self _displayLayer] enqueueSampleBuffer:sampleBuffer];
}

- (void)flush { [[self _displayLayer] flush]; }

- (void)flushWithRemovalOfDisplayedImage:(BOOL)removeDisplayedImage completionHandler:(void (^)(void))handler
{
    if (removeDisplayedImage)
        [[self _displayLayer] flushAndRemoveImage];
    else
        [[self _displayLayer] flush];
    if (handler == nil)
        return;
    // The handler runs off the main thread, as on macOS. It waits for the main queue only when the image is removed there;
    // the main thread itself may wait for the handler.
    dispatch_queue_t queue = dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0);
    if (removeDisplayedImage && ![NSThread isMainThread])
        dispatch_async(dispatch_get_main_queue(), ^{ dispatch_async(queue, handler); });
    else
        dispatch_async(queue, handler);
}

- (void)requestMediaDataWhenReadyOnQueue:(dispatch_queue_t)queue usingBlock:(void (^)(void))block
{
    [[self _displayLayer] requestMediaDataWhenReadyOnQueue:queue usingBlock:block];
}

- (void)stopRequestingMediaData { [[self _displayLayer] stopRequestingMediaData]; }

@end
