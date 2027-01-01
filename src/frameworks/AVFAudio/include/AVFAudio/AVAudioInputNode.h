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

#ifndef AVFAUDIO_AVAUDIOINPUTNODE_H
#define AVFAUDIO_AVAUDIOINPUTNODE_H

#import <AVFAudio/AVAudioIONode.h>

NS_ASSUME_NONNULL_BEGIN

@class AVAudioFormat;
typedef const AudioBufferList * _Nullable (^AVAudioIONodeInputBlock)(AVAudioFrameCount inNumberOfFrames);

@interface AVAudioInputNode : AVAudioIONode
- (BOOL)setManualRenderingInputPCMFormat:(AVAudioFormat *)format inputBlock:(AVAudioIONodeInputBlock)block;
@end

NS_ASSUME_NONNULL_END

#endif
