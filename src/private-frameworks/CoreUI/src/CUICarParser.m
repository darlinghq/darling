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

#import "CUICarParser.h"
#import "CUIBomReader.h"
#include <stdlib.h>

enum {
    CUIAttrAppearance = 7,
    CUIAttrIdiom = 15,
    CUIAttrDisplayGamut = 24,
    CUIIdiomUniversal = 0,
    CUIIdiomMac = 6,
    CUILayoutColor = 1009,
    CUITagKFMT = 0x6b666d74U,
    CUITagCTSI = 0x43545349U,
    CUITagCOLR = 0x434f4c52U
};

typedef struct CUICarFacetAttr {
    uint16_t type;
    uint16_t value;
} CUICarFacetAttr;

@interface CUICarArchive (Private)
- (void)_addRenditionKeyBytes:(const uint8_t *)bytes length:(size_t)len blockID:(uint32_t)blockID;
@end

static NSString *utf8_trimmed_string(const uint8_t *bytes, size_t len)
{
    while (len > 0 && bytes[len - 1] == '\0')
        len--;
    if (len == 0)
        return nil;
    return [[[NSString alloc] initWithBytes:bytes length:len encoding:NSUTF8StringEncoding] autorelease];
}

static void visit_appearance_entry(const CUIBomReader *r, uint32_t keyBlk, uint32_t valBlk, void *ctx)
{
    NSMutableDictionary *dict = (NSMutableDictionary *)ctx;
    uint8_t *kbuf = NULL, *vbuf = NULL;
    size_t klen = 0, vlen = 0;
    if (cui_bom_read_block(r, keyBlk, &kbuf, &klen) && cui_bom_read_block(r, valBlk, &vbuf, &vlen)) {
        NSString *name = utf8_trimmed_string(kbuf, klen);
        uint32_t appID = 0;
        BOOL ok = (vlen == 2) ? (appID = cui_read_le16(vbuf), YES) :
                  (vlen == 4) ? (appID = cui_read_le32(vbuf), appID <= 0xFFFFU) : NO;
        if (name != nil && ok)
            [dict setObject:[NSNumber numberWithUnsignedShort:(uint16_t)appID] forKey:name];
    }
    free(kbuf);
    free(vbuf);
}

static void visit_facet_entry(const CUIBomReader *r, uint32_t keyBlk, uint32_t valBlk, void *ctx)
{
    NSMutableDictionary *dict = (NSMutableDictionary *)ctx;
    uint8_t *kbuf = NULL, *vbuf = NULL;
    size_t klen = 0, vlen = 0;
    if (cui_bom_read_block(r, keyBlk, &kbuf, &klen) && cui_bom_read_block(r, valBlk, &vbuf, &vlen) && vlen >= 6) {
        NSString *name = utf8_trimmed_string(kbuf, klen);
        uint16_t nattrs = cui_read_le16(vbuf + 4);
        if (name != nil && nattrs > 0 && (uint64_t)nattrs * 4ULL <= vlen - 6ULL) {
            CUICarFacetAttr *attrs = (CUICarFacetAttr *)malloc((size_t)nattrs * sizeof(CUICarFacetAttr));
            if (attrs != NULL) {
                for (uint16_t i = 0; i < nattrs; i++) {
                    attrs[i].type = cui_read_le16(vbuf + 6 + (size_t)i * 4);
                    attrs[i].value = cui_read_le16(vbuf + 8 + (size_t)i * 4);
                }
                NSData *data = [[NSData alloc] initWithBytesNoCopy:attrs length:(size_t)nattrs * sizeof(CUICarFacetAttr) freeWhenDone:YES];
                if (data != nil) [dict setObject:data forKey:name]; else free(attrs);
                [data release];
            }
        }
    }
    free(kbuf);
    free(vbuf);
}

static void visit_rendition_entry(const CUIBomReader *r, uint32_t keyBlk, uint32_t valBlk, void *ctx)
{
    uint8_t *kbuf = NULL;
    size_t klen = 0;
    if (cui_bom_read_block(r, keyBlk, &kbuf, &klen)) {
        [(CUICarArchive *)ctx _addRenditionKeyBytes:kbuf length:klen blockID:valBlk];
        free(kbuf);
    }
}

