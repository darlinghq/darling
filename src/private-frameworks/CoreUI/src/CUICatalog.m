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

#import <CoreUI/CUICatalog.h>
#import "CUINamedPrivate.h"
#import <darling-stub-forwarding.h>
#include <math.h>

@implementation CUICatalog

- (id)_initWithData:(NSData *)data url:(NSURL *)url error:(NSError **)error
{
    if ((self = [super init]) == nil)
        return nil;
    _store = [[_CUICarStore alloc] initWithData: data];
    _url = [url copy];
    if (![_store isValid]) {
        if (error != NULL)
            *error = [NSError errorWithDomain: NSCocoaErrorDomain
                                         code: data ? NSFileReadCorruptFileError : NSFileReadNoSuchFileError
                                     userInfo: url ? [NSDictionary dictionaryWithObject: url forKey: NSURLErrorKey] : nil];
        [self release];
        return nil;
    }
    return self;
}

- (instancetype)initWithURL:(NSURL *)url error:(NSError **)error
{
    NSData *data = [url isFileURL] ? [NSData dataWithContentsOfURL: url options: NSDataReadingMappedIfSafe error: error] : nil;
    if (data == nil && error != NULL && *error == nil)
        *error = [NSError errorWithDomain: NSCocoaErrorDomain code: NSFileReadNoSuchFileError userInfo: nil];
    return [self _initWithData: data url: url error: data ? error : NULL];
}

- (instancetype)initWithName:(NSString *)name fromBundle:(NSBundle *)bundle error:(NSError **)error
{
    NSString *path = [name length] ? [(bundle ? bundle : [NSBundle mainBundle]) pathForResource: name ofType: @"car"] : nil;
    if (path == nil) {
        if (error != NULL)
            *error = [NSError errorWithDomain: NSCocoaErrorDomain code: NSFileReadNoSuchFileError userInfo: nil];
        [self release];
        return nil;
    }
    return [self initWithURL: [NSURL fileURLWithPath: path] error: error];
}

- (instancetype)initWithName:(NSString *)name fromBundle:(NSBundle *)bundle
{
    return [self initWithName: name fromBundle: bundle error: NULL];
}

+ (instancetype)defaultUICatalogForBundle:(NSBundle *)bundle
{
    static NSMutableDictionary *catalogs = nil;
    NSString *path = [(bundle ? bundle : [NSBundle mainBundle]) pathForResource: @"Assets" ofType: @"car"];
    if (path == nil)
        return nil;
    @synchronized([CUICatalog class]) {
        if (catalogs == nil)
            catalogs = [[NSMutableDictionary alloc] init];
        id catalog = [catalogs objectForKey: path];
        if (catalog == nil) {
            catalog = [[[self alloc] initWithURL: [NSURL fileURLWithPath: path] error: NULL] autorelease];
            // An unreadable file is remembered too, so that it is not read again.
            [catalogs setObject: catalog ? catalog : (id) [NSNull null] forKey: path];
        }
        return catalog == [NSNull null] ? nil : catalog;
    }
}

- (void)dealloc
{
    [_store release];
    [_url release];
    [super dealloc];
}

// Every asset's name, whatever its kind (observed on macOS 26.7.3).
- (NSArray *)allImageNames
{
    return [[_store names] sortedArrayUsingSelector: @selector(compare:)];
}

- (NSArray *)appearanceNames
{
    return [[_store appearanceNames] sortedArrayUsingSelector: @selector(compare:)];
}

// The renditions of the name of the kinds asked for, made for the appearance: the one of that name if the catalog
// lists it, else the default one. There is no fallback from one appearance to another: a catalog that has a dark
// appearance gives nothing for it where an asset has no dark variant; the caller asks for the default appearance
// then. Observed on macOS 26.7.3 (test tests/src/coreui_asset_catalog.m).
- (NSArray *)_renditionsNamed:(NSString *)name kinds:(unsigned)kinds appearanceName:(NSString *)appearanceName
{
    uint16_t appearance = [_store appearanceValueForName: appearanceName];
    NSMutableArray *matching = [NSMutableArray array];
    for (_CUICarRendition *rendition in [_store renditionsForName: name])
        if ((kinds & (1u << [_store kindOfRendition: rendition])) != 0 &&
            [_store attribute: CUIAttributeAppearance ofRendition: rendition] == appearance)
            [matching addObject: rendition];
    return matching;
}

