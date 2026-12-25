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

// The result of a lookup in a CUICatalog: one rendition of a named asset.
@interface CUINamedLookup : NSObject {
    NSString *_name;
    NSString *_appearance;
    NSString *_renditionName;
    id _storageRef; // what the rendition's bytes belong to
}

// The asset's name.
- (NSString *)name;
// The name of the appearance the rendition was made for, as the catalog stores it (NSAppearanceNameSystem,
// NSAppearanceNameDarkAqua, UIAppearanceAny, UIAppearanceDark, ...).
- (NSString *)appearance;
// The file name the rendition was compiled from.
- (NSString *)renditionName;

@end
