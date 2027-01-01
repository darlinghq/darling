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

#import <AVFAudio/AVAudioUnitEffect.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, AVAudioUnitReverbPreset) {
	AVAudioUnitReverbPresetSmallRoom = 0,
	AVAudioUnitReverbPresetMediumRoom = 1,
	AVAudioUnitReverbPresetLargeRoom = 2,
	AVAudioUnitReverbPresetMediumHall = 3,
	AVAudioUnitReverbPresetLargeHall = 4,
	AVAudioUnitReverbPresetPlate = 5,
	AVAudioUnitReverbPresetMediumChamber = 6,
	AVAudioUnitReverbPresetLargeChamber = 7,
	AVAudioUnitReverbPresetCathedral = 8,
	AVAudioUnitReverbPresetLargeRoom2 = 9,
	AVAudioUnitReverbPresetMediumHall2 = 10,
	AVAudioUnitReverbPresetMediumHall3 = 11,
	AVAudioUnitReverbPresetLargeHall2 = 12,
};

@interface AVAudioUnitReverb : AVAudioUnitEffect
{
@private
    float _wetDryMix;
}

- (void)loadFactoryPreset:(AVAudioUnitReverbPreset)preset;
@property (nonatomic) float wetDryMix;

@end

NS_ASSUME_NONNULL_END
