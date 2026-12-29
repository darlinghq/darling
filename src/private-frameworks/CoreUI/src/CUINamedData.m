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

#import "CUINamedPrivate.h"

@implementation CUINamedData

- (id)_initWithName:(NSString *)name rendition:(_CUICarRendition *)rendition store:(_CUICarStore *)store
{
    if ((self = [super _initWithName: name rendition: rendition store: store]) == nil)
        return nil;
    _data = [[store payloadOfRendition: rendition] retain];
    _utiType = [[store typeIdentifierOfRendition: rendition] copy];
    if (_data == nil) {
        [self release];
        return nil;
    }
    return self;
}

- (void)dealloc
{
    [_data release];
    [_utiType release];
    [super dealloc];
}

- (NSData *)data
{
    return _data;
}

- (NSString *)utiType
{
    return _utiType;
}

@end