static NSInteger compare_appearance_names(id a, id b, void *ctx)
{
    NSDictionary *appDict = (NSDictionary *)ctx;
    NSComparisonResult r = [[appDict objectForKey:a] compare:[appDict objectForKey:b]];
    return (r != NSOrderedSame) ? r : [(NSString *)a compare:(NSString *)b];
}

static CGColorRef build_cgcolor_from_csi(const uint8_t *buf, size_t len)
{
    if (len < 184 || cui_read_le32(buf) != CUITagCTSI)
        return NULL;
    uint16_t layout = cui_read_le16(buf + 36);
    uint32_t tlvLen = cui_read_le32(buf + 168);
    if (layout != CUILayoutColor || (uint64_t)tlvLen > len - 184ULL)
        return NULL;
    size_t colrOff = 184U + (size_t)tlvLen;
    if (len - colrOff < 16 || cui_read_le32(buf + colrOff) != CUITagCOLR)
        return NULL;
    uint32_t csID = cui_read_le32(buf + colrOff + 8) & 0xFFU;
    if (csID == 0)
        csID = cui_read_le32(buf + 28) & 0xFU;
    uint32_t ncomp = cui_read_le32(buf + colrOff + 12);
    if (ncomp < 2 || ncomp > 8 || (uint64_t)ncomp * 8ULL > len - (colrOff + 16ULL))
        return NULL;
    CGFloat comps[8];
    for (uint32_t i = 0; i < ncomp; i++)
        comps[i] = (CGFloat)cui_read_le_double(buf + colrOff + 16 + (size_t)i * 8);

    CFStringRef csName = (ncomp == 2) ? kCGColorSpaceGenericGrayGamma2_2 : kCGColorSpaceSRGB;
    if (csID == 3 && ncomp == 4) csName = kCGColorSpaceDisplayP3;
    else if (csID == 4 && ncomp == 4) csName = kCGColorSpaceExtendedSRGB;
    else if (csID == 5 && ncomp == 4) csName = kCGColorSpaceExtendedLinearSRGB;
    else if (csID == 6 && ncomp == 2) csName = kCGColorSpaceExtendedGray;

    CGColorSpaceRef space = CGColorSpaceCreateWithName(csName);
    if (space == NULL)
        space = (ncomp == 2) ? CGColorSpaceCreateDeviceGray() : CGColorSpaceCreateDeviceRGB();
    if (space == NULL)
        return NULL;
    if (CGColorSpaceGetNumberOfComponents(space) + 1 != ncomp) {
        CGColorSpaceRelease(space);
        space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        if (space == NULL || CGColorSpaceGetNumberOfComponents(space) + 1 != ncomp) {
            if (space != NULL) CGColorSpaceRelease(space);
            return NULL;
        }
    }
    CGColorRef cg = CGColorCreate(space, comps);
    CGColorSpaceRelease(space);
    return cg;
}

@implementation CUICarArchive

@synthesize appearanceNames = _appearanceNames;

- (void)dealloc
{
    for (size_t i = 0; i < _renditionCount; i++) free(_renditions[i].tokens);
    free(_renditions);
    free(_keyFormat);
    [_path release]; [_appearanceNames release]; [_appearanceKeys release]; [_facetKeys release];
    [super dealloc];
}

- (ssize_t)_slotForAttribute:(uint32_t)attr
{
    for (size_t i = 0; i < _keyFormatCount; i++) {
        if (_keyFormat[i] == attr)
            return (ssize_t)i;
    }
    return -1;
}

- (void)_addRenditionKeyBytes:(const uint8_t *)bytes length:(size_t)len blockID:(uint32_t)blockID
{
    if (_keyFormatCount == 0 || len != _keyFormatCount * sizeof(uint16_t) || blockID == 0)
        return;
    if (_renditionCount == _renditionCapacity) {
        size_t nextCap = (_renditionCapacity == 0) ? 16 : _renditionCapacity * 2;
        CUICarRenditionEntry *next = (CUICarRenditionEntry *)realloc(_renditions, nextCap * sizeof(*next));
        if (next == NULL) return;
        _renditions = next;
        _renditionCapacity = nextCap;
    }
    uint16_t *tokens = (uint16_t *)malloc(_keyFormatCount * sizeof(uint16_t));
    if (tokens == NULL) return;
    for (size_t i = 0; i < _keyFormatCount; i++)
        tokens[i] = cui_read_le16(bytes + i * 2);
    _renditions[_renditionCount].tokens = tokens;
    _renditions[_renditionCount].blockID = blockID;
    _renditionCount++;
}

