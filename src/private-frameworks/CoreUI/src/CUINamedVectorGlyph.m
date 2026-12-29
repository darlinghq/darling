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

// The font weights of glyph weights 1 (ultralight) to 9 (black), as the system fonts' weights go.
static const double glyphWeights[9] = { -0.8, -0.6, -0.4, 0, 0.23, 0.3, 0.4, 0.56, 0.62 };

@implementation CUINamedVectorGlyph

- (id)_initWithName:(NSString *)name rendition:(_CUICarRendition *)rendition store:(_CUICarStore *)store
                svg:(NSData *)svg pointSize:(double)pointSize
{
    if ((self = [super _initWithName: name rendition: rendition store: store]) == nil)
        return nil;
    _svgData = [svg retain];
    _scale = [store scaleOfRendition: rendition];
    _pointSize = pointSize;
    _glyphWeight = [store attribute: CUIAttributeGlyphWeight ofRendition: rendition];
    _glyphSize = [store attribute: CUIAttributeGlyphSize ofRendition: rendition];
    return self;
}

- (void)dealloc
{
    [_svgData release];
    [super dealloc];
}

- (double)scale
{
    return _scale;
}

- (double)pointSize
{
    return _pointSize;
}

- (NSInteger)glyphWeight
{
    return _glyphWeight;
}

- (NSInteger)glyphSize
{
    return _glyphSize;
}

- (double)glyphContinuousWeight
{
    return _glyphWeight >= 1 && _glyphWeight <= 9 ? glyphWeights[_glyphWeight - 1] : 0;
}

- (NSData *)_svgData
{
    return _svgData;
}

@end
