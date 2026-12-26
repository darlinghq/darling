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
#import <ModelIO/MDLMeshBufferAllocator.h>
#import <ModelIO/MDLObject.h>
#import <ModelIO/MDLVertexDescriptor.h>

// The key of a loading option that asks for the topology of the file to be kept as it is.
FOUNDATION_EXPORT NSString * const MDLAssetLoadingOptionPreserveTopology;

// A collection of objects, usually read from a file.
@interface MDLAsset : NSObject <NSFastEnumeration>

// The file name extensions that initWithURL:... can read.
+ (BOOL)canImportFileExtension:(NSString *)extension;

- (instancetype)initWithBufferAllocator:(id<MDLMeshBufferAllocator>)bufferAllocator;
- (instancetype)initWithURL:(NSURL *)URL
           vertexDescriptor:(MDLVertexDescriptor *)vertexDescriptor
            bufferAllocator:(id<MDLMeshBufferAllocator>)bufferAllocator;

- (void)addObject:(MDLObject *)object;
- (MDLObject *)objectAtIndex:(NSUInteger)index;
- (MDLObject *)objectAtIndexedSubscript:(NSUInteger)index;
- (NSArray<MDLObject *> *)childObjectsOfClass:(Class)objectClass;
- (void)loadTextures;

@property (nonatomic, readonly, copy) NSURL *URL;
@property (nonatomic, readonly) NSUInteger count;

@end
