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

#import <Foundation/Foundation.h>
#import <AVFoundation/AVQueuedSampleBufferRendering.h>

// Enqueues video sample buffers for an AVSampleBufferDisplayLayer, from any thread.
API_AVAILABLE(macos(14.0))
@interface AVSampleBufferVideoRenderer : NSObject <AVQueuedSampleBufferRendering> {
@private
    id _layer; /* weak */
    BOOL _hadLayer;
}

@property (readonly) AVQueuedSampleBufferRenderingStatus status;
@property (readonly) NSError *error;
@property (readonly) BOOL requiresFlushToResumeDecoding;
- (void)flushWithRemovalOfDisplayedImage:(BOOL)removeDisplayedImage completionHandler:(void (^)(void))handler;

@end
