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

#import <GameplayKit/GKRandomSource.h>
#include <dispatch/dispatch.h>
#include <stdlib.h>

// A GKRandomSource without its own generator draws from arc4random, as +sharedRandom does.
@implementation GKRandomSource

+ (GKRandomSource *)sharedRandom
{
    static GKRandomSource *shared;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        // Not -init, which returns an independent source instead.
        shared = [[GKRandomSource alloc] initShared];
    });
    return shared;
}

- (instancetype)initShared
{
    return [super init];
}

- (instancetype)init
{
    self = [super init];
    if (self != nil && [self class] == [GKRandomSource class]) {
        // Documented: an independent source, of a class that may change between releases.
        // Known difference: macOS currently uses GKARC4RandomSource, which is missing here.
        [self release];
        return [[GKLinearCongruentialRandomSource alloc] init];
    }
    return self;
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    return [super init];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
}

- (id)copyWithZone:(NSZone *)zone
{
    // It has no state of its own. A subclass may, so its copy is a new object.
    if ([self class] == [GKRandomSource class]) {
        return [self retain];
    }
    return [[[self class] allocWithZone:zone] init];
}

- (NSInteger)nextInt
{
    return (int32_t)arc4random();
}

- (NSUInteger)nextIntWithUpperBound:(NSUInteger)upperBound
{
    // GUESS: bounds above UINT32_MAX are clamped to it, and a bound of 0 gives 0.
    return arc4random_uniform(upperBound > UINT32_MAX ? UINT32_MAX : (uint32_t)upperBound);
}

- (float)nextUniform
{
    return (arc4random() >> 8) / (float)(1 << 24);
}

- (BOOL)nextBool
{
    return (arc4random() & 1) != 0;
}

- (NSArray *)arrayByShufflingObjectsInArray:(NSArray *)array
{
    // QUIRK: inside-out Fisher-Yates, drawing for the first element too. Not documented. Evidence:
    // black-box observation of a seeded linear congruential source on macOS 26.7.3 (tier 2).
    // Test: tests/src/gameplaykit_linear_congruential.m
    NSMutableArray *result = [NSMutableArray arrayWithArray:array];
    for (NSUInteger i = 0; i < [result count]; i++) {
        [result exchangeObjectAtIndex:i withObjectAtIndex:[self nextIntWithUpperBound:i + 1]];
    }
    return [NSArray arrayWithArray:result];
}

@end

// The 48-bit linear congruential generator of java.util.Random, which Apple names as the algorithm.
// QUIRK: unlike Java, the seed is used as the state without being XORed with the multiplier; the
// outputs are the upper 32 bits of each new state. Which method derives what from them is not
// documented either. Evidence: black-box observation on macOS 26.7.3 (tier 2): outputs and the
// seed property read back after each draw. Test: tests/src/gameplaykit_linear_congruential.m
static const uint64_t kMultiplier = 0x5DEECE66DULL;
static const uint64_t kIncrement = 0xBULL;
static const uint64_t kStateMask = (1ULL << 48) - 1;

@implementation GKLinearCongruentialRandomSource

// Needed again here: a class with its own -initWithCoder: is refused without it.
+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)init
{
    uint64_t seed;
    arc4random_buf(&seed, sizeof(seed));
    return [self initWithSeed:seed];
}

- (instancetype)initWithSeed:(uint64_t)seed
{
    self = [super init];
    if (self != nil) {
        [self setSeed:seed];
    }
    return self;
}

// The seed is the state. It reads back as set, and is cut to 48 bits by the next draw.
- (uint64_t)seed
{
    return _seed;
}

- (void)setSeed:(uint64_t)seed
{
    _seed = seed;
}

- (uint32_t)nextWord
{
    _seed = (_seed * kMultiplier + kIncrement) & kStateMask;
    return (uint32_t)(_seed >> 16);
}

- (NSInteger)nextInt
{
    return (int32_t)[self nextWord];
}

// QUIRK: a power of two takes the upper bits of the word, another bound the remainder, without
// rejection; a bound of 0 gives 0 but still draws; bounds above UINT32_MAX are clamped to it.
// Evidence and test: as above.
- (NSUInteger)nextIntWithUpperBound:(NSUInteger)upperBound
{
    uint32_t word = [self nextWord];
    if (upperBound == 0) {
        return 0;
    }
    uint32_t bound = upperBound > UINT32_MAX ? UINT32_MAX : (uint32_t)upperBound;
    if ((bound & (bound - 1)) == 0) {
        return (NSUInteger)(((uint64_t)word * bound) >> 32);
    }
    return word % bound;
}

// Known difference: macOS 26.7.3 returns the word over 2^32 only to about 1e-7; its last bits
// differ from this, by a rule that was not determined.
- (float)nextUniform
{
    return (float)([self nextWord] / 4294967296.0);
}

- (BOOL)nextBool
{
    return ([self nextWord] >> 31) != 0;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    self = [super initWithCoder:coder];
    if (self != nil) {
        [self setSeed:(uint64_t)[coder decodeInt64ForKey:@"seed"]];
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [super encodeWithCoder:coder];
    [coder encodeInt64:(int64_t)_seed forKey:@"seed"];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [[[self class] allocWithZone:zone] initWithSeed:_seed];
}

@end
