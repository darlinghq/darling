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

#import <ModelIO/MDLVertexAttributeData.h>
#import "MDLInternal.h"

#ifdef __LP64__
@implementation MDLVertexAttributeData {
    MDLMeshBufferMap *_map;
    void *_dataStart;
    NSUInteger _stride;
    MDLVertexFormat _format;
    NSUInteger _bufferSize;
}

- (void)dealloc
{
    [_map release];
    [super dealloc];
}

- (MDLMeshBufferMap *)map
{
    return _map;
}

- (void)setMap:(MDLMeshBufferMap *)map
{
    if (_map != map)
    {
        [_map release];
        _map = [map retain];
    }
}

- (void *)dataStart
{
    return _dataStart;
}

- (void)setDataStart:(void *)dataStart
{
    _dataStart = dataStart;
}

- (NSUInteger)stride
{
    return _stride;
}

- (void)setStride:(NSUInteger)stride
{
    _stride = stride;
}

- (MDLVertexFormat)format
{
    return _format;
}

- (void)setFormat:(MDLVertexFormat)format
{
    _format = format;
}

- (NSUInteger)bufferSize
{
    return _bufferSize;
}

- (void)setBufferSize:(NSUInteger)bufferSize
{
    _bufferSize = bufferSize;
}

MDL_STUB_FORWARDING

@end

#else

@implementation MDLVertexAttributeData

MDL_STUB_FORWARDING

@end

#endif
