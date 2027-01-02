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

#import <PDFKit/PDFActionURL.h>
#import "PDFAnnotationInternal.h"

@implementation PDFActionURL

- (instancetype)initWithURL:(NSURL *)url
{
    if ((self = [super init]))
        _url = [url copy];
    return self;
}

- (void)dealloc
{
    [_url release];
    [super dealloc];
}

- (NSURL *)URL
{
    return _url;
}

- (void)setURL:(NSURL *)url
{
    [self _darlingSetChanged];
    NSURL *copy = [url copy];
    [_url release];
    _url = copy;
}

- (NSString *)type
{
    return @"URI";
}

- (id)copyWithZone:(NSZone *)zone
{
    PDFActionURL *copy = [super copyWithZone: zone];
    copy->_url = [_url copy];
    return copy;
}

@end
