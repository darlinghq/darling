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

@implementation CUINamedColor

- (id)_initWithName:(NSString *)name color:(_CUICarColor *)color store:(_CUICarStore *)store
{
    if ((self = [super _initWithName: name rendition: color->rendition store: store]) == nil)
        return nil;
    CGColorSpaceRef space = CGColorSpaceCreateWithName(color->colorSpaceName);
    if (space == NULL) {
        [self release];
        return nil;
    }
    _cgColor = CGColorCreate(space, color->components);
    CGColorSpaceRelease(space);
    _systemColorName = [color->systemColorName copy];
    if (_cgColor == NULL) {
        [self release];
        return nil;
    }
    return self;
}

- (void)dealloc
{
    CGColorRelease(_cgColor);
    [_systemColorName release];
    [super dealloc];
}

- (CGColorRef)cgColor
{
    return _cgColor;
}

- (NSString *)systemColorName
{
    return _systemColorName;
}

@end
