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

#import <Foundation/Foundation.h>
#import <ModelIO/ModelIOExports.h>
#import <ModelIO/MDLMeshBufferMap.h>

@protocol MDLMeshBufferAllocator;
@protocol MDLMeshBufferZone;

typedef NS_ENUM(NSUInteger, MDLMeshBufferType) {
    MDLMeshBufferTypeVertex = 1,
    MDLMeshBufferTypeIndex = 2,
    MDLMeshBufferTypeCustom = 3,
};

// A buffer of vertex or index data owned by a mesh.
@protocol MDLMeshBuffer <NSObject, NSCopying>

@property (nonatomic, readonly) NSUInteger length;
@property (nonatomic, readonly, retain) id<MDLMeshBufferAllocator> allocator;
@property (nonatomic, readonly, retain, nullable) id<MDLMeshBufferZone> zone;
@property (nonatomic, readonly) MDLMeshBufferType type;

- (void)fillData:(NSData *)data offset:(NSUInteger)offset;
- (nullable MDLMeshBufferMap *)map;

@end
