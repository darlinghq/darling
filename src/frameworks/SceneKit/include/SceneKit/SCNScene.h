/*
 This file is part of Darling.

 Copyright (C) 2023 Darling Team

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

#include <Foundation/Foundation.h>

@class SCNNode;

@interface SCNScene : NSObject
{
    SCNNode *_rootNode;
}

// Loads a .scn scene archive and restores its scene graph as data: nothing in the scene is rendered or
// simulated. The name is relative to the resources of the main bundle and may include a directory such as
// "art.scnassets/ship.scn". These return nil if the scene cannot be loaded.
+ (instancetype)sceneNamed:(NSString *)name;
+ (instancetype)sceneNamed:(NSString *)name inDirectory:(NSString *)directory options:(NSDictionary *)options;
// The error is set when the file cannot be read or is not a scene archive (domain SCNErrorDomain, code
// SCNSceneSourceStatusError; the error of a failed read is its underlying error).
+ (instancetype)sceneWithURL:(NSURL *)url options:(NSDictionary *)options error:(NSError **)error;

@property (nonatomic, readonly, retain) SCNNode *rootNode;

@end
