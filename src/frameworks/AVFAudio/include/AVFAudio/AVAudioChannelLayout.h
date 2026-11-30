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

#ifndef AVFAUDIO_AVAUDIOCHANNELLAYOUT_H
#define AVFAUDIO_AVAUDIOCHANNELLAYOUT_H

#import <Foundation/Foundation.h>
#import <CoreAudio/CoreAudioTypes.h>
#import <AVFAudio/AVAudioTypes.h>

NS_ASSUME_NONNULL_BEGIN

@interface AVAudioChannelLayout : NSObject <NSSecureCoding>
{
@private
	AudioChannelLayout *_layout;
}

- (nullable instancetype)initWithLayoutTag:(AudioChannelLayoutTag)layoutTag;
- (nullable instancetype)initWithLayout:(const AudioChannelLayout *)layout;

+ (nullable instancetype)layoutWithLayoutTag:(AudioChannelLayoutTag)layoutTag;
+ (nullable instancetype)layoutWithLayout:(const AudioChannelLayout *)layout;

@property (nonatomic, readonly) AudioChannelLayoutTag layoutTag;
@property (nonatomic, readonly) const AudioChannelLayout *layout;
@property (nonatomic, readonly) AVAudioChannelCount channelCount;

@end

NS_ASSUME_NONNULL_END

#endif
