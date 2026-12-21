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

#import <ModelIO/MDLMeshBufferData.h>
#import <ModelIO/MDLMeshBufferDataAllocator.h>
#import <ModelIO/MDLMeshBufferMap.h>
#import "MDLInternal.h"

#ifdef __LP64__
@implementation MDLMeshBufferData {
    NSMutableData *_storage;
    MDLMeshBufferType _type;
    NSString *_name;
    id<MDLMeshBufferAllocator> _allocator;
    id<MDLMeshBufferZone> _zone;
}

- (instancetype)initWithType:(MDLMeshBufferType)type length:(NSUInteger)length
{
    return [self initWithType:type data:[NSMutableData dataWithLength:length] allocator:nil zone:nil];
}

- (instancetype)initWithType:(MDLMeshBufferType)type data:(NSData *)data
{
    return [self initWithType:type data:data allocator:nil zone:nil];
}

- (instancetype)initWithType:(MDLMeshBufferType)type
                        data:(NSData *)data
                   allocator:(id<MDLMeshBufferAllocator>)allocator
                        zone:(id<MDLMeshBufferZone>)zone
{
    if ((self = [super init]))
    {
        _type = type;
        _storage = data != nil ? [data mutableCopy] : [[NSMutableData alloc] init];
        _allocator = [allocator retain];
        _zone = [zone retain];
    }
    return self;
}

- (void)dealloc
{
    [_storage release];
    [_name release];
    [_allocator release];
    [_zone release];
    [super dealloc];
}

- (NSData *)data
{
    return _storage;
}

- (NSUInteger)length
{
    return _storage.length;
}

- (MDLMeshBufferType)type
{
    return _type;
}

// A buffer made on its own reports the shared default allocator
- (id<MDLMeshBufferAllocator>)allocator
{
    if (_allocator != nil)
        return _allocator;
    static MDLMeshBufferDataAllocator *shared;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        shared = [[MDLMeshBufferDataAllocator alloc] init];
    });
    return shared;
}

- (id<MDLMeshBufferZone>)zone
{
    return _zone;
}

- (NSString *)name
{
    return _name;
}

- (void)setName:(NSString *)name
{
    if (_name != name)
    {
        [_name release];
        _name = [name copy];
    }
}

- (void)fillData:(NSData *)data offset:(NSUInteger)offset
{
    // Data that does not fit is dropped rather than written past the end of the buffer.
    if (offset >= _storage.length)
        return;
    NSUInteger count = MIN(data.length, _storage.length - offset);
    memcpy((char *) _storage.mutableBytes + offset, data.bytes, count);
}

- (MDLMeshBufferMap *)map
{
    // The bytes belong to the buffer, which the map keeps alive.
    NSMutableData *storage = [_storage retain];
    return [[[MDLMeshBufferMap alloc] initWithBytes:storage.mutableBytes deallocator:^{
        [storage release];
    }] autorelease];
}

- (id)copyWithZone:(NSZone *)zone
{
    MDLMeshBufferData *copy = [[MDLMeshBufferData allocWithZone:zone] initWithType:_type data:_storage allocator:_allocator zone:_zone];
    copy.name = _name;
    return copy;
}

MDL_STUB_FORWARDING

@end

#else

@implementation MDLMeshBufferData

MDL_STUB_FORWARDING

@end

#endif
