/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

// How CUICatalog makes its lookups. Not exported.

#import <CoreUI/CUINamedLookup.h>
#import <CoreUI/CUINamedImage.h>
#import <CoreUI/CUINamedVectorImage.h>
#import <CoreUI/CUINamedVectorPDFImage.h>
#import <CoreUI/CUINamedVectorSVGImage.h>
#import <CoreUI/CUINamedVectorGlyph.h>
#import <CoreUI/CUINamedColor.h>
#import <CoreUI/CUINamedData.h>
#import "CUICarStore.h"

@interface CUINamedLookup (CUIPrivate)
- (id)_initWithName:(NSString *)name rendition:(_CUICarRendition *)rendition store:(_CUICarStore *)store;
@end

@interface CUINamedImage (CUIPrivate)
- (id)_initWithName:(NSString *)name rendition:(_CUICarRendition *)rendition store:(_CUICarStore *)store
              image:(CGImageRef)image;
@end

@interface CUINamedVectorImage (CUIPrivate)
- (id)_initWithName:(NSString *)name rendition:(_CUICarRendition *)rendition store:(_CUICarStore *)store
           document:(NSData *)document;
- (NSData *)_document;
@end

@interface CUINamedVectorGlyph (CUIPrivate)
- (id)_initWithName:(NSString *)name rendition:(_CUICarRendition *)rendition store:(_CUICarStore *)store
                svg:(NSData *)svg pointSize:(double)pointSize;
@end

@interface CUINamedColor (CUIPrivate)
- (id)_initWithName:(NSString *)name color:(_CUICarColor *)color store:(_CUICarStore *)store;
@end

@interface CUINamedData (CUIPrivate)
- (id)_initWithName:(NSString *)name rendition:(_CUICarRendition *)rendition store:(_CUICarStore *)store;
@end
