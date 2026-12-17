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

@implementation MDLVertexBufferLayout

@synthesize stride = _stride;

- (instancetype)init
{
    return [self initWithStride:0];
}

- (instancetype)initWithStride:(NSUInteger)stride
{
    self = [super init];
    if (self != nil) {
        _stride = stride;
    }
    return self;
}

- (id)copyWithZone:(NSZone *)zone
{
    return [[[self class] allocWithZone:zone] initWithStride:_stride];
}

- (BOOL)isEqual:(id)object
{
    if (object == self) {
        return YES;
    }
    if (![object isKindOfClass:[MDLVertexBufferLayout class]]) {
        return NO;
    }
    MDLVertexBufferLayout *other = (MDLVertexBufferLayout *)object;
    return _stride == other->_stride;
}

- (NSUInteger)hash
{
    return _stride;
}

@end
