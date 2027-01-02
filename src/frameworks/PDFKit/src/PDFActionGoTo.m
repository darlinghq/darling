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

#import <PDFKit/PDFActionGoTo.h>
#import <PDFKit/PDFDestination.h>
#import "PDFAnnotationInternal.h"

@implementation PDFActionGoTo

- (instancetype)initWithDestination:(PDFDestination *)destination
{
    if ((self = [super init]))
        _destination = [destination retain];
    return self;
}

- (void)dealloc
{
    [_destination release];
    [super dealloc];
}

- (PDFDestination *)destination
{
    return _destination;
}

- (void)setDestination:(PDFDestination *)destination
{
    [self _darlingSetChanged];
    [destination retain];
    [_destination release];
    _destination = destination;
}

- (NSString *)type
{
    return @"GoTo";
}

- (id)copyWithZone:(NSZone *)zone
{
    PDFActionGoTo *copy = [super copyWithZone: zone];
    copy->_destination = [_destination retain];
    return copy;
}

@end
