/*
 This file is part of Darling.

 Copyright (C) 2025-2026 Darling Developers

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

#ifndef AVFAUDIO_AVAUDIOENVIRONMENTNODE_H
#define AVFAUDIO_AVAUDIOENVIRONMENTNODE_H

#import <AVFAudio/AVAudioNode.h>
#import <AVFAudio/AVAudioMixing.h>

@class AVAudioEnvironmentDistanceAttenuationParameters, AVAudioEnvironmentReverbParameters;

NS_ASSUME_NONNULL_BEGIN

@interface AVAudioEnvironmentNode : AVAudioNode

@property (nonatomic) float outputVolume;
@property (nonatomic, readonly) AVAudioNodeBus nextAvailableInputBus;
@property (nonatomic) AVAudio3DPoint listenerPosition;
@property (nonatomic) AVAudio3DVectorOrientation listenerVectorOrientation;
@property (nonatomic) AVAudio3DAngularOrientation listenerAngularOrientation;
@property (nonatomic, readonly) AVAudioEnvironmentDistanceAttenuationParameters *distanceAttenuationParameters;
@property (nonatomic, readonly) AVAudioEnvironmentReverbParameters *reverbParameters;
@property (nonatomic, readonly) NSArray<NSNumber *> *applicableRenderingAlgorithms;

@end

NS_ASSUME_NONNULL_END

#endif
