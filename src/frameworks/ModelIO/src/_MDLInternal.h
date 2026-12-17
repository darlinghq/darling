/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#ifndef _MODELIO_INTERNAL_H_
#define _MODELIO_INTERNAL_H_

#import <ModelIO/MDLVertexAttribute.h>
#import <ModelIO/MDLMeshBufferData.h>
#import <ModelIO/MDLMeshBufferZoneDefault.h>

__attribute__((visibility("hidden")))
NSUInteger _MDLVertexFormatByteSize(MDLVertexFormat format);

@interface MDLMeshBufferZoneDefault (MDLInternal)
- (instancetype)initWithCapacity:(NSUInteger)capacity
                       allocator:(id<MDLMeshBufferAllocator>)allocator;
@end

@interface MDLMeshBufferData (MDLInternal)
- (instancetype)initWithType:(MDLMeshBufferType)type
                      length:(NSUInteger)length
                   allocator:(nullable id<MDLMeshBufferAllocator>)allocator
                        zone:(nullable id<MDLMeshBufferZone>)zone;
- (instancetype)initWithType:(MDLMeshBufferType)type
                        data:(nullable NSData *)data
                   allocator:(nullable id<MDLMeshBufferAllocator>)allocator
                        zone:(nullable id<MDLMeshBufferZone>)zone;
@end

#endif /* _MODELIO_INTERNAL_H_ */
