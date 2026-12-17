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

@implementation MDLVertexAttributeData

@synthesize map = _map;
@synthesize dataStart = _dataStart;
@synthesize stride = _stride;
@synthesize format = _format;
@synthesize bufferSize = _bufferSize;

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _map = nil;
        _dataStart = NULL;
        _stride = 0;
        _format = MDLVertexFormatInvalid;
        _bufferSize = 0;
    }
    return self;
}

- (void)dealloc
{
    [_map release];
    [super dealloc];
}

@end
