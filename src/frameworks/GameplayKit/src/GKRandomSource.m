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
    // GUESS: Fisher-Yates; macOS may order the result differently for the same source.
    NSMutableArray *result = [NSMutableArray arrayWithArray:array];
    for (NSUInteger i = [result count]; i > 1; i--) {
        [result exchangeObjectAtIndex:i - 1 withObjectAtIndex:[self nextIntWithUpperBound:i]];
    }
    return [NSArray arrayWithArray:result];
}

@end

// Documented as the algorithm of java.util.Random with the mask 0x5DEECE66D, giving the
// same sequence for the same seed. The constants are those of the Java API specification.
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

// GUESS: the seed stays what was set, however many numbers have been drawn.
- (uint64_t)seed
{
    return _seed;
}

- (void)setSeed:(uint64_t)seed
{
    _seed = seed;
    _state = (seed ^ kMultiplier) & kStateMask;
}

- (int32_t)nextBits:(int)bits
{
    _state = (_state * kMultiplier + kIncrement) & kStateMask;
    return (int32_t)(_state >> (48 - bits));
}

// GUESS: nextInt and nextIntWithUpperBound: are Java's nextInt() and nextInt(int). Apple
// documents the common sequence, not which method matches which.
- (NSInteger)nextInt
{
    return [self nextBits:32];
}

- (NSUInteger)nextIntWithUpperBound:(NSUInteger)upperBound
{
    // GUESS: java.util.Random takes a signed 32-bit bound above 0; larger bounds are
    // clamped to INT32_MAX, and 0 gives 0 without drawing.
    if (upperBound == 0) {
        return 0;
    }
    int32_t bound = upperBound > INT32_MAX ? INT32_MAX : (int32_t)upperBound;
    int32_t value = [self nextBits:31];
    if ((bound & -bound) == bound) {
        return (NSUInteger)(((int64_t)bound * value) >> 31);
    }
    // Java rejects the draws from the incomplete last range.
    while ((int64_t)value - value % bound + (bound - 1) > INT32_MAX) {
        value = [self nextBits:31];
    }
    return (NSUInteger)(value % bound);
}

// GUESS: nextUniform and nextBool are Java's nextFloat and nextBoolean. The GKRandom pages
// say that implementations typically derive both from nextIntWithUpperBound:, and give
// 1.0 as a possible value of nextUniform, which nextFloat never returns.
- (float)nextUniform
{
    return [self nextBits:24] / (float)(1 << 24);
}

- (BOOL)nextBool
{
    return [self nextBits:1] != 0;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    self = [super initWithCoder:coder];
    if (self != nil) {
        [self setSeed:(uint64_t)[coder decodeInt64ForKey:@"seed"]];
        if ([coder containsValueForKey:@"state"]) {
            _state = (uint64_t)[coder decodeInt64ForKey:@"state"] & kStateMask;
        }
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [super encodeWithCoder:coder];
    [coder encodeInt64:(int64_t)_seed forKey:@"seed"];
    [coder encodeInt64:(int64_t)_state forKey:@"state"];
}

- (id)copyWithZone:(NSZone *)zone
{
    GKLinearCongruentialRandomSource *copy = [[[self class] allocWithZone:zone] initWithSeed:_seed];
    if (copy != nil) {
        copy->_state = _state;
    }
    return copy;
}

@end
