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

#import <PDFKit/PDFActionNamed.h>
#import "PDFAnnotationInternal.h"

@implementation PDFActionNamed

- (instancetype)initWithName:(PDFActionNamedName)name
{
    if ((self = [super init]))
        _name = name;
    return self;
}

- (PDFActionNamedName)name
{
    return _name;
}

- (void)setName:(PDFActionNamedName)name
{
    [self _darlingSetChanged];
    _name = name;
}

- (NSString *)type
{
    return @"Named";
}

- (id)copyWithZone:(NSZone *)zone
{
    PDFActionNamed *copy = [super copyWithZone: zone];
    copy->_name = _name;
    return copy;
}

@end
