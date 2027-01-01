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

@implementation GKRandomDistribution

@synthesize lowestValue = _lowestValue;
@synthesize highestValue = _highestValue;

- (instancetype)initWithRandomSource:(id<GKRandom>)source lowestValue:(NSInteger)lowestInclusive highestValue:(NSInteger)highestInclusive
{
    self = [super init];
    if (self) {
        _source = [(source ?: [GKRandomSource sharedRandom]) retain];
        _lowestValue = lowestInclusive;
        _highestValue = highestInclusive;
    }
    return self;
}

- (void)dealloc
{
    [_source release];
    [super dealloc];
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
    // GUESS: a highest value below the lowest one gives the lowest one.
    if (_highestValue <= _lowestValue) return _lowestValue;
    return _lowestValue + (NSInteger)[_source nextIntWithUpperBound:count];
}

// QUIRK: the bound is compared with the values, not with their number: the result comes uniformly from the
// values that are below the bound, at least the lowest one, and a bound below a positive lowest value raises
// NSInvalidArgumentException. A bound of 0 does not limit. With a negative lowest value the result starts at
// 0, and a negative highest value counts as 0. The source is asked, not the distribution.
// Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: gameplaykit_distribution.
- (NSUInteger)nextIntWithUpperBound:(NSUInteger)upperBound
{
    if (_lowestValue > 0 && upperBound < (NSUInteger)_lowestValue) {
        [NSException raise:NSInvalidArgumentException format:@"upper bound provided is less than lowestInclusive"];
    }
    NSInteger top = MAX(_highestValue, 0);
    if (upperBound != 0 && upperBound - 1 < (NSUInteger)top) {
        top = (NSInteger)(upperBound - 1);
    }
    NSInteger count = MAX(top - _lowestValue + 1, 1);
    return (NSUInteger)MAX(_lowestValue, 0) + [_source nextIntWithUpperBound:(NSUInteger)count];
}

// QUIRK: the value over the highest one, so it starts above 0 when the lowest value is positive, and is
// infinite or not a number when the highest value is 0.
// Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: gameplaykit_distribution.
- (float)nextUniform
{
    return (float)[self nextInt] / (float)_highestValue;
}

- (BOOL)nextBool
{
    return [_source nextBool];
}

+ (instancetype)distributionWithLowestValue:(NSInteger)lowestInclusive highestValue:(NSInteger)highestInclusive
{
    return [[[self alloc] initWithRandomSource:[GKRandomSource sharedRandom] lowestValue:lowestInclusive highestValue:highestInclusive] autorelease];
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

@implementation GKGaussianDistribution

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
    NSInteger hi = (NSInteger)floorf(mean + 3.0f * deviation);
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

@implementation GKShuffledDistribution

- (void)dealloc
{
    [_deck release];
    [super dealloc];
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