// How well a rendition fits a request; lower is better: the idiom, then the scale, then the gamut. The scale is
// the largest one up to the one asked for, else the smallest one (observed on macOS 26.7.3).
- (unsigned long long)_rankOf:(_CUICarRendition *)rendition scale:(double)scale idiom:(NSInteger)idiom gamut:(NSInteger)gamut
{
    uint16_t renditionIdiom = [_store attribute: CUIAttributeIdiom ofRendition: rendition];
    unsigned idiomRank = renditionIdiom == idiom ? 0 : renditionIdiom == 0 ? 1 : 2;
    unsigned scaleRank = 0;
    if (scale > 0) {
        long have = lround([_store scaleOfRendition: rendition] * 100), want = lround(scale * 100);
        scaleRank = have <= want ? (unsigned) (want - have) : 100000 + (unsigned) (have - want);
    }
    uint16_t renditionGamut = [_store attribute: CUIAttributeDisplayGamut ofRendition: rendition];
    unsigned gamutRank = renditionGamut == gamut ? 0 : 1 + renditionGamut;
    return ((unsigned long long) idiomRank << 48) | ((unsigned long long) scaleRank << 16) | gamutRank;
}

- (NSArray *)_sorted:(NSArray *)renditions scale:(double)scale idiom:(NSInteger)idiom gamut:(NSInteger)gamut
{
    NSMutableArray *ranked = [NSMutableArray arrayWithCapacity: [renditions count]];
    for (_CUICarRendition *rendition in renditions)
        [ranked addObject: [NSArray arrayWithObjects:
                [NSNumber numberWithUnsignedLongLong: [self _rankOf: rendition scale: scale idiom: idiom gamut: gamut]],
                rendition, nil]];
    [ranked sortUsingComparator: ^NSComparisonResult(NSArray *a, NSArray *b) {
        return [[a objectAtIndex: 0] compare: [b objectAtIndex: 0]];
    }];
    NSMutableArray *sorted = [NSMutableArray arrayWithCapacity: [ranked count]];
    for (NSArray *entry in ranked)
        [sorted addObject: [entry objectAtIndex: 1]];
    return sorted;
}

- (CUINamedColor *)colorWithName:(NSString *)name
                    displayGamut:(NSInteger)gamut
                     deviceIdiom:(NSInteger)idiom
                  appearanceName:(NSString *)appearanceName
{
    if (![name isKindOfClass: [NSString class]])
        return nil;
    NSArray *renditions = [self _renditionsNamed: name kinds: 1u << CUIRenditionKindColor appearanceName: appearanceName];
    for (_CUICarRendition *rendition in [self _sorted: renditions scale: 0 idiom: idiom gamut: gamut]) {
        _CUICarColor *color = [_store colorOfRendition: rendition];
        CUINamedColor *named = color ? [[[CUINamedColor alloc] _initWithName: name color: color store: _store] autorelease] : nil;
        if (named != nil)
            return named;
    }
    return nil;
}

- (CUINamedImage *)_imageNamed:(NSString *)name scale:(double)scale idiom:(NSInteger)idiom gamut:(NSInteger)gamut
                    appearance:(NSString *)appearanceName
{
    if (![name isKindOfClass: [NSString class]])
        return nil;
    NSArray *renditions = [self _renditionsNamed: name kinds: 1u << CUIRenditionKindBitmap appearanceName: appearanceName];
    for (_CUICarRendition *rendition in [self _sorted: renditions scale: scale idiom: idiom gamut: gamut]) {
        CGImageRef image = [_store copyImageOfRendition: rendition];
        if (image == NULL)
            continue;
        CUINamedImage *named = [[[CUINamedImage alloc] _initWithName: name rendition: rendition store: _store
                                                                image: image] autorelease];
        CGImageRelease(image);
        return named;
    }
    return nil;
}

