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

#ifndef _GAMEPLAYKIT_GKRANDOMDISTRIBUTION_H_
#define _GAMEPLAYKIT_GKRANDOMDISTRIBUTION_H_

#import <GameplayKit/GKRandom.h>
#import <GameplayKit/GKRandomSource.h>

NS_ASSUME_NONNULL_BEGIN

GK_DEFAULT GK_BASE_AVAILABILITY
@interface GKRandomDistribution : NSObject <GKRandom>
{
@protected
    id<GKRandom> _source;
    NSInteger _lowestValue;
    NSInteger _highestValue;
}

@property (nonatomic, readonly) NSInteger lowestValue;
@property (nonatomic, readonly) NSInteger highestValue;
@property (nonatomic, readonly) NSUInteger numberOfPossibleOutcomes;

- (instancetype)initWithRandomSource:(id<GKRandom>)source lowestValue:(NSInteger)lowestInclusive highestValue:(NSInteger)highestInclusive NS_DESIGNATED_INITIALIZER;

- (NSInteger)nextInt;
- (NSUInteger)nextIntWithUpperBound:(NSUInteger)upperBound;
- (float)nextUniform;
- (BOOL)nextBool;

+ (instancetype)distributionWithLowestValue:(NSInteger)lowestInclusive highestValue:(NSInteger)highestInclusive;
+ (instancetype)distributionForDieWithSideCount:(NSInteger)sideCount;
+ (instancetype)d6;
+ (instancetype)d20;

@end

GK_DEFAULT GK_BASE_AVAILABILITY
@interface GKGaussianDistribution : GKRandomDistribution
{
@private
    float _mean;
    float _deviation;
}

@property (nonatomic, readonly) float mean;
@property (nonatomic, readonly) float deviation;

- (instancetype)initWithRandomSource:(id<GKRandom>)source lowestValue:(NSInteger)lowestInclusive highestValue:(NSInteger)highestInclusive NS_DESIGNATED_INITIALIZER;
- (instancetype)initWithRandomSource:(id<GKRandom>)source mean:(float)mean deviation:(float)deviation NS_DESIGNATED_INITIALIZER;

@end

GK_DEFAULT GK_BASE_AVAILABILITY
@interface GKShuffledDistribution : GKRandomDistribution
{
@private
    NSMutableArray<NSNumber *> *_deck;
    NSUInteger _cursor;
}

@end

NS_ASSUME_NONNULL_END

#endif /* _GAMEPLAYKIT_GKRANDOMDISTRIBUTION_H_ */
