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

@class CUINamedColor, CUINamedImage, CUINamedVectorGlyph;

@interface CUICatalog : NSObject {
    NSURL *_catalogURL;
@private
    BOOL _catalogParsed;
    id _carArchive;
}

- (instancetype)initWithURL:(NSURL *)url error:(NSError **)error;
- (instancetype)initWithName:(NSString *)name fromBundle:(NSBundle *)bundle error:(NSError **)error;
+ (instancetype)defaultUICatalogForBundle:(NSBundle *)bundle;
+ (instancetype)systemUICatalog;
- (NSArray *)appearanceNames;
- (CUINamedColor *)colorWithName:(NSString *)name
                    displayGamut:(NSInteger)gamut
                     deviceIdiom:(NSInteger)idiom
                  appearanceName:(NSString *)appearanceName;
- (CUINamedImage *)imageWithName:(NSString *)name
                     scaleFactor:(double)scaleFactor
                    displayGamut:(NSInteger)gamut
                 layoutDirection:(NSInteger)layoutDirection
                  appearanceName:(NSString *)appearanceName
                          locale:(NSLocale *)locale;
- (CUINamedVectorGlyph *)namedVectorGlyphWithName:(NSString *)name
                                      scaleFactor:(double)scaleFactor
                                      deviceIdiom:(NSInteger)idiom
                                  layoutDirection:(NSInteger)layoutDirection
                                        glyphSize:(NSInteger)glyphSize
                                      glyphWeight:(NSInteger)glyphWeight
                                   glyphPointSize:(double)glyphPointSize
                                   appearanceName:(NSString *)appearanceName
                                           locale:(NSLocale *)locale;

@end
