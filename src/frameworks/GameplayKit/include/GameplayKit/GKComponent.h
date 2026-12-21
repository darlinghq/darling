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

#ifndef _GAMEPLAYKIT_GKCOMPONENT_H_
#define _GAMEPLAYKIT_GKCOMPONENT_H_

#import <GameplayKit/GameplayKitBase.h>

NS_ASSUME_NONNULL_BEGIN

@class GKEntity;

GK_DEFAULT GK_BASE_AVAILABILITY
@interface GKComponent : NSObject <NSCopying, NSSecureCoding>
{
@private
    GKEntity *_entity;
}

@property (nullable, nonatomic, readonly, weak) GKEntity *entity;

- (void)updateWithDeltaTime:(NSTimeInterval)seconds;
- (void)didAddToEntity;
- (void)willRemoveFromEntity;

@end

NS_ASSUME_NONNULL_END

#endif /* _GAMEPLAYKIT_GKCOMPONENT_H_ */
