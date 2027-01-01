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

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>

@class CUINamedColor, CUINamedData, CUINamedImage, CUINamedVectorGlyph, CUINamedVectorImage;

// A compiled asset catalog (an Assets.car file made by actool).
//
// Lookups take the name of an appearance: they give the rendition made for the appearance of that name when the
// catalog lists it (NSAppearanceNameDarkAqua, UIAppearanceDark, ...), else the one for the default appearance,
// and nothing when the asset has no rendition for the appearance asked for. The idiom and gamut are preferences:
// a rendition for another idiom or gamut serves when there is none for the one asked for.
@interface CUICatalog : NSObject {
    id _store;
    NSURL *_url;
}

// The catalog Assets.car of the bundle's resources, opened once per file; nil if the bundle has none.
+ (instancetype)defaultUICatalogForBundle:(NSBundle *)bundle;

- (instancetype)initWithURL:(NSURL *)url error:(NSError **)error;
// The catalog <name>.car of the bundle's resources.
- (instancetype)initWithName:(NSString *)name fromBundle:(NSBundle *)bundle;
- (instancetype)initWithName:(NSString *)name fromBundle:(NSBundle *)bundle error:(NSError **)error;

- (NSArray<NSString *> *)allImageNames;
- (NSArray<NSString *> *)appearanceNames;

- (CUINamedColor *)colorWithName:(NSString *)name
                    displayGamut:(NSInteger)gamut
                     deviceIdiom:(NSInteger)idiom
                  appearanceName:(NSString *)appearanceName;

// The bitmap rendition of the scale: the largest one up to it, else the smallest one.
- (CUINamedImage *)imageWithName:(NSString *)name scaleFactor:(double)scaleFactor;
- (CUINamedImage *)imageWithName:(NSString *)name scaleFactor:(double)scaleFactor deviceIdiom:(NSInteger)idiom;
- (CUINamedImage *)imageWithName:(NSString *)name
                     scaleFactor:(double)scaleFactor
                     deviceIdiom:(NSInteger)idiom
                  appearanceName:(NSString *)appearanceName;
- (CUINamedImage *)imageWithName:(NSString *)name
                     scaleFactor:(double)scaleFactor
                    displayGamut:(NSInteger)gamut
                 layoutDirection:(NSInteger)layoutDirection
                  appearanceName:(NSString *)appearanceName
                          locale:(NSLocale *)locale;
// Every bitmap rendition of the image set.
- (NSArray<CUINamedImage *> *)imagesWithName:(NSString *)name;

// The PDF or SVG rendition of an image set that keeps its vector data.
- (CUINamedVectorImage *)namedVectorImageWithName:(NSString *)name
                                      scaleFactor:(double)scaleFactor
                                     displayGamut:(NSInteger)gamut
                                  layoutDirection:(NSInteger)layoutDirection
                                   appearanceName:(NSString *)appearanceName;

// The glyph of a custom symbol for the weight (1 to 9) and size (1 to 3), or the nearest ones the symbol has.
- (CUINamedVectorGlyph *)namedVectorGlyphWithName:(NSString *)name
                                      scaleFactor:(double)scaleFactor
                                      deviceIdiom:(NSInteger)idiom
                                  layoutDirection:(NSInteger)layoutDirection
                                        glyphSize:(NSInteger)glyphSize
                                      glyphWeight:(NSInteger)glyphWeight
                                   glyphPointSize:(double)glyphPointSize
                                   appearanceName:(NSString *)appearanceName;
- (CUINamedVectorGlyph *)namedVectorGlyphWithName:(NSString *)name
                                      scaleFactor:(double)scaleFactor
                                      deviceIdiom:(NSInteger)idiom
                                  layoutDirection:(NSInteger)layoutDirection
                                        glyphSize:(NSInteger)glyphSize
                                      glyphWeight:(NSInteger)glyphWeight
                                   glyphPointSize:(double)glyphPointSize
                                   appearanceName:(NSString *)appearanceName
                                           locale:(NSLocale *)locale;

- (CUINamedData *)dataWithName:(NSString *)name;

@end
