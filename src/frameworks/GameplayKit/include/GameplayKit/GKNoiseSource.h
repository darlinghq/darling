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

#ifndef _GAMEPLAYKIT_GKNOISESOURCE_H_
#define _GAMEPLAYKIT_GKNOISESOURCE_H_

#import <GameplayKit/GameplayKitBase.h>

NS_ASSUME_NONNULL_BEGIN

GK_DEFAULT GK_BASE_AVAILABILITY_2
@interface GKNoiseSource : NSObject
@end

GK_DEFAULT GK_BASE_AVAILABILITY_2
@interface GKCoherentNoiseSource : GKNoiseSource
{
@private
    double _frequency;
    NSInteger _octaveCount;
    double _lacunarity;
    int32_t _seed;
}

@property (nonatomic) double frequency;
@property (nonatomic) NSInteger octaveCount;
@property (nonatomic) double lacunarity;
@property (nonatomic) int32_t seed;

@end

GK_DEFAULT GK_BASE_AVAILABILITY_2
@interface GKRidgedNoiseSource : GKCoherentNoiseSource

+ (instancetype)ridgedNoiseSourceWithFrequency:(double)frequency
                                   octaveCount:(NSInteger)octaveCount
                                    lacunarity:(double)lacunarity
                                          seed:(int32_t)seed;
- (instancetype)initWithFrequency:(double)frequency
                      octaveCount:(NSInteger)octaveCount
                       lacunarity:(double)lacunarity
                             seed:(int32_t)seed NS_DESIGNATED_INITIALIZER;

@end

NS_ASSUME_NONNULL_END

#endif /* _GAMEPLAYKIT_GKNOISESOURCE_H_ */
