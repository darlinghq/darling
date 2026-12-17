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

#import <ModelIO/MDLVertexAttribute.h>
#import "_MDLInternal.h"
#include <stdint.h>
#include <string.h>

NSUInteger _MDLVertexFormatByteSize(MDLVertexFormat format)
{
    if (format == MDLVertexFormatInvalid) {
        return 0;
    }
    if (format == MDLVertexFormatInt1010102Normalized ||
        format == MDLVertexFormatUInt1010102Normalized) {
        return 4;
    }
    if ((format & MDLVertexFormatPackedBit) != 0) {
        return 4;
    }

    NSUInteger count = format & 0xFF;
    NSUInteger base = format & 0xF0000;
    switch (base) {
        case MDLVertexFormatUCharBits:
        case MDLVertexFormatCharBits:
        case MDLVertexFormatUCharNormalizedBits:
        case MDLVertexFormatCharNormalizedBits:
            return count;
        case MDLVertexFormatUShortBits:
        case MDLVertexFormatShortBits:
        case MDLVertexFormatUShortNormalizedBits:
        case MDLVertexFormatShortNormalizedBits:
        case MDLVertexFormatHalfBits:
            return count * 2;
        case MDLVertexFormatUIntBits:
        case MDLVertexFormatIntBits:
        case MDLVertexFormatFloatBits:
            return count * 4;
        default:
            return 0;
    }
}

@implementation MDLVertexAttribute

@synthesize name = _name;
@synthesize format = _format;
@synthesize offset = _offset;
@synthesize bufferIndex = _bufferIndex;
@synthesize time = _time;
@synthesize initializationValue = _initializationValue;

- (instancetype)init
{
    return [self initWithName:@""
                       format:MDLVertexFormatInvalid
                       offset:0
                  bufferIndex:0];
}

- (instancetype)initWithName:(NSString *)name
                      format:(MDLVertexFormat)format
                      offset:(NSUInteger)offset
                 bufferIndex:(NSUInteger)bufferIndex
{
    self = [super init];
    if (self != nil) {
        _name = name ? [name copy] : [@"" copy];
        _format = format;
        _offset = offset;
        _bufferIndex = bufferIndex;
        _time = 0.0;
        _initializationValue = (vector_float4){0.0f, 0.0f, 0.0f, 1.0f};
    }
    return self;
}

- (void)dealloc
{
    [_name release];
    [super dealloc];
}

- (void)setName:(NSString *)name
{
    NSString *copied = name ? [name copy] : [@"" copy];
    [_name release];
    _name = copied;
}

- (id)copyWithZone:(NSZone *)zone
{
    MDLVertexAttribute *copy = [[[self class] allocWithZone:zone] initWithName:_name
                                                                        format:_format
                                                                        offset:_offset
                                                                   bufferIndex:_bufferIndex];
    if (copy != nil) {
        copy.time = _time;
        copy.initializationValue = _initializationValue;
    }
    return copy;
}

- (BOOL)isEqual:(id)object
{
    if (object == self) {
        return YES;
    }
    if (![object isKindOfClass:[MDLVertexAttribute class]]) {
        return NO;
    }
    MDLVertexAttribute *other = (MDLVertexAttribute *)object;
    if (_format != other->_format ||
        _offset != other->_offset ||
        _bufferIndex != other->_bufferIndex ||
        _time != other->_time) {
        return NO;
    }
    if (!(_name == other->_name || [_name isEqualToString:other->_name])) {
        return NO;
    }
    return _initializationValue.x == other->_initializationValue.x &&
           _initializationValue.y == other->_initializationValue.y &&
           _initializationValue.z == other->_initializationValue.z &&
           _initializationValue.w == other->_initializationValue.w;
}

- (NSUInteger)hash
{
    NSUInteger h = [_name hash];
    h ^= (NSUInteger)_format * 2654435761u;
    h ^= _offset << 3;
    h ^= _bufferIndex << 7;
    uint64_t timeBits = 0;
    double time = _time == 0.0 ? 0.0 : _time;
    memcpy(&timeBits, &time, sizeof(timeBits));
    h ^= (NSUInteger)timeBits;
    uint32_t vecBits[4] = {0, 0, 0, 0};
    // -0.0 == 0.0 under isEqual:, so both must hash alike.
    float comps[4] = {
        _initializationValue.x == 0.0f ? 0.0f : _initializationValue.x,
        _initializationValue.y == 0.0f ? 0.0f : _initializationValue.y,
        _initializationValue.z == 0.0f ? 0.0f : _initializationValue.z,
        _initializationValue.w == 0.0f ? 0.0f : _initializationValue.w
    };
    memcpy(vecBits, comps, sizeof(vecBits));
    for (int i = 0; i < 4; i++) {
        h ^= (NSUInteger)vecBits[i] << (i * 5);
    }
    return h;
}

@end
