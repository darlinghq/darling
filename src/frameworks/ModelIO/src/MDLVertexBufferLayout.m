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

#import <ModelIO/MDLVertexBufferLayout.h>
#import "MDLInternal.h"

#ifdef __LP64__
@implementation MDLVertexBufferLayout {
    NSUInteger _stride;
}

- (instancetype)init
{
    return [self initWithStride:0];
}

- (instancetype)initWithStride:(NSUInteger)stride
{
    if ((self = [super init]))
        _stride = stride;
    return self;
}

- (NSUInteger)stride
{
    return _stride;
}

- (void)setStride:(NSUInteger)stride
{
    _stride = stride;
}

- (id)copyWithZone:(NSZone *)zone
{
    return [[MDLVertexBufferLayout allocWithZone:zone] initWithStride:_stride];
}

- (BOOL)isEqual:(id)object
{
    return object == self || ([object isKindOfClass:[MDLVertexBufferLayout class]] &&
                              _stride == ((MDLVertexBufferLayout *) object)->_stride);
}

- (NSUInteger)hash
{
    return _stride;
}

MDL_STUB_FORWARDING

@end

#else

@implementation MDLVertexBufferLayout

MDL_STUB_FORWARDING

@end

#endif
