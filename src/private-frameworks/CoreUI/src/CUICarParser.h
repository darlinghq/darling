/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

typedef struct CUICarRenditionEntry {
    uint16_t *tokens;
    uint32_t blockID;
} CUICarRenditionEntry;

__attribute__((visibility("hidden")))
@interface CUICarArchive : NSObject {
@private
    NSString *_path;
    NSArray *_appearanceNames;
    NSDictionary *_appearanceKeys;
    NSDictionary *_facetKeys;
    uint32_t *_keyFormat;
    size_t _keyFormatCount;
    ssize_t _slotAppearance, _slotIdiom, _slotDisplayGamut;
    CUICarRenditionEntry *_renditions;
    size_t _renditionCount, _renditionCapacity;
}

@property (readonly) NSArray *appearanceNames;

- (instancetype)initWithURL:(NSURL *)url;
- (CGColorRef)copyColorForName:(NSString *)name displayGamut:(NSInteger)gamut
                   deviceIdiom:(NSInteger)idiom appearanceName:(NSString *)appearanceName
                matchedAppearance:(NSString **)matchedAppearance;

@end
