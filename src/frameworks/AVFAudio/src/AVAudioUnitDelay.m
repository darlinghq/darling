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

#import <AVFAudio/AVAudioUnitDelay.h>

@implementation AVAudioUnitDelay {
    NSTimeInterval _delayTime;
    float _feedback;
    float _lowPassCutoff;
    float _wetDryMix;
}

@synthesize delayTime = _delayTime;
@synthesize feedback = _feedback;
@synthesize lowPassCutoff = _lowPassCutoff;
@synthesize wetDryMix = _wetDryMix;

- (instancetype)init
{
    if (!(self = [super init]))
        return nil;
    _delayTime = 1.0;
    _feedback = 50.0f;
    _lowPassCutoff = 15000.0f;
    _wetDryMix = 100.0f;
    return self;
}

@end