- (CUINamedImage *)imageWithName:(NSString *)name scaleFactor:(double)scaleFactor
{
    return [self _imageNamed: name scale: scaleFactor idiom: 0 gamut: 0 appearance: nil];
}

- (CUINamedImage *)imageWithName:(NSString *)name scaleFactor:(double)scaleFactor deviceIdiom:(NSInteger)idiom
{
    return [self _imageNamed: name scale: scaleFactor idiom: idiom gamut: 0 appearance: nil];
}

- (CUINamedImage *)imageWithName:(NSString *)name
                     scaleFactor:(double)scaleFactor
                     deviceIdiom:(NSInteger)idiom
                  appearanceName:(NSString *)appearanceName
{
    return [self _imageNamed: name scale: scaleFactor idiom: idiom gamut: 0 appearance: appearanceName];
}

- (CUINamedImage *)imageWithName:(NSString *)name
                     scaleFactor:(double)scaleFactor
                    displayGamut:(NSInteger)gamut
                 layoutDirection:(NSInteger)layoutDirection
                  appearanceName:(NSString *)appearanceName
                          locale:(NSLocale *)locale
{
    return [self _imageNamed: name scale: scaleFactor idiom: 0 gamut: gamut appearance: appearanceName];
}

- (NSArray *)imagesWithName:(NSString *)name
{
    NSMutableArray *images = [NSMutableArray array];
    if (![name isKindOfClass: [NSString class]])
        return images;
    for (_CUICarRendition *rendition in [_store renditionsForName: name]) {
        if ([_store kindOfRendition: rendition] != CUIRenditionKindBitmap)
            continue;
        CGImageRef image = [_store copyImageOfRendition: rendition];
        if (image == NULL)
            continue;
        [images addObject: [[[CUINamedImage alloc] _initWithName: name rendition: rendition store: _store
                                                            image: image] autorelease]];
        CGImageRelease(image);
    }
    return images;
}

- (CUINamedVectorImage *)namedVectorImageWithName:(NSString *)name
                                      scaleFactor:(double)scaleFactor
                                     displayGamut:(NSInteger)gamut
                                  layoutDirection:(NSInteger)layoutDirection
                                   appearanceName:(NSString *)appearanceName
{
    if (![name isKindOfClass: [NSString class]])
        return nil;
    NSMutableArray *renditions = [NSMutableArray array];
    // Glyphs of custom symbols are SVG renditions too; they have a glyph weight.
    for (_CUICarRendition *rendition in [self _renditionsNamed: name
                                                          kinds: (1u << CUIRenditionKindPDF) | (1u << CUIRenditionKindSVG)
                                                 appearanceName: appearanceName])
        if ([_store attribute: CUIAttributeGlyphWeight ofRendition: rendition] == 0)
            [renditions addObject: rendition];
    for (_CUICarRendition *rendition in [self _sorted: renditions scale: 0 idiom: 0 gamut: gamut]) {
        NSData *document = [_store payloadOfRendition: rendition];
        if (document == nil)
            continue;
        Class class = [_store kindOfRendition: rendition] == CUIRenditionKindPDF ? [CUINamedVectorPDFImage class]
                                                                                   : [CUINamedVectorSVGImage class];
        return [[[class alloc] _initWithName: name rendition: rendition store: _store document: document] autorelease];
    }
    return nil;
}

- (CUINamedVectorGlyph *)namedVectorGlyphWithName:(NSString *)name
                                      scaleFactor:(double)scaleFactor
                                      deviceIdiom:(NSInteger)idiom
                                  layoutDirection:(NSInteger)layoutDirection
                                        glyphSize:(NSInteger)glyphSize
                                      glyphWeight:(NSInteger)glyphWeight
                                   glyphPointSize:(double)glyphPointSize
                                   appearanceName:(NSString *)appearanceName
                                           locale:(NSLocale *)locale
{
    return [self namedVectorGlyphWithName: name scaleFactor: scaleFactor deviceIdiom: idiom
                          layoutDirection: layoutDirection glyphSize: glyphSize glyphWeight: glyphWeight
                           glyphPointSize: glyphPointSize appearanceName: appearanceName];
}

