/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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
#import <ModelIO/MDLNamed.h>
#import <ModelIO/MDLObjectContainerComponent.h>

// A node of a scene graph: a mesh, a camera, a light, or a plain group.
@interface MDLObject : NSObject <MDLNamed>

- (void)addChild:(MDLObject *)child;

@property (nonatomic, copy) NSString *name;
@property (nonatomic, retain) id<MDLObjectContainerComponent> children;
@property (nonatomic, assign) MDLObject *parent;

@end
