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

#import <ModelIO/MDLMeshBufferMap.h>
#import "MDLInternal.h"

#ifdef __LP64__
@implementation MDLMeshBufferMap {
    void *_bytes;
    void (^_deallocator)(void);
}

- (instancetype)initWithBytes:(void *)bytes deallocator:(void (^)(void))deallocator
{
    if ((self = [super init]))
    {
        _bytes = bytes;
        _deallocator = [deallocator copy];
    }
    return self;
}

- (void)dealloc
{
    if (_deallocator != nil)
    {
        _deallocator();
        [_deallocator release];
    }
    [super dealloc];
}

- (void *)bytes
{
    return _bytes;
}

MDL_STUB_FORWARDING

@end

#else

@implementation MDLMeshBufferMap

MDL_STUB_FORWARDING

@end

#endif
