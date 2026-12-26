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

// The reader of compiled asset catalogs (Assets.car) behind CUICatalog. Not exported.

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>

#define CUI_HIDDEN __attribute__((visibility("hidden")))

// Rendition key attributes.
enum {
    CUIAttributeAppearance = 7,
    CUIAttributeScale = 12,
    CUIAttributeIdiom = 15,
    CUIAttributeIdentifier = 17,
    CUIAttributeDisplayGamut = 24,
    CUIAttributeGlyphWeight = 26,
    CUIAttributeGlyphSize = 27,
};

typedef enum {
    CUIRenditionKindOther,
    CUIRenditionKindBitmap,  // pixels, an internal link to a packed image, or a JPEG
    CUIRenditionKindPDF,
    CUIRenditionKindSVG,
    CUIRenditionKindColor,
    CUIRenditionKindData,
} CUIRenditionKind;

// One rendition: its key (attribute values in KEYFORMAT order) and its CSI data, both inside the store's file.
CUI_HIDDEN
@interface _CUICarRendition : NSObject {
@public
    const uint8_t *keyBytes;
    size_t keyLength;
    const uint8_t *valueBytes;
    size_t valueLength;
}
@end

// One stored value of a named color. A value that refers to a system color (a class method of the color class
// of the UI framework, such as labelColor) names it and also carries the color that name had when the catalog
// was compiled, in the components.
CUI_HIDDEN
@interface _CUICarColor : NSObject {
@public
    _CUICarRendition *rendition;
    CFStringRef colorSpaceName; // a kCGColorSpace* name
    NSUInteger componentCount;
    CGFloat components[4];
    NSString *systemColorName; // nil unless the value refers to a system color
}
@end

CUI_HIDDEN
@interface _CUICarStore : NSObject {
    NSData *_data;
    BOOL _valid;
    long _slots[32]; // attribute -> key slot, -1 if absent
    NSDictionary *_appearanceNames; // NSNumber of a value -> its name
    NSDictionary *_identifiers;     // name -> NSNumber of its identifier
    NSDictionary *_renditions;      // NSNumber of an identifier -> NSArray of _CUICarRendition (-1: packed images)
    NSMutableDictionary *_packedPixels;
}

- (id)initWithData:(NSData *)data;
- (BOOL)isValid;

- (NSArray *)appearanceNames;
- (NSArray *)names;
- (NSArray *)renditionsForName:(NSString *)name;

- (uint16_t)attribute:(unsigned)attribute ofRendition:(_CUICarRendition *)rendition;
- (NSString *)appearanceNameOfRendition:(_CUICarRendition *)rendition;

// The appearance value the catalog gives the name (APPEARANCEKEYS), 0 (the default appearance) for a name it does
// not list.
- (uint16_t)appearanceValueForName:(NSString *)name;

- (CUIRenditionKind)kindOfRendition:(_CUICarRendition *)rendition;
- (CGFloat)scaleOfRendition:(_CUICarRendition *)rendition;
- (uint32_t)pixelWidthOfRendition:(_CUICarRendition *)rendition;
- (uint32_t)pixelHeightOfRendition:(_CUICarRendition *)rendition;
- (BOOL)isTemplateRendition:(_CUICarRendition *)rendition;
- (NSString *)renditionNameOfRendition:(_CUICarRendition *)rendition;

// The pixels of a bitmap rendition, premultiplied RGBA in the device RGB space. NULL if it cannot be read.
- (CGImageRef)copyImageOfRendition:(_CUICarRendition *)rendition CF_RETURNS_RETAINED;

// The document of a PDF, SVG (decompressed) or JPEG rendition, or the bytes of a data rendition.
- (NSData *)payloadOfRendition:(_CUICarRendition *)rendition;

// The type identifier of a data rendition ("public.data" if it names none).
- (NSString *)typeIdentifierOfRendition:(_CUICarRendition *)rendition;

// The stretchable parts of a sliced image, in points; NO if it is not sliced. *tile is YES when the middle is
// tiled, NO when it is stretched.
- (BOOL)getSlicesOfRendition:(_CUICarRendition *)rendition
                         top:(CGFloat *)top
                        left:(CGFloat *)left
                      bottom:(CGFloat *)bottom
                       right:(CGFloat *)right
                        tile:(BOOL *)tile;

// The color value of a color rendition; nil if it is not one this reader decodes.
- (_CUICarColor *)colorOfRendition:(_CUICarRendition *)rendition;

@end
