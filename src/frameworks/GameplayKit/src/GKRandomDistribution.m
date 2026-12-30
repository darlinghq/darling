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

#import <GameplayKit/GKRandomDistribution.h>
#include <math.h>

@implementation GKRandomDistribution {
@protected
    id<GKRandom> _source;
    NSInteger _lowestValue;
    NSInteger _highestValue;
}

@synthesize lowestValue = _lowestValue;
@synthesize highestValue = _highestValue;

- (instancetype)initWithRandomSource:(id<GKRandom>)source lowestValue:(NSInteger)lowestInclusive highestValue:(NSInteger)highestInclusive
{
    self = [super init];
    if (self) {
        _source = source ?: [GKRandomSource sharedRandom];
        _lowestValue = lowestInclusive;
        _highestValue = highestInclusive < lowestInclusive ? lowestInclusive : highestInclusive;
    }
    return self;
}

- (instancetype)init
{
    return [self initWithRandomSource:[GKRandomSource sharedRandom] lowestValue:0 highestValue:0];
}

- (NSUInteger)numberOfPossibleOutcomes
{
    return (NSUInteger)(_highestValue - _lowestValue) + 1;
}

- (NSInteger)nextInt
{
    NSUInteger count = self.numberOfPossibleOutcomes;
    if (count <= 1) return _lowestValue;
    return _lowestValue + (NSInteger)[_source nextIntWithUpperBound:count];
}

- (NSUInteger)nextIntWithUpperBound:(NSUInteger)upperBound
{
    if (upperBound == 0) return 0;
    NSInteger v = [self nextInt];
    if (v < 0) v = 0;
    return ((NSUInteger)v) % upperBound;
}

- (float)nextUniform
{
    NSUInteger count = self.numberOfPossibleOutcomes;
    if (count <= 1) return 0.0f;
    return (float)([self nextInt] - _lowestValue) / (float)count;
}

- (BOOL)nextBool
{
    return [_source nextBool];
}

+ (instancetype)distributionWithLowestValue:(NSInteger)lowestInclusive highestValue:(NSInteger)highestInclusive
{
    return [[self alloc] initWithRandomSource:[GKRandomSource sharedRandom] lowestValue:lowestInclusive highestValue:highestInclusive];
}

+ (instancetype)distributionForDieWithSideCount:(NSInteger)sideCount
{
    return [self distributionWithLowestValue:1 highestValue:sideCount];
}

+ (instancetype)d6
{
    return [self distributionForDieWithSideCount:6];
}

+ (instancetype)d20
{
    return [self distributionForDieWithSideCount:20];
}

@end

@implementation GKGaussianDistribution {
    float _mean;
    float _deviation;
}

@synthesize mean = _mean;
@synthesize deviation = _deviation;

- (instancetype)initWithRandomSource:(id<GKRandom>)source lowestValue:(NSInteger)lowestInclusive highestValue:(NSInteger)highestInclusive
{
    self = [super initWithRandomSource:source lowestValue:lowestInclusive highestValue:highestInclusive];
    if (self) {
        _mean = 0.5f * (float)(lowestInclusive + highestInclusive);
        _deviation = (float)(highestInclusive - lowestInclusive) / 6.0f;
    }
    return self;
}

- (instancetype)initWithRandomSource:(id<GKRandom>)source mean:(float)mean deviation:(float)deviation
{
    NSInteger lo = (NSInteger)floorf(mean - 3.0f * deviation);
    NSInteger hi = (NSInteger)ceilf(mean + 3.0f * deviation);
    self = [super initWithRandomSource:source lowestValue:lo highestValue:hi];
    if (self) {
        _mean = mean;
        _deviation = deviation;
    }
    return self;
}

- (NSInteger)nextInt
{
    float u1 = [_source nextUniform];
    float u2 = [_source nextUniform];
    if (u1 < 1e-6f) u1 = 1e-6f;
    float z = sqrtf(-2.0f * logf(u1)) * cosf(2.0f * (float)M_PI * u2);
    NSInteger v = (NSInteger)llroundf(_mean + z * _deviation);
    if (v < _lowestValue) v = _lowestValue;
    if (v > _highestValue) v = _highestValue;
    return v;
}

@end

@implementation GKShuffledDistribution {
    NSMutableArray<NSNumber *> *_deck;
    NSUInteger _cursor;
}

- (void)_refill
{
    NSUInteger count = self.numberOfPossibleOutcomes;
    if (!_deck) {
        _deck = [[NSMutableArray alloc] initWithCapacity:count];
    } else {
        [_deck removeAllObjects];
    }
    for (NSUInteger i = 0; i < count; i++) {
        [_deck addObject:@(_lowestValue + (NSInteger)i)];
    }
    for (NSUInteger i = count; i > 1; i--) {
        NSUInteger j = [_source nextIntWithUpperBound:i];
        [_deck exchangeObjectAtIndex:i - 1 withObjectAtIndex:j];
    }
    _cursor = 0;
}

- (NSInteger)nextInt
{
    if (!_deck || _cursor >= _deck.count) {
        [self _refill];
    }
    if (_deck.count == 0) return _lowestValue;
    return _deck[_cursor++].integerValue;
}

@end
