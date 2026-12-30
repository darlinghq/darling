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

#import <AVFAudio/AVAudioUnitEQFilterParameters.h>
#import "AVFAudioStub.h"

@implementation AVAudioUnitEQFilterParameters {
    AVAudioUnitEQFilterType _filterType;
    float _frequency;
    float _bandwidth;
    float _gain;
    BOOL _bypass;
}

@synthesize filterType = _filterType;
@synthesize frequency = _frequency;
@synthesize bandwidth = _bandwidth;
@synthesize gain = _gain;
@synthesize bypass = _bypass;

- (instancetype)init
{
    if (!(self = [super init]))
        return nil;
    _filterType = AVAudioUnitEQFilterTypeParametric;
    _frequency = 1000.0f;
    _bandwidth = 1.0f;
    _gain = 0.0f;
    _bypass = YES;
    return self;
}

@end