- (BOOL)_parseKeyFormat:(const CUIBomReader *)r blockID:(uint32_t)blockID
{
    uint8_t *buf = NULL;
    size_t len = 0;
    if (!cui_bom_read_block(r, blockID, &buf, &len) || len < 12 || cui_read_le32(buf) != CUITagKFMT) {
        free(buf); return NO;
    }
    uint32_t n = cui_read_le32(buf + 8);
    if (n == 0 || n > 128 || (uint64_t)n * 4ULL > len - 12ULL) {
        free(buf); return NO;
    }
    _keyFormat = (uint32_t *)malloc((size_t)n * sizeof(uint32_t));
    if (_keyFormat == NULL) {
        free(buf); return NO;
    }
    _keyFormatCount = n;
    for (uint32_t i = 0; i < n; i++)
        _keyFormat[i] = cui_read_le32(buf + 12 + (size_t)i * 4);
    free(buf);
    _slotAppearance = [self _slotForAttribute:CUIAttrAppearance];
    _slotIdiom = [self _slotForAttribute:CUIAttrIdiom];
    _slotDisplayGamut = [self _slotForAttribute:CUIAttrDisplayGamut];
    return YES;
}

- (instancetype)initWithURL:(NSURL *)url
{
    self = [super init];
    if (self == nil)
        return nil;

    _slotAppearance = -1;
    _slotIdiom = -1;
    _slotDisplayGamut = -1;
    _path = (url != nil && [url isFileURL]) ? [[url path] copy] : nil;

    NSMutableDictionary *vars = [[NSMutableDictionary alloc] init];
    NSMutableDictionary *appDict = [[NSMutableDictionary alloc] init];
    NSMutableDictionary *facetDict = [[NSMutableDictionary alloc] init];

    CUIBomReader reader;
    if (_path != nil && cui_bom_open([_path fileSystemRepresentation], &reader, vars)) {
        NSNumber *appBlk = [vars objectForKey:@"APPEARANCEKEYS"];
        if (appBlk != nil)
            cui_bom_walk_tree(&reader, [appBlk unsignedIntValue], visit_appearance_entry, appDict);
        NSNumber *kfmtBlk = [vars objectForKey:@"KEYFORMAT"];
        NSNumber *facetBlk = [vars objectForKey:@"FACETKEYS"];
        NSNumber *rendBlk = [vars objectForKey:@"RENDITIONS"];
        if (kfmtBlk != nil && facetBlk != nil && rendBlk != nil &&
            [self _parseKeyFormat:&reader blockID:[kfmtBlk unsignedIntValue]]) {
            cui_bom_walk_tree(&reader, [facetBlk unsignedIntValue], visit_facet_entry, facetDict);
            cui_bom_walk_tree(&reader, [rendBlk unsignedIntValue], visit_rendition_entry, self);
        }
        cui_bom_close(&reader);
    }
    _appearanceKeys = [[NSDictionary alloc] initWithDictionary:appDict];
    _appearanceNames = [[[appDict allKeys] sortedArrayUsingFunction:compare_appearance_names context:appDict] copy];
    _facetKeys = [[NSDictionary alloc] initWithDictionary:facetDict];
    [vars release]; [appDict release]; [facetDict release];
    return self;
}

