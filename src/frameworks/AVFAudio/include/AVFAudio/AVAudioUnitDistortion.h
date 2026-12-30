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

#import <AVFAudio/AVAudioUnitEffect.h>

typedef NS_ENUM(NSInteger, AVAudioUnitDistortionPreset) {
    AVAudioUnitDistortionPresetDrumsBitBrush = 0,
    AVAudioUnitDistortionPresetDrumsBufferBeats = 1,
    AVAudioUnitDistortionPresetDrumsLoFi = 2,
    AVAudioUnitDistortionPresetMultiBrokenSpeaker = 3,
    AVAudioUnitDistortionPresetMultiCellphoneConcert = 4,
    AVAudioUnitDistortionPresetMultiDecimated1 = 5,
    AVAudioUnitDistortionPresetMultiDecimated2 = 6,
    AVAudioUnitDistortionPresetMultiDecimated3 = 7,
    AVAudioUnitDistortionPresetMultiDecimated4 = 8,
    AVAudioUnitDistortionPresetMultiDistortedFunk = 9,
    AVAudioUnitDistortionPresetMultiDistortedCubed = 10,
    AVAudioUnitDistortionPresetMultiDistortedSquared = 11,
    AVAudioUnitDistortionPresetMultiEcho1 = 12,
    AVAudioUnitDistortionPresetMultiEcho2 = 13,
    AVAudioUnitDistortionPresetMultiEchoTight1 = 14,
    AVAudioUnitDistortionPresetMultiEchoTight2 = 15,
    AVAudioUnitDistortionPresetMultiEverythingIsBroken = 16,
    AVAudioUnitDistortionPresetSpeechAlienChatter = 17,
    AVAudioUnitDistortionPresetSpeechCosmicInterference = 18,
    AVAudioUnitDistortionPresetSpeechGoldenPi = 19,
    AVAudioUnitDistortionPresetSpeechRadioTower = 20,
    AVAudioUnitDistortionPresetSpeechWaves = 21,
};

@interface AVAudioUnitDistortion : AVAudioUnitEffect
{
@private
    float _preGain;
    float _wetDryMix;
}

@property (nonatomic) float preGain;
@property (nonatomic) float wetDryMix;

- (void)loadFactoryPreset:(AVAudioUnitDistortionPreset)preset;

@end
