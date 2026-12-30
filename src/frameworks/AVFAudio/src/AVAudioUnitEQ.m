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

#import <AVFAudio/AVAudioUnitEQ.h>
#import "AVFAudioStub.h"

@implementation AVAudioUnitEQ {
    NSArray<AVAudioUnitEQFilterParameters *> *_bands;
    float _globalGain;
}

@synthesize bands = _bands;
@synthesize globalGain = _globalGain;

- (instancetype)init
{
    return [self initWithNumberOfBands:0];
}

- (instancetype)initWithNumberOfBands:(NSUInteger)numberOfBands
{
    if (!(self = [super init]))
        return nil;
    NSMutableArray<AVAudioUnitEQFilterParameters *> *arr = [[NSMutableArray alloc] initWithCapacity:numberOfBands];
    for (NSUInteger i = 0; i < numberOfBands; i++) {
        AVAudioUnitEQFilterParameters *p = [[AVAudioUnitEQFilterParameters alloc] init];
        [arr addObject:p];
        [p release];
    }
    _bands = arr;
    _globalGain = 0.0f;
    return self;
}

- (void)dealloc
{
    [_bands release];
    [super dealloc];
}

@end