// The glyph weight nearest to the one asked for (by the font weights they stand for, an exact tie going to the
// heavier), and the glyph size nearest to the one asked for (medium when none is).
// Observed on macOS 26.7.3 through AppKit's custom symbol images (test tests/appkit-nsimage-symbol-name-catalog-actool.m
// of darling-cocotron).
- (CUINamedVectorGlyph *)namedVectorGlyphWithName:(NSString *)name
                                      scaleFactor:(double)scaleFactor
                                      deviceIdiom:(NSInteger)idiom
                                  layoutDirection:(NSInteger)layoutDirection
                                        glyphSize:(NSInteger)glyphSize
                                      glyphWeight:(NSInteger)glyphWeight
                                   glyphPointSize:(double)glyphPointSize
                                   appearanceName:(NSString *)appearanceName
{
    static const double weights[9] = { -0.8, -0.6, -0.4, 0, 0.23, 0.3, 0.4, 0.56, 0.62 };
    if (![name isKindOfClass: [NSString class]])
        return nil;
    _CUICarRendition *glyphs[10][4] = { { nil } };
    unsigned long long ranks[10][4];
    for (_CUICarRendition *rendition in [self _renditionsNamed: name kinds: 1u << CUIRenditionKindSVG
                                                 appearanceName: appearanceName]) {
        unsigned weight = [_store attribute: CUIAttributeGlyphWeight ofRendition: rendition];
        unsigned size = [_store attribute: CUIAttributeGlyphSize ofRendition: rendition];
        if (weight < 1 || weight > 9 || size < 1 || size > 3)
            continue;
        unsigned long long rank = [self _rankOf: rendition scale: 0 idiom: idiom gamut: 0];
        if (glyphs[weight][size] == nil || rank < ranks[weight][size]) {
            glyphs[weight][size] = rendition;
            ranks[weight][size] = rank;
        }
    }

    double wanted = glyphWeight >= 1 && glyphWeight <= 9 ? weights[glyphWeight - 1] : 0;
    int chosenWeight = 0;
    volatile double nearest = 0;
    for (int w = 1; w <= 9; w++) {
        if (glyphs[w][1] == nil && glyphs[w][2] == nil && glyphs[w][3] == nil)
            continue;
        // Stored to a double so that the comparison does not depend on the extended precision of the i386 FPU.
        volatile double distance = fabs(weights[w - 1] - wanted);
        if (chosenWeight == 0 || distance <= nearest) {
            chosenWeight = w;
            nearest = distance;
        }
    }
    if (chosenWeight == 0)
        return nil;
    int wantedSize = glyphSize >= 1 && glyphSize <= 3 ? (int) glyphSize : 2;
    int chosenSize = 0;
    for (int distance = 0; distance <= 2 && chosenSize == 0; distance++) {
        if (wantedSize - distance >= 1 && glyphs[chosenWeight][wantedSize - distance] != nil)
            chosenSize = wantedSize - distance;
        else if (wantedSize + distance <= 3 && glyphs[chosenWeight][wantedSize + distance] != nil)
            chosenSize = wantedSize + distance;
    }
    _CUICarRendition *rendition = glyphs[chosenWeight][chosenSize];
    NSData *svg = [_store payloadOfRendition: rendition];
    if (svg == nil)
        return nil;
    return [[[CUINamedVectorGlyph alloc] _initWithName: name rendition: rendition store: _store svg: svg
                                             pointSize: glyphPointSize > 0 ? glyphPointSize : 13] autorelease];
}

- (CUINamedData *)dataWithName:(NSString *)name
{
    if (![name isKindOfClass: [NSString class]] || [name length] == 0)
        return nil;
    NSArray *renditions = [self _renditionsNamed: name kinds: 1u << CUIRenditionKindData appearanceName: nil];
    for (_CUICarRendition *rendition in [self _sorted: renditions scale: 0 idiom: 0 gamut: 0]) {
        CUINamedData *data = [[[CUINamedData alloc] _initWithName: name rendition: rendition store: _store] autorelease];
        if (data != nil)
            return data;
    }
    return nil;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
