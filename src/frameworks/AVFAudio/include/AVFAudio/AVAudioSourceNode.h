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

#ifndef AVFAUDIO_AVAUDIOSOURCENODE_H
#define AVFAUDIO_AVAUDIOSOURCENODE_H

#import <Foundation/Foundation.h>
#import <CoreAudio/CoreAudioTypes.h>
#import <AVFAudio/AVAudioTypes.h>
#import <AVFAudio/AVAudioNode.h>

@class AVAudioFormat;

NS_ASSUME_NONNULL_BEGIN

typedef OSStatus (^AVAudioSourceNodeRenderBlock)(BOOL *isSilence, const AudioTimeStamp *timestamp,
	AVAudioFrameCount frameCount, AudioBufferList *outputData);

@interface AVAudioSourceNode : AVAudioNode

- (instancetype)initWithRenderBlock:(AVAudioSourceNodeRenderBlock)block;
- (nullable instancetype)initWithFormat:(AVAudioFormat *)format renderBlock:(AVAudioSourceNodeRenderBlock)block;

@end

NS_ASSUME_NONNULL_END

#endif
