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

#ifndef _GAMEPLAYKIT_GKRANDOMSOURCE_H_
#define _GAMEPLAYKIT_GKRANDOMSOURCE_H_

#import <GameplayKit/GKRandom.h>

NS_ASSUME_NONNULL_BEGIN

GK_DEFAULT GK_BASE_AVAILABILITY
@interface GKRandomSource : NSObject <GKRandom, NSSecureCoding, NSCopying>

+ (GKRandomSource *)sharedRandom;
- (instancetype)init;
- (instancetype)initWithCoder:(NSCoder *)coder;
- (NSArray *)arrayByShufflingObjectsInArray:(NSArray *)array;

@end

GK_DEFAULT GK_BASE_AVAILABILITY
@interface GKLinearCongruentialRandomSource : GKRandomSource
{
@private
    uint64_t _seed;
}

// The generator's state: it changes with every draw (macOS SDK, GameplayKit/GKRandomSource.h).
@property (nonatomic, assign) uint64_t seed;

- (instancetype)init;
- (instancetype)initWithSeed:(uint64_t)seed;

@end

NS_ASSUME_NONNULL_END

#endif /* _GAMEPLAYKIT_GKRANDOMSOURCE_H_ */
