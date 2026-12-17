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
#import <ModelIO/MDLMeshBufferZone.h>
#import "_MDLInternal.h"

@implementation MDLMeshBufferData

@synthesize data = _data;
@synthesize zone = _zone;
@synthesize type = _type;
@synthesize allocator = _allocator;

- (instancetype)initWithType:(MDLMeshBufferType)type length:(NSUInteger)length
{
    MDLMeshBufferDataAllocator *defaultAllocator = [[MDLMeshBufferDataAllocator alloc] init];
    self = [self initWithType:type length:length allocator:defaultAllocator zone:nil];
    [defaultAllocator release];
    return self;
}

- (instancetype)initWithType:(MDLMeshBufferType)type data:(NSData *)data
{
    MDLMeshBufferDataAllocator *defaultAllocator = [[MDLMeshBufferDataAllocator alloc] init];
    self = [self initWithType:type data:data allocator:defaultAllocator zone:nil];
    [defaultAllocator release];
    return self;
}

- (instancetype)initWithType:(MDLMeshBufferType)type
                      length:(NSUInteger)length
                   allocator:(id<MDLMeshBufferAllocator>)allocator
                        zone:(id<MDLMeshBufferZone>)zone
{
    self = [super init];
    if (self != nil) {
        _type = type;
        _data = [[NSMutableData alloc] initWithLength:length];
        _allocator = [allocator retain];
        _zone = [zone retain];
        _name = nil;
    }
    return self;
}

- (instancetype)initWithType:(MDLMeshBufferType)type
                        data:(NSData *)data
                   allocator:(id<MDLMeshBufferAllocator>)allocator
                        zone:(id<MDLMeshBufferZone>)zone
{
    self = [super init];
    if (self != nil) {
        _type = type;
        _data = data ? [[NSMutableData alloc] initWithData:data] : [[NSMutableData alloc] init];
        _allocator = [allocator retain];
        _zone = [zone retain];
        _name = nil;
    }
    return self;
}

- (void)dealloc
{
    [_zone release];
    [_data release];
    [_name release];
    [_allocator release];
    [super dealloc];
}

- (NSUInteger)length
{
    return [_data length];
}

- (void)fillData:(NSData *)data offset:(NSUInteger)offset
{
    // Compare against the remaining space rather than offset + length, which can wrap.
    if (data == nil || data.length == 0 || offset >= _data.length) {
        return;
    }
    NSUInteger available = _data.length - offset;
    NSUInteger copyLength = data.length < available ? data.length : available;
    [_data replaceBytesInRange:NSMakeRange(offset, copyLength) withBytes:[data bytes]];
}

- (MDLMeshBufferMap *)map
{
    void *bytes = [_data mutableBytes];
    // The block copy retains capturedSelf on purpose: it keeps the data alive for the map's lifetime.
    MDLMeshBufferData *capturedSelf = self;
    MDLMeshBufferMap *mapObj = [[MDLMeshBufferMap alloc] initWithBytes:bytes deallocator:^{
        (void)capturedSelf;
    }];
    return [mapObj autorelease];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [[[self class] allocWithZone:zone] initWithType:_type
                                                     data:_data
                                                allocator:_allocator
                                                     zone:_zone];
}

@end