- (int)_scoreEntry:(const CUICarRenditionEntry *)ent facetAttrs:(const CUICarFacetAttr *)attrs
          attrCount:(size_t)attrCount targetAppearance:(uint16_t)targetApp
       displayGamut:(NSInteger)gamut deviceIdiom:(NSInteger)idiom
{
    for (size_t i = 0; i < attrCount; i++) {
        if (attrs[i].value == 0)
            continue;
        ssize_t slot = [self _slotForAttribute:attrs[i].type];
        if (slot < 0 || ent->tokens[slot] != attrs[i].value)
            return -1;
    }
    uint16_t rendApp = (_slotAppearance >= 0) ? ent->tokens[_slotAppearance] : 0;
    // An appearance-0 (Any) rendition is the fallback for any other request; an exact match outranks it.
    if (rendApp != targetApp && rendApp != 0)
        return -1;

    uint16_t rendIdiom = (_slotIdiom >= 0) ? ent->tokens[_slotIdiom] : 0;
    int score = ((NSInteger)rendIdiom == idiom) ? 20 :
                (rendIdiom == CUIIdiomUniversal) ? 10 :
                (idiom == CUIIdiomUniversal && rendIdiom == CUIIdiomMac) ? 5 : -1;
    if (score < 0)
        return -1;

    if (rendApp == targetApp)
        score += 1000;

    uint16_t rendGamut = (_slotDisplayGamut >= 0) ? ent->tokens[_slotDisplayGamut] : 0;
    if ((gamut == 0 && rendGamut == 1) || (gamut == 1 && rendGamut == 2))
        return score + 100;
    if (rendGamut == 0)
        return score + 50;
    if (gamut == 1 && rendGamut == 1)
        return score + 10;
    return score + 1;
}

- (CGColorRef)copyColorForName:(NSString *)name displayGamut:(NSInteger)gamut
                   deviceIdiom:(NSInteger)idiom appearanceName:(NSString *)appearanceName
                matchedAppearance:(NSString **)matchedAppearance
{
    if (matchedAppearance != NULL)
        *matchedAppearance = nil;
    if (_path == nil || name == nil || [name length] == 0 || _renditionCount == 0)
        return NULL;
    NSData *facetData = [_facetKeys objectForKey:name];
    if (facetData == nil)
        return NULL;

    NSString *effApp = (appearanceName != nil) ? appearanceName : @"NSAppearanceNameAqua";
    NSNumber *appNum = [_appearanceKeys objectForKey:effApp];
    // An explicit dark request needs a dark key (X57). Other names the catalog does not define
    // (UIAppearance*, empty) resolve to the default appearance (X61).
    if (appNum == nil && [effApp isEqualToString:@"NSAppearanceNameDarkAqua"])
        return NULL;
    uint16_t targetApp = (appNum != nil) ? [appNum unsignedShortValue] : 0;

    const CUICarFacetAttr *attrs = (const CUICarFacetAttr *)[facetData bytes];
    size_t attrCount = [facetData length] / sizeof(CUICarFacetAttr);

    int bestScore = -1;
    uint16_t bestApp = 0;
    CGColorRef bestColor = NULL;
    CUIBomReader reader;
    BOOL readerOpen = NO;

    for (size_t i = 0; i < _renditionCount; i++) {
        int score = [self _scoreEntry:&_renditions[i] facetAttrs:attrs attrCount:attrCount
                     targetAppearance:targetApp displayGamut:gamut deviceIdiom:idiom];
        if (score <= bestScore) continue;
        if (!readerOpen && !(readerOpen = cui_bom_open([_path fileSystemRepresentation], &reader, nil))) break;
        uint8_t *buf = NULL;
        size_t len = 0;
        if (cui_bom_read_block(&reader, _renditions[i].blockID, &buf, &len)) {
            CGColorRef cg = build_cgcolor_from_csi(buf, len);
            if (cg != NULL) {
                if (bestColor != NULL) CGColorRelease(bestColor);
                bestColor = cg; bestScore = score;
                bestApp = (_slotAppearance >= 0) ? _renditions[i].tokens[_slotAppearance] : 0;
            }
        }
        free(buf);
    }
    if (readerOpen)
        cui_bom_close(&reader);
    if (matchedAppearance != NULL && bestColor != NULL) {
        // Report the appearance of the rendition used, so an appearance-0 fallback is not DarkAqua.
        NSString *matched = @"NSAppearanceNameAqua";
        for (NSString *key in _appearanceKeys) {
            if ([[_appearanceKeys objectForKey:key] unsignedShortValue] == bestApp) { matched = key; break; }
        }
        *matchedAppearance = matched;
    }
    return bestColor;
}

@end
