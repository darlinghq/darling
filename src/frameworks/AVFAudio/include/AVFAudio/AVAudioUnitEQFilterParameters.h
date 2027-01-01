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

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, AVAudioUnitEQFilterType) {
    AVAudioUnitEQFilterTypeParametric = 0,
    AVAudioUnitEQFilterTypeLowPass = 1,
    AVAudioUnitEQFilterTypeHighPass = 2,
    AVAudioUnitEQFilterTypeResonantLowPass = 3,
    AVAudioUnitEQFilterTypeResonantHighPass = 4,
    AVAudioUnitEQFilterTypeBandPass = 5,
    AVAudioUnitEQFilterTypeBandStop = 6,
    AVAudioUnitEQFilterTypeLowShelf = 7,
    AVAudioUnitEQFilterTypeHighShelf = 8,
    AVAudioUnitEQFilterTypeResonantLowShelf = 9,
    AVAudioUnitEQFilterTypeResonantHighShelf = 10,
};

@interface AVAudioUnitEQFilterParameters : NSObject
{
@private
    AVAudioUnitEQFilterType _filterType;
    float _frequency;
    float _bandwidth;
    float _gain;
    BOOL _bypass;
}

@property (nonatomic) AVAudioUnitEQFilterType filterType;
@property (nonatomic) float frequency;
@property (nonatomic) float bandwidth;
@property (nonatomic) float gain;
@property (nonatomic) BOOL bypass;

@end

NS_ASSUME_NONNULL_END
