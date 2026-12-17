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

#ifndef _GAMEPLAYKIT_GKSKNODECOMPONENT_H_
#define _GAMEPLAYKIT_GKSKNODECOMPONENT_H_

#import <GameplayKit/GKComponent.h>
#import <GameplayKit/GKAgent.h>

NS_ASSUME_NONNULL_BEGIN

@class SKNode;

GK_DEFAULT GK_BASE_AVAILABILITY_2
@interface GKSKNodeComponent : GKComponent <GKAgentDelegate>
{
@private
    SKNode *_node;
}

+ (instancetype)componentWithNode:(SKNode *)node;
- (instancetype)initWithNode:(SKNode *)node;

@property (nonatomic, strong) SKNode *node;

@end

NS_ASSUME_NONNULL_END

#endif /* _GAMEPLAYKIT_GKSKNODECOMPONENT_H_ */
