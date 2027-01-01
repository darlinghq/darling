/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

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

#include <Foundation/Foundation.h>
#include <AVFAudio/AVAudioMixing.h>
#include <AVFAudio/AVAudioNode.h>

@class AVAudioFile, AVAudioPCMBuffer, AVAudioTime;

typedef NS_OPTIONS(NSUInteger, AVAudioPlayerNodeBufferOptions) {
	AVAudioPlayerNodeBufferLoops = 1UL << 0,
	AVAudioPlayerNodeBufferInterrupts = 1UL << 1,
	AVAudioPlayerNodeBufferInterruptsAtLoop = 1UL << 2
};

typedef NS_ENUM(NSInteger, AVAudioPlayerNodeCompletionCallbackType) {
	AVAudioPlayerNodeCompletionDataConsumed = 0,
	AVAudioPlayerNodeCompletionDataRendered = 1,
	AVAudioPlayerNodeCompletionDataPlayedBack = 2
};

typedef void (^AVAudioPlayerNodeCompletionHandler)(AVAudioPlayerNodeCompletionCallbackType callbackType);

// Plays float32 PCM buffers and audio files through an AVAudioEngine. The engine applies the volume; pan, rate
// and the 3D mixing properties are stored and clamped to their documented ranges, but nothing
// applies them yet.
NS_ASSUME_NONNULL_BEGIN

@interface AVAudioPlayerNode : AVAudioNode <AVAudioMixing>
{
@private
	// Declared here because the 32-bit runtime has no ivars in the implementation block.
	void *_private;
	float _pan;
	float _rate;
	float _reverbBlend;
	float _obstruction;
	float _occlusion;
	AVAudio3DMixingRenderingAlgorithm _renderingAlgorithm;
	AVAudio3DMixingSourceMode _sourceMode;
	AVAudio3DMixingPointSourceInHeadMode _pointSourceInHeadMode;
	AVAudio3DPoint _position;
}

- (void)scheduleBuffer:(AVAudioPCMBuffer *)buffer completionHandler:(AVAudioNodeCompletionHandler __nullable)completionHandler;
- (void)scheduleBuffer:(AVAudioPCMBuffer *)buffer completionCallbackType:(AVAudioPlayerNodeCompletionCallbackType)callbackType completionHandler:(AVAudioPlayerNodeCompletionHandler __nullable)completionHandler;
- (void)scheduleBuffer:(AVAudioPCMBuffer *)buffer atTime:(AVAudioTime * __nullable)when
	options:(AVAudioPlayerNodeBufferOptions)options completionHandler:(AVAudioNodeCompletionHandler __nullable)completionHandler;
- (void)scheduleBuffer:(AVAudioPCMBuffer *)buffer atTime:(AVAudioTime * __nullable)when
	options:(AVAudioPlayerNodeBufferOptions)options completionCallbackType:(AVAudioPlayerNodeCompletionCallbackType)callbackType completionHandler:(AVAudioPlayerNodeCompletionHandler __nullable)completionHandler;
- (void)scheduleFile:(AVAudioFile *)file atTime:(AVAudioTime * __nullable)when
	completionHandler:(AVAudioNodeCompletionHandler __nullable)completionHandler;
- (void)scheduleSegment:(AVAudioFile *)file startingFrame:(AVAudioFramePosition)startFrame
	frameCount:(AVAudioFrameCount)numberFrames atTime:(AVAudioTime * __nullable)when
	completionHandler:(AVAudioNodeCompletionHandler __nullable)completionHandler;
- (void)scheduleSegment:(AVAudioFile *)file startingFrame:(AVAudioFramePosition)startFrame
	frameCount:(AVAudioFrameCount)numberFrames atTime:(AVAudioTime * __nullable)when
	completionCallbackType:(AVAudioPlayerNodeCompletionCallbackType)callbackType
	completionHandler:(AVAudioPlayerNodeCompletionHandler __nullable)completionHandler;
- (void)prepareWithFrameCount:(AVAudioFrameCount)frameCount;
- (void)play;
- (void)playAtTime:(AVAudioTime * __nullable)when;
- (void)pause;
- (void)stop;
- (nullable AVAudioTime *)nodeTimeForPlayerTime:(AVAudioTime *)playerTime;
- (nullable AVAudioTime *)playerTimeForNodeTime:(AVAudioTime *)nodeTime;

@property (nonatomic, readonly, getter=isPlaying) BOOL playing;

@end

NS_ASSUME_NONNULL_END
