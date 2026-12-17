/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#import <GameplayKit/GKNoiseSource.h>

@implementation GKNoiseSource
@end

@implementation GKCoherentNoiseSource

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _frequency = 1.0;
        _octaveCount = 6;
        _lacunarity = 2.0;
        _seed = 0;
    }
    return self;
}

- (double)frequency
{
    return _frequency;
}

- (void)setFrequency:(double)frequency
{
    _frequency = frequency;
}

- (NSInteger)octaveCount
{
    return _octaveCount;
}

- (void)setOctaveCount:(NSInteger)octaveCount
{
    _octaveCount = octaveCount;
}

- (double)lacunarity
{
    return _lacunarity;
}

- (void)setLacunarity:(double)lacunarity
{
    _lacunarity = lacunarity;
}

- (int32_t)seed
{
    return _seed;
}

- (void)setSeed:(int32_t)seed
{
    _seed = seed;
}

@end

@implementation GKRidgedNoiseSource

+ (instancetype)ridgedNoiseSourceWithFrequency:(double)frequency
                                   octaveCount:(NSInteger)octaveCount
                                    lacunarity:(double)lacunarity
                                          seed:(int32_t)seed
{
    return [[[self alloc] initWithFrequency:frequency
                                octaveCount:octaveCount
                                 lacunarity:lacunarity
                                       seed:seed] autorelease];
}

- (instancetype)init
{
    return [self initWithFrequency:1.0 octaveCount:6 lacunarity:2.0 seed:0];
}

- (instancetype)initWithFrequency:(double)frequency
                      octaveCount:(NSInteger)octaveCount
                       lacunarity:(double)lacunarity
                             seed:(int32_t)seed
{
    self = [super init];
    if (self != nil) {
        [self setFrequency:frequency];
        [self setOctaveCount:octaveCount];
        [self setLacunarity:lacunarity];
        [self setSeed:seed];
    }
    return self;
}

@end
