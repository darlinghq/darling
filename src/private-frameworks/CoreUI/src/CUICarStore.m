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

#import "CUICarStore.h"
#import <ImageIO/ImageIO.h>
#ifndef __ppc__ // no libcompression (OS X 10.11) in the ppc slice
#include <compression.h>
#endif /* __ppc__ */
#include <math.h>
#include <stdlib.h>
#include <string.h>

// A compiled asset catalog is a BOM store: a big-endian header, a block index,
// named variables and B-trees. In it, FACETKEYS maps asset names to attribute
// lists (attribute 17 is the rendition identifier), KEYFORMAT lists the
// attribute order of rendition keys, APPEARANCEKEYS names appearance values,
// and RENDITIONS maps keys to "CTSI" renditions. A color rendition (layout
// 1009) carries a "COLR" record: a tag, a version, a word of which the low byte is the color space and the other
// bytes are flags (so far 0 or 1), the component count and the components as little-endian doubles. Color space codes 1 to 6 are sRGB,
// gray (gamma 2.2, two components), Display P3, extended sRGB, extended linear sRGB and extended gray (two
// components). The flags are 1 for a color that refers to a system color: the record then ends with a second
// record of the same kind (a tag, a version of 1, a name length and the name, such as "labelColor"), and the components
// are the sRGB value the name had when the catalog was compiled.
// Layout reference: the BSD-licensed libbom/libcar format headers of xcbuild; the color space codes, the flag
// and the trailing name were established from catalogs compiled from our own inputs (the fixtures of the
// AppKit asset catalog tests in darling-cocotron and of tests/src/coreui_asset_catalog.m).
//
// Image renditions, as found in catalogs that actool compiled from our own images:
//  - The rendition header gives flags (bits 3-4: 1 for a template image), the
//    pixel size, the scale times 100, the pixel format: "ARGB" (premultiplied
//    BGRA bytes), "GA8 " (premultiplied gray and alpha bytes), "RGB5" (lossy compression: 16 bits, 5 each of
//    red, green and blue from the top, no alpha) or "PDF ", then the layout and the rendition's file name.
//  - A bitmap rendition's data is a "MLEC" record: a version, the compression
//    and a length (or, when the data is in "KCBC" chunks, their count). Chunks
//    have a 20 byte header ending in the row count and the compressed length.
//    The pixels are rows of a stride that is the decoded length over the height.
//  - Compression 11 is "deepmap2" and 10 "deepmap", compression 8 a palette image; they are described at their
//    decoders below.
//  - Compression 4 is LZFSE. Compression 1 is a run-length encoding: three
//    words (a format code, the width, the height), the offset of each row's
//    runs, and the runs: a word count, with the top bit set for a run of one
//    pixel value repeated, clear for that many pixel values.
//  - Small images are packed into shared "ZZZZPackedAsset" renditions (layout
//    1004); an image's own rendition (layout 1003) then has a link record
//    (TLV 1010, starting with the bytes "KLNI") with the frame within the
//    packed image (bottom-left origin) and the attribute/value pairs of the
//    packed rendition's key.
//  - A PDF rendition (layout 9) holds the PDF in a "DWAR" record after a flags
//    word and a length. SVG, JPEG and data renditions use the same record.

enum {
    RenditionLayoutPDF = 9,
    RenditionLayoutData = 1000,
    RenditionLayoutInternalLink = 1003,
    RenditionLayoutPackedImage = 1004,
    RenditionLayoutColor = 1009,
    TLVSlices = 1001,
    TLVUTI = 1005,
    TLVInternalLink = 1010,
    CompressionNone = 0,
    CompressionRunLength = 1,
    CompressionLZFSE = 4,
    CompressionPalette = 8,
    CompressionDeepmap = 10,
    CompressionDeepmap2 = 11,
    PixelFormatARGB = 0x41524742,
    PixelFormatGA8 = 0x47413820,
    PixelFormatRGB5 = 0x52474235,
    PixelFormatPDF = 0x50444620,
    PixelFormatSVG = 0x53564720,
    PixelFormatJPEG = 0x4a504547,
    PixelFormatDATA = 0x44415441,
    MaxImageSide = 16384,
    RenditionHeaderSize = 184,
    RenditionNameOffset = 40,
    RenditionNameLength = 128,
    MaxTreeDepth = 32,
};

typedef struct {
    const uint8_t *bytes;
    size_t length;
} Span;

typedef struct {
    Span file;
    Span index;
    uint32_t blockCount;
} BOMStore;

static uint32_t be32(const uint8_t *p) {
    return ((uint32_t) p[0] << 24) | ((uint32_t) p[1] << 16) | ((uint32_t) p[2] << 8) | p[3];
}

static uint16_t le16(const uint8_t *p) {
    return (uint16_t) (p[0] | (p[1] << 8));
}

static uint32_t le32(const uint8_t *p) {
    return (uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24);
}

static double leDouble(const uint8_t *p) {
    uint64_t bits = 0;
    for (int i = 7; i >= 0; i--)
        bits = (bits << 8) | p[i];
    double value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static BOOL spanWithin(Span outer, size_t offset, size_t length, Span *out) {
    if (offset > outer.length || length > outer.length - offset)
        return NO;
    out->bytes = outer.bytes + offset;
    out->length = length;
    return YES;
}

static BOOL spanFrom(Span outer, size_t offset, Span *out) {
    return offset <= outer.length && spanWithin(outer, offset, outer.length - offset, out);
}

static Span valueSpan(_CUICarRendition *rendition) {
    return (Span) { rendition->valueBytes, rendition->valueLength };
}

static Span keySpan(_CUICarRendition *rendition) {
    return (Span) { rendition->keyBytes, rendition->keyLength };
}

static BOOL bomOpen(Span file, BOMStore *bom) {
    Span index;
    if (file.length < 32 || memcmp(file.bytes, "BOMStore", 8) != 0)
        return NO;
    if (!spanWithin(file, be32(file.bytes + 16), be32(file.bytes + 20), &index) || index.length < 4)
        return NO;
    bom->file = file;
    bom->index = index;
    bom->blockCount = be32(index.bytes);
    if (bom->blockCount > (index.length - 4) / 8)
        bom->blockCount = (uint32_t) ((index.length - 4) / 8);
    return YES;
}

static BOOL bomBlock(const BOMStore *bom, uint32_t number, Span *out) {
    if (number >= bom->blockCount)
        return NO;
    const uint8_t *entry = bom->index.bytes + 4 + 8 * (size_t) number;
    return spanWithin(bom->file, be32(entry), be32(entry + 4), out);
}

static BOOL bomVariable(const BOMStore *bom, const char *name, Span *out) {
    Span vars;
    if (!spanFrom(bom->file, be32(bom->file.bytes + 24), &vars) || vars.length < 4)
        return NO;
    uint32_t count = be32(vars.bytes);
    size_t position = 4, nameLength = strlen(name);
    for (uint32_t i = 0; i < count && position + 5 <= vars.length; i++) {
        uint32_t block = be32(vars.bytes + position);
        size_t length = vars.bytes[position + 4];
        if (position + 5 + length > vars.length)
            return NO;
        if (length == nameLength && memcmp(vars.bytes + position + 5, name, length) == 0)
            return bomBlock(bom, block, out);
        position += 5 + length;
    }
    return NO;
}

typedef void (*LeafHandler)(Span key, Span value, void *context);

// Calls the handler for every entry of a tree's leaves, in order: down the first child of each inner node to
// the first leaf, then along the leaves' forward links. An inner node's own count is not used. A chain that loops
// or runs through overlapping blocks is cut off: a walk makes at most as many leaf visits as the store has blocks,
// and reads at most one entry per 8 bytes of the file, which a well-formed tree stays under.
static void bomWalk(const BOMStore *bom, uint32_t node, LeafHandler handler, void *context) {
    Span n;
    for (int depth = 0;; depth++) {
        if (depth > MaxTreeDepth || !bomBlock(bom, node, &n) || n.length < 12)
            return;
        if ((n.bytes[0] << 8 | n.bytes[1]) != 0)
            break;
        if (n.length < 20)
            return;
        node = be32(n.bytes + 12);
    }
    size_t budget = bom->file.length / 8;
    for (uint32_t visits = 0; visits < bom->blockCount && budget > 0; visits++) {
        size_t count = n.bytes[2] << 8 | n.bytes[3];
        if (count > (n.length - 12) / 8)
            count = (n.length - 12) / 8;
        if (count > budget)
            count = budget;
        budget -= count;
        for (size_t i = 0; i < count; i++) {
            const uint8_t *entry = n.bytes + 12 + 8 * i;
            Span key, value;
            if (bomBlock(bom, be32(entry + 4), &key) && bomBlock(bom, be32(entry), &value))
                handler(key, value, context);
        }
        uint32_t forward = be32(n.bytes + 4);
        if (forward == 0 || !bomBlock(bom, forward, &n) || n.length < 12 || (n.bytes[0] << 8 | n.bytes[1]) == 0)
            return;
    }
}

static BOOL bomTree(const BOMStore *bom, const char *name, LeafHandler handler, void *context) {
    Span tree;
    if (!bomVariable(bom, name, &tree) || tree.length < 12 || memcmp(tree.bytes, "tree", 4) != 0)
        return NO;
    bomWalk(bom, be32(tree.bytes + 8), handler, context);
    return YES;
}

static NSString *stringOfSpan(Span span) {
    return [[[NSString alloc] initWithBytes: span.bytes length: span.length encoding: NSUTF8StringEncoding] autorelease];
}

@implementation _CUICarRendition
@end

@implementation _CUICarColor
- (void)dealloc {
    [rendition release];
    [systemColorName release];
    [super dealloc];
}
@end

static void appearanceLeaf(Span key, Span value, void *context) {
    if (value.length < 2 || key.length == 0)
        return;
    NSString *name = stringOfSpan(key);
    if (name != nil)
        [(NSMutableDictionary *) context setObject: name forKey: [NSNumber numberWithUnsignedShort: le16(value.bytes)]];
}

static void facetLeaf(Span key, Span value, void *context) {
    if (value.length < 6)
        return;
    size_t count = le16(value.bytes + 4);
    if (count > (value.length - 6) / 4)
        return;
    for (size_t i = 0; i < count; i++) {
        const uint8_t *pair = value.bytes + 6 + 4 * i;
        if (le16(pair) != CUIAttributeIdentifier)
            continue;
        NSString *name = stringOfSpan(key);
        if (name != nil)
            [(NSMutableDictionary *) context setObject: [NSNumber numberWithUnsignedShort: le16(pair + 2)] forKey: name];
    }
}

struct RenditionIndex {
    NSMutableDictionary *renditions;
    const long *slots;
};

static uint16_t keyAttribute(const long *slots, Span key, unsigned attribute) {
    long slot = attribute < 32 ? slots[attribute] : -1;
    if (slot < 0 || (size_t) slot >= key.length / 2)
        return 0;
    return le16(key.bytes + 2 * slot);
}

static void renditionLeaf(Span key, Span value, void *context) {
    struct RenditionIndex *p = context;
    if (value.length < RenditionHeaderSize || memcmp(value.bytes, "ISTC", 4) != 0)
        return;
    _CUICarRendition *rendition = [[[_CUICarRendition alloc] init] autorelease];
    rendition->keyBytes = key.bytes;
    rendition->keyLength = key.length;
    rendition->valueBytes = value.bytes;
    rendition->valueLength = value.length;
    NSNumber *identifier = [NSNumber numberWithUnsignedShort: keyAttribute(p->slots, key, CUIAttributeIdentifier)];
    if (le16(value.bytes + 36) == RenditionLayoutPackedImage)
        identifier = [NSNumber numberWithInt: -1];
    NSMutableArray *list = [p->renditions objectForKey: identifier];
    if (list == nil) {
        list = [NSMutableArray array];
        [p->renditions setObject: list forKey: identifier];
    }
    [list addObject: rendition];
}

// The TLV entry of the given tag in a rendition, between the header and the data.
static BOOL renditionTLV(Span rendition, uint32_t tag, Span *out) {
    Span tlv;
    if (!spanWithin(rendition, RenditionHeaderSize, le32(rendition.bytes + 168), &tlv))
        return NO;
    size_t position = 0;
    while (position + 8 <= tlv.length) {
        uint32_t entryTag = le32(tlv.bytes + position), length = le32(tlv.bytes + position + 4);
        if (length > tlv.length - position - 8)
            return NO;
        if (entryTag == tag)
            return spanWithin(tlv, position + 8, length, out);
        position += 8 + length;
    }
    return NO;
}

static BOOL renditionData(Span rendition, Span *out) {
    Span tlv;
    if (!spanWithin(rendition, RenditionHeaderSize, le32(rendition.bytes + 168), &tlv))
        return NO;
    return spanFrom(rendition, RenditionHeaderSize + tlv.length, out);
}

static size_t bytesPerPixel(uint32_t pixelFormat) {
    return pixelFormat == PixelFormatARGB ? 4 : pixelFormat == PixelFormatGA8 || pixelFormat == PixelFormatRGB5 ? 2 : 0;
}

// Decodes an LZFSE stream; the size of the decoded data, 0 on failure. The ppc slice has no libcompression (OS X
// 10.11) and cannot read compressed renditions.
static size_t decodeLZFSE(void *destination, size_t capacity, const void *source, size_t length) {
#ifndef __ppc__
    return compression_decode_buffer(destination, capacity, source, length, NULL, COMPRESSION_LZFSE);
#else
    return 0;
#endif /* __ppc__ */
}

// Decodes a whole LZFSE stream ("bvx" blocks) whose decoded size the record does not give; nil on failure.
static NSData *decodedLZFSEStream(Span payload) {
    static const size_t limit = 512 * 1024 * 1024;
    // The first block says how much it holds; further blocks make the buffer grow.
    size_t capacity = payload.length >= 8 ? le32(payload.bytes + 4) : 0;
    if (capacity == 0 || capacity >= limit)
        capacity = 65536;
    // one byte to spare: a full buffer means that the output was cut short
    for (capacity++; capacity <= limit; capacity *= 2) {
        NSMutableData *decoded = [NSMutableData dataWithLength: capacity];
        size_t produced = decodeLZFSE([decoded mutableBytes], capacity, payload.bytes, payload.length);
        if (produced == 0)
            return nil;
        if (produced < capacity) {
            [decoded setLength: produced];
            return decoded;
        }
    }
    return nil;
}

static BOOL isLZFSEStream(Span payload) {
    return payload.length >= 4 && memcmp(payload.bytes, "bvx", 3) == 0;
}

// The SVG document of a vector rendition's payload: plain text, or LZFSE compressed.
static NSData *svgDocument(Span payload) {
    if (isLZFSEStream(payload))
        return decodedLZFSEStream(payload);
    return [NSData dataWithBytes: payload.bytes length: payload.length];
}

// Run-length encoded rows into rows of width * pixelSize bytes.
static NSMutableData *decodeRunLength(Span data, size_t pixelSize, uint32_t width, uint32_t height) {
    if (data.length < 12 || le32(data.bytes + 4) != width || le32(data.bytes + 8) != height ||
        (size_t) height > (data.length - 12) / 4)
        return nil;
    size_t stride = (size_t) width * pixelSize;
    NSMutableData *result = [NSMutableData dataWithLength: stride * height];
    uint8_t *pixels = [result mutableBytes];
    for (uint32_t row = 0; row < height; row++) {
        size_t position = le32(data.bytes + 12 + 4 * (size_t) row);
        uint8_t *out = pixels + stride * row;
        size_t filled = 0;
        while (filled < width) {
            if (position + 4 > data.length)
                return nil;
            uint32_t word = le32(data.bytes + position);
            size_t count = word & 0x7fffffff;
            BOOL repeat = (word & 0x80000000) != 0;
            position += 4;
            if (count == 0 || count > width - filled)
                return nil;
            size_t length = repeat ? pixelSize : count * pixelSize;
            if (position + length > data.length)
                return nil;
            if (repeat) {
                for (size_t i = 0; i < count; i++)
                    memcpy(out + (filled + i) * pixelSize, data.bytes + position, pixelSize);
            } else {
                memcpy(out + filled * pixelSize, data.bytes + position, length);
            }
            position += length;
            filled += count;
        }
    }
    return result;
}

static BOOL appendLZFSE(NSMutableData *output, Span input, size_t expected) {
    if (expected == 0 || expected > (size_t) MaxImageSide * MaxImageSide * 4)
        return NO;
    size_t start = [output length];
    [output setLength: start + expected];
    size_t produced = decodeLZFSE((uint8_t *) [output mutableBytes] + start, expected, input.bytes, input.length);
    [output setLength: start + produced];
    return produced > 0;
}

// The "deepmap2" compression (11), as actool writes it for recent deployment targets. A block is a header of
// four words (a version, the bytes per pixel, a length, zero), "dmp2", a mode byte, a byte 1, a byte 10, the
// bytes per pixel, and the width and a row count (16 bits each), then:
//  1: the pixels as they are;
//  2: bands of rows, each a length and a stream holding the band's prediction residuals (the row count is the
//     height of a band, the last one shorter);
//  3: a length and a stream of the pixels;
//  4: the number of colors and the bytes of each (16 bits each), the colors, a length and a stream of one index
//     per pixel.
// A large image's data is in "KCBC" chunks, each with the rows it covers, top first, and its own block.
// A stream is LZFSE, or bare LZVN without the block header that names the two sizes (small data).
//
// The data of a mode 2 band is, for n pixels and h rows: n alpha bytes, h row filter types, then the high bytes
// and then the low bytes of the residuals, one (GA) or three (color) per pixel, padded to a multiple of 16
// bytes. A residual's low bit is its sign and the other bits its magnitude. A color pixel's three values are a
// luma Y, an orange chroma Co and a green chroma Cg, of the premultiplied color: G = Y + Cg,
// R = Y - Cg - Co, B = Y - Cg + Co. A value is its residual added to a prediction from the values of the pixels
// to the left (a), above (b) and above left (c), by the row's filter: 0 none; 1 a or b, a if the luma of b is
// at least as close to that of c as the luma of a is; 2 a; 3 b; 4 the mean of a and b rounded up (C division).
// The first pixel of a row is predicted from b, except by filters 0 and 2, which predict zero.
// Established black-box, from catalogs that actool compiled from our own images
// (darling-cocotron tests/fixtures/assetcatalog/make-xcassets-deepmap2.py and
// make-xcassets-deepmap2-predicted.py) and the pixels macOS 26.7.3 draws for them.
// Test: tests/appkit-asset-catalog-deepmap2-predicted.m of darling-cocotron.
enum {
    DeepmapRaw = 1,
    DeepmapPredicted = 2,
    DeepmapCompressed = 3,
    DeepmapPalette = 4,
    DeepmapHeaderSize = 28,
    DeepmapV1HeaderSize = 24,
};

static uint8_t clampByte(int value) {
    return value < 0 ? 0 : value > 255 ? 255 : value;
}

// Appends the pixels of one band of residuals, raw, of rows rows of width pixels.
static BOOL appendPredictedBand(NSMutableData *output, const uint8_t *raw, size_t pixelSize, uint32_t width,
                                uint32_t rows) {
    size_t channels = pixelSize == 4 ? 3 : 1;
    size_t count = (size_t) width * rows;
    const uint8_t *alpha = raw, *filters = raw + count;
    const uint8_t *high = filters + rows, *low = high + channels * count;
    // The values of the row above and of the current one.
    NSMutableData *lines = [NSMutableData dataWithLength: 2 * (size_t) width * channels * sizeof(int)];
    int *above = [lines mutableBytes], *current = above + (size_t) width * channels;
    size_t start = [output length];
    [output setLength: start + count * pixelSize];
    uint8_t *out = (uint8_t *) [output mutableBytes] + start;

    for (uint32_t row = 0; row < rows; row++) {
        uint8_t filter = filters[row];
        if (filter > 4)
            return NO;
        for (uint32_t column = 0; column < width; column++) {
            size_t pixel = (size_t) row * width + column;
            int *value = current + (size_t) column * channels;
            const int *a = value - channels, *b = above + (size_t) column * channels, *c = b - channels;
            // (the row above the first one is all zero)
            BOOL takeLeft = filter == 1 && column > 0 && abs(b[0] - c[0]) <= abs(a[0] - c[0]);
            for (size_t k = 0; k < channels; k++) {
                int prediction = 0;
                if (filter == 2)
                    prediction = column > 0 ? a[k] : 0;
                else if (filter != 0 && column == 0)
                    prediction = b[k];
                else if (filter == 1)
                    prediction = takeLeft ? a[k] : b[k];
                else if (filter == 3)
                    prediction = b[k];
                else if (filter == 4)
                    prediction = (a[k] + b[k] + 1) / 2;
                size_t i = pixel * channels + k;
                int code = low[i] | (high[i] << 8);
                value[k] = prediction + ((code & 1) ? -(code >> 1) : code >> 1);
                // Far outside what a byte channel needs: damaged data, and the sums could overflow.
                if (value[k] < -1024 || value[k] > 1024)
                    return NO;
            }
            uint8_t *target = out + pixel * pixelSize;
            if (channels == 3) {
                int y = value[0], co = value[1], cg = value[2];
                target[0] = clampByte(y - cg + co);
                target[1] = clampByte(y + cg);
                target[2] = clampByte(y - cg - co);
                target[3] = alpha[pixel];
            } else {
                target[0] = clampByte(value[0]);
                target[1] = alpha[pixel];
            }
        }
        int *swap = above;
        above = current;
        current = swap;
    }
    return YES;
}

// The stream that follows its length at offset in the block; *offset is moved past it.
static BOOL deepmapStream(Span block, size_t *offset, Span *out) {
    Span length;
    if (!spanWithin(block, *offset, 4, &length) || !spanWithin(block, *offset + 4, le32(length.bytes), out))
        return NO;
    *offset += 4 + out->length;
    return YES;
}

// Appends the expected bytes of a stream; NO if it holds another number.
static BOOL appendDeepmapStream(NSMutableData *output, Span stream, size_t expected) {
    if (expected == 0 || expected > (size_t) MaxImageSide * MaxImageSide * 4 || stream.length > UINT32_MAX)
        return NO;
    size_t start = [output length];
    if (stream.length >= 4 && memcmp(stream.bytes, "bvx", 3) == 0)
        return appendLZFSE(output, stream, expected) && [output length] - start == expected;
    uint32_t sizes[2] = { (uint32_t) expected, (uint32_t) stream.length };
    uint8_t header[12] = { 'b', 'v', 'x', 'n' };
    for (int i = 0; i < 8; i++)
        header[4 + i] = sizes[i / 4] >> (8 * (i % 4));
    NSMutableData *block = [NSMutableData dataWithBytes: header length: sizeof(header)];
    [block appendBytes: stream.bytes length: stream.length];
    [block appendBytes: "bvx$" length: 4];
    Span wrapped = { [block bytes], [block length] };
    return appendLZFSE(output, wrapped, expected) && [output length] - start == expected;
}

// Appends the pixels of one deepmap2 or deepmap block, rows rows of width pixels.
//
// The "deepmap" compression (10), as actool writes it for older deployment targets (macOS 10.14), has the same
// blocks with "dmap" in place of "dmp2" and a header that ends after the bytes per pixel (24 bytes: no width and
// row count). Seen with modes 1 and 3; mode 2, which needs the row count of a band, is not read.
// Established black-box, from catalogs that actool (Xcode 26.5) compiled from our own images for macOS 10.14.
// Test: tests/src/coreui_asset_catalog.m (the Mask image of Assets-mac.car).
static BOOL appendDeepmapBlock(NSMutableData *output, Span block, size_t pixelSize, uint32_t width, uint32_t rows) {
    if (block.length < DeepmapV1HeaderSize || block.bytes[23] != pixelSize || rows == 0)
        return NO;
    BOOL v1 = memcmp(block.bytes + 16, "dmap", 4) == 0;
    if (!v1 && (block.length < DeepmapHeaderSize || memcmp(block.bytes + 16, "dmp2", 4) != 0 ||
                le16(block.bytes + 24) != width))
        return NO;
    uint8_t mode = block.bytes[20];
    if (v1 && mode == DeepmapPredicted)
        return NO;
    size_t count = (size_t) width * rows, offset = v1 ? DeepmapV1HeaderSize : DeepmapHeaderSize;
    size_t start = [output length];
    Span stream;
    if (mode == DeepmapRaw) {
        if (!spanWithin(block, offset, count * pixelSize, &stream))
            return NO;
        [output appendBytes: stream.bytes length: stream.length];
        return YES;
    }
    if (mode == DeepmapCompressed)
        return deepmapStream(block, &offset, &stream) && appendDeepmapStream(output, stream, count * pixelSize);
    if (mode == DeepmapPredicted) {
        uint32_t bandRows = le16(block.bytes + 26);
        if (bandRows == 0)
            return NO;
        for (uint32_t done = 0; done < rows;) {
            uint32_t these = MIN(bandRows, rows - done);
            size_t length = these + (size_t) width * these * (pixelSize == 4 ? 7 : 3);
            length = (length + 15) & ~(size_t) 15;
            NSMutableData *raw = [NSMutableData data];
            if (!deepmapStream(block, &offset, &stream) || !appendDeepmapStream(raw, stream, length) ||
                !appendPredictedBand(output, [raw bytes], pixelSize, width, these))
                return NO;
            done += these;
        }
        return YES;
    }
    Span header, palette;
    if (mode != DeepmapPalette || !spanWithin(block, offset, 4, &header))
        return NO;
    size_t colors = le16(header.bytes), colorSize = le16(header.bytes + 2);
    offset += 4;
    if (colorSize != pixelSize || colors == 0 || colors > 256 || !spanWithin(block, offset, colors * colorSize, &palette))
        return NO;
    offset += palette.length;
    NSMutableData *indices = [NSMutableData data];
    if (!deepmapStream(block, &offset, &stream) || !appendDeepmapStream(indices, stream, count))
        return NO;
    [output setLength: start + count * pixelSize];
    const uint8_t *index = [indices bytes];
    uint8_t *out = (uint8_t *) [output mutableBytes] + start;
    for (size_t i = 0; i < count; i++) {
        if (index[i] >= colors)
            return NO;
        memcpy(out + i * pixelSize, palette.bytes + index[i] * colorSize, pixelSize);
    }
    return YES;
}

// The pixels of a deepmap2 rendition: one block, or a block per "KCBC" chunk.
static NSMutableData *decodeDeepmap(Span body, uint32_t chunkCount, size_t pixelSize, uint32_t width,
                                    uint32_t height) {
    NSMutableData *pixels = [NSMutableData data];
    if (body.length >= 4 && memcmp(body.bytes, "KCBC", 4) == 0) {
        size_t position = 0;
        uint32_t done = 0;
        for (uint32_t i = 0; i < chunkCount; i++) {
            Span chunk;
            if (!spanWithin(body, position, 20, &chunk) || memcmp(chunk.bytes, "KCBC", 4) != 0)
                return nil;
            uint32_t rows = le32(chunk.bytes + 12), length = le32(chunk.bytes + 16);
            if (rows > height - done || !spanWithin(body, position + 20, length, &chunk) ||
                !appendDeepmapBlock(pixels, chunk, pixelSize, width, rows))
                return nil;
            done += rows;
            position += 20 + length;
        }
        return done == height ? pixels : nil;
    }
    return appendDeepmapBlock(pixels, body, pixelSize, width, height) ? pixels : nil;
}

// The palette image compression (8), as actool writes it for older deployment targets (macOS 10.14) for images
// of few colors: an LZFSE stream that decodes to the word 0xCAFEF00D, a version word (1), the number of colors
// (16 bits) and the colors, four bytes each (alpha, red, green, blue), then the rows, top first, of one index per
// pixel. An index has 1, 2, 4 or 8 bits, the fewest that can number the colors; the indices of a row fill 16-bit
// little-endian units from the top bit down, and a row starts on a unit.
// Established black-box, from catalogs that actool (Xcode 26.5) compiled from our own images of 2, 3, 6 and 21
// colors for macOS 10.14. Test: tests/src/coreui_asset_catalog.m (the images of Assets-mac.car).
enum {
    PaletteMagic = 0xcafef00d,
    PaletteHeaderSize = 10,
};

static NSMutableData *decodePalette(Span body, uint32_t length, size_t pixelSize, uint32_t width, uint32_t height) {
    Span stream;
    if (pixelSize != 4 || body.length < 4 || memcmp(body.bytes, "bvx", 3) != 0 ||
        !spanWithin(body, 0, MIN((size_t) length, body.length), &stream))
        return nil;
    size_t widestRow = ((size_t) width * 8 + 15) / 16 * 2;
    NSMutableData *raw = [NSMutableData data];
    if (!appendLZFSE(raw, stream, PaletteHeaderSize + 256 * 4 + widestRow * height))
        return nil;
    const uint8_t *bytes = [raw bytes];
    size_t available = [raw length];
    if (available < PaletteHeaderSize || le32(bytes) != PaletteMagic || le32(bytes + 4) != 1)
        return nil;
    size_t colors = le16(bytes + 8);
    if (colors == 0 || colors > 256 || available < PaletteHeaderSize + colors * 4)
        return nil;
    unsigned bits = colors <= 2 ? 1 : colors <= 4 ? 2 : colors <= 16 ? 4 : 8;
    size_t rowLength = ((size_t) width * bits + 15) / 16 * 2;
    const uint8_t *palette = bytes + PaletteHeaderSize, *rows = palette + colors * 4;
    if (available - PaletteHeaderSize - colors * 4 < rowLength * height)
        return nil;
    NSMutableData *pixels = [NSMutableData dataWithLength: (size_t) width * height * 4];
    uint8_t *out = [pixels mutableBytes];
    for (uint32_t y = 0; y < height; y++) {
        for (uint32_t x = 0; x < width; x++, out += 4) {
            size_t bit = (size_t) x * bits;
            unsigned unit = le16(rows + (size_t) y * rowLength + bit / 16 * 2);
            unsigned index = (unit >> (16 - bits - bit % 16)) & ((1u << bits) - 1);
            if (index >= colors)
                return nil;
            // (to the BGRA bytes of the "ARGB" pixel format)
            const uint8_t *color = palette + index * 4;
            out[0] = color[3];
            out[1] = color[2];
            out[2] = color[1];
            out[3] = color[0];
        }
    }
    return pixels;
}

// The pixels of a bitmap rendition, rows top first, and their stride; nil if
// the rendition is not a bitmap this reader understands.
static NSData *decodeBitmapPixels(Span rendition, size_t *strideOut) {
    uint32_t width = le32(rendition.bytes + 12), height = le32(rendition.bytes + 16);
    size_t pixelSize = bytesPerPixel(le32(rendition.bytes + 24));
    Span data;
    if (pixelSize == 0 || width == 0 || height == 0 || width > MaxImageSide || height > MaxImageSide ||
        !renditionData(rendition, &data) || data.length < 16 || memcmp(data.bytes, "MLEC", 4) != 0)
        return nil;
    uint32_t compression = le32(data.bytes + 8), lengthOrCount = le32(data.bytes + 12);
    Span body;
    spanFrom(data, 16, &body);
    // Generous room for row padding: a stride rounded up to 64 bytes.
    size_t bound = ((size_t) width * pixelSize + 63) / 64 * 64 * height;

    NSMutableData *pixels = nil;
    if (compression == CompressionRunLength) {
        pixels = decodeRunLength(body, pixelSize, width, height);
    } else if (compression == CompressionLZFSE || compression == CompressionNone) {
        pixels = [NSMutableData data];
        if (body.length >= 4 && memcmp(body.bytes, "KCBC", 4) == 0) {
            size_t position = 0;
            for (uint32_t i = 0; i < lengthOrCount; i++) {
                Span chunk;
                if (!spanWithin(body, position, 20, &chunk) || memcmp(chunk.bytes, "KCBC", 4) != 0)
                    return nil;
                uint32_t length = le32(chunk.bytes + 16);
                if (!spanWithin(body, position + 20, length, &chunk))
                    return nil;
                if (compression == CompressionNone)
                    [pixels appendBytes: chunk.bytes length: chunk.length];
                else if (!appendLZFSE(pixels, chunk, bound - [pixels length]))
                    return nil;
                position += 20 + length;
            }
        } else {
            Span stream;
            if (!spanWithin(body, 0, MIN((size_t) lengthOrCount, body.length), &stream))
                return nil;
            if (compression == CompressionNone)
                [pixels appendBytes: stream.bytes length: stream.length];
            else if (!appendLZFSE(pixels, stream, bound))
                return nil;
        }
    } else if ((compression == CompressionDeepmap2 || compression == CompressionDeepmap) &&
               le32(rendition.bytes + 24) != PixelFormatRGB5) {
        pixels = decodeDeepmap(body, lengthOrCount, pixelSize, width, height);
    } else if (compression == CompressionPalette && le32(rendition.bytes + 24) == PixelFormatARGB) {
        pixels = decodePalette(body, lengthOrCount, pixelSize, width, height);
    }
    if (pixels == nil || [pixels length] % height != 0 || [pixels length] / height < (size_t) width * pixelSize)
        return nil;
    *strideOut = [pixels length] / height;
    return pixels;
}

static void releasePixels(void *info, const void *data, size_t size) {
    free((void *) data);
}

// A CGImage of the given region of the pixels, converted to premultiplied RGBA.
static CGImageRef createImageFromPixels(NSData *pixels, size_t stride, uint32_t pixelFormat, uint32_t x, uint32_t y,
                                        uint32_t width, uint32_t height) {
    size_t pixelSize = bytesPerPixel(pixelFormat);
    if (pixelSize == 0 || width == 0 || height == 0 || x + (size_t) width > stride / pixelSize ||
        (size_t) (y + height) * stride > [pixels length])
        return NULL;
    uint8_t *out = malloc((size_t) width * height * 4);
    if (out == NULL)
        return NULL;
    const uint8_t *in = [pixels bytes];
    for (uint32_t row = 0; row < height; row++) {
        const uint8_t *source = in + (size_t) (y + row) * stride + (size_t) x * pixelSize;
        uint8_t *target = out + (size_t) row * width * 4;
        for (uint32_t column = 0; column < width; column++, source += pixelSize, target += 4) {
            if (pixelFormat == PixelFormatARGB) {
                target[0] = source[2];
                target[1] = source[1];
                target[2] = source[0];
                target[3] = source[3];
            } else if (pixelFormat == PixelFormatRGB5) {
                uint16_t color = le16(source);
                target[0] = ((color >> 10) & 31) * 255 / 31;
                target[1] = ((color >> 5) & 31) * 255 / 31;
                target[2] = (color & 31) * 255 / 31;
                target[3] = 255;
            } else {
                target[0] = target[1] = target[2] = source[0];
                target[3] = source[1];
            }
        }
    }
    CGDataProviderRef provider = CGDataProviderCreateWithData(NULL, out, (size_t) width * height * 4, releasePixels);
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGImageRef image = CGImageCreate(width, height, 8, 32, (size_t) width * 4, space,
                                     (CGBitmapInfo) kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big, provider,
                                     NULL, false, kCGRenderingIntentDefault);
    CGColorSpaceRelease(space);
    CGDataProviderRelease(provider);
    return image;
}

static BOOL payloadOfDWAR(Span rendition, Span *payload) {
    Span data;
    return renditionData(rendition, &data) && data.length >= 12 && memcmp(data.bytes, "DWAR", 4) == 0 &&
           spanWithin(data, 12, le32(data.bytes + 8), payload);
}

// A record this reader does not decode leaves a color with only such records not found (nil), like an absent name.
// Logged once per (color space code, flags, component count) as stored; no meaning is attached to an unknown one.
static void noteSkippedColorRecord(uint32_t space, uint32_t flags, uint32_t count) {
    static NSMutableSet *noted = nil;
    NSNumber *kind = [NSNumber numberWithUnsignedLongLong: ((unsigned long long) (space | flags << 8) << 32) | count];
    @synchronized([_CUICarColor class]) {
        if (noted == nil)
            noted = [[NSMutableSet alloc] init];
        if ([noted containsObject: kind])
            return;
        [noted addObject: kind];
    }
    NSLog(@"CoreUI: asset catalog: a color record with color space code %u, flags %u and %u components is not supported; "
           "a named color with only such records is not found",
          space, flags, count);
}

enum { ColorFlagSystemReference = 1 };

// The name of the system color that a record ends with (see the layout above); nil if the trailer is malformed
// (a tag or version other than the ones seen, no name, a name past the end or with a NUL in it).
static NSString *systemColorNameOfRecord(Span trailer) {
    if (trailer.length < 12 || memcmp(trailer.bytes, "RLOC", 4) != 0 || le32(trailer.bytes + 4) != 1)
        return nil;
    size_t length = le32(trailer.bytes + 8);
    if (length == 0 || length > trailer.length - 12 || memchr(trailer.bytes + 12, 0, length) != NULL)
        return nil;
    return stringOfSpan((Span) { trailer.bytes + 12, length });
}

@implementation _CUICarStore

- (id)initWithData:(NSData *)data {
    if ((self = [super init]) == nil)
        return nil;
    _data = [data retain];
    for (int i = 0; i < 32; i++)
        _slots[i] = -1;

    BOMStore bom;
    Span keyFormat;
    if (data == nil || !bomOpen((Span) { [data bytes], [data length] }, &bom))
        return self;
    if (!bomVariable(&bom, "KEYFORMAT", &keyFormat) || keyFormat.length < 12 || memcmp(keyFormat.bytes, "tmfk", 4) != 0)
        return self;
    uint32_t count = le32(keyFormat.bytes + 8);
    if (count > (keyFormat.length - 12) / 4)
        return self;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t attribute = le32(keyFormat.bytes + 12 + 4 * i);
        if (attribute < 32)
            _slots[attribute] = i;
    }
    if (_slots[CUIAttributeIdentifier] < 0)
        return self;

    NSMutableDictionary *appearances = [NSMutableDictionary dictionary];
    NSMutableDictionary *identifiers = [NSMutableDictionary dictionary];
    NSMutableDictionary *renditions = [NSMutableDictionary dictionary];
    struct RenditionIndex index = { renditions, _slots };
    bomTree(&bom, "APPEARANCEKEYS", appearanceLeaf, appearances);
    bomTree(&bom, "FACETKEYS", facetLeaf, identifiers);
    bomTree(&bom, "RENDITIONS", renditionLeaf, &index);
    _appearanceNames = [appearances copy];
    _identifiers = [identifiers copy];
    _renditions = [renditions copy];
    _packedPixels = [[NSMutableDictionary alloc] init];
    _valid = YES;
    return self;
}

- (void)dealloc {
    [_data release];
    [_appearanceNames release];
    [_identifiers release];
    [_renditions release];
    [_packedPixels release];
    [super dealloc];
}

- (BOOL)isValid {
    return _valid;
}

- (NSArray *)appearanceNames {
    return [_appearanceNames allValues] ?: [NSArray array];
}

- (NSArray *)names {
    return [_identifiers allKeys] ?: [NSArray array];
}

- (NSArray *)renditionsForName:(NSString *)name {
    NSNumber *identifier = name ? [_identifiers objectForKey: name] : nil;
    return identifier ? [_renditions objectForKey: identifier] : nil;
}

- (uint16_t)attribute:(unsigned)attribute ofRendition:(_CUICarRendition *)rendition {
    return keyAttribute(_slots, keySpan(rendition), attribute);
}

- (NSString *)appearanceNameOfRendition:(_CUICarRendition *)rendition {
    uint16_t value = [self attribute: CUIAttributeAppearance ofRendition: rendition];
    NSString *name = [_appearanceNames objectForKey: [NSNumber numberWithUnsignedShort: value]];
    return name ? name : @"NSAppearanceNameSystem";
}

- (uint16_t)appearanceValueForName:(NSString *)name {
    for (NSNumber *value in _appearanceNames)
        if ([[_appearanceNames objectForKey: value] isEqual: name])
            return [value unsignedShortValue];
    return 0;
}

- (CUIRenditionKind)kindOfRendition:(_CUICarRendition *)rendition {
    uint32_t pixelFormat = le32(rendition->valueBytes + 24);
    uint16_t layout = le16(rendition->valueBytes + 36);
    if (layout == RenditionLayoutColor)
        return CUIRenditionKindColor;
    if (pixelFormat == PixelFormatDATA || layout == RenditionLayoutData)
        return CUIRenditionKindData;
    if (pixelFormat == PixelFormatPDF)
        return CUIRenditionKindPDF;
    if (pixelFormat == PixelFormatSVG)
        return CUIRenditionKindSVG;
    if (bytesPerPixel(pixelFormat) != 0 || pixelFormat == PixelFormatJPEG)
        return CUIRenditionKindBitmap;
    return CUIRenditionKindOther;
}

- (CGFloat)scaleOfRendition:(_CUICarRendition *)rendition {
    CGFloat scale = le32(rendition->valueBytes + 20) / 100.0;
    return scale > 0 ? scale : 1;
}

- (uint32_t)pixelWidthOfRendition:(_CUICarRendition *)rendition {
    return le32(rendition->valueBytes + 12);
}

- (uint32_t)pixelHeightOfRendition:(_CUICarRendition *)rendition {
    return le32(rendition->valueBytes + 16);
}

- (BOOL)isTemplateRendition:(_CUICarRendition *)rendition {
    CUIRenditionKind kind = [self kindOfRendition: rendition];
    BOOL jpeg = le32(rendition->valueBytes + 24) == PixelFormatJPEG;
    return ((kind == CUIRenditionKindBitmap && !jpeg) || kind == CUIRenditionKindSVG) &&
           ((le32(rendition->valueBytes + 8) >> 3) & 3) == 1;
}

- (NSString *)renditionNameOfRendition:(_CUICarRendition *)rendition {
    const char *name = (const char *) rendition->valueBytes + RenditionNameOffset;
    size_t length = strnlen(name, RenditionNameLength);
    return stringOfSpan((Span) { (const uint8_t *) name, length }) ?: @"";
}

// The image of an internal link: the frame of the packed rendition whose key has the attribute values the link
// lists.
- (CGImageRef)copyLinkedImage:(Span)rendition {
    Span link;
    if (!renditionTLV(rendition, TLVInternalLink, &link) || link.length < 30 || memcmp(link.bytes, "KLNI", 4) != 0)
        return NULL;
    uint32_t x = le32(link.bytes + 8), y = le32(link.bytes + 12), width = le32(link.bytes + 16), height = le32(link.bytes + 20);
    uint32_t keyLength = le32(link.bytes + 26);
    Span pairs;
    if (!spanWithin(link, 30, keyLength, &pairs))
        return NULL;

    uint32_t expectedFormat = le32(rendition.bytes + 24);
    _CUICarRendition *packed = nil;
    for (_CUICarRendition *candidate in [_renditions objectForKey: [NSNumber numberWithInt: -1]]) {
        if (le32(candidate->valueBytes + 24) != expectedFormat)
            continue;
        BOOL matches = YES;
        size_t pairCount = 0;
        for (size_t i = 0; i + 4 <= pairs.length && matches; i += 4) {
            uint16_t attribute = le16(pairs.bytes + i), value = le16(pairs.bytes + i + 2);
            if (attribute != 0) {
                pairCount++;
                if (keyAttribute(_slots, keySpan(candidate), attribute) != value)
                    matches = NO;
            }
        }
        if (!matches)
            continue;
        size_t nonZero = 0;
        for (size_t i = 0; i + 2 <= candidate->keyLength; i += 2)
            if (le16(candidate->keyBytes + i) != 0)
                nonZero++;
        if (nonZero == pairCount) {
            packed = candidate;
            break;
        }
        if (packed == nil)
            packed = candidate;
    }
    if (packed == nil)
        return NULL;

    NSArray *decoded;
    @synchronized(self) {
        NSValue *cacheKey = [NSValue valueWithPointer: packed->valueBytes];
        decoded = [[[_packedPixels objectForKey: cacheKey] retain] autorelease];
        if (decoded == nil) {
            size_t stride = 0;
            NSData *pixels = decodeBitmapPixels(valueSpan(packed), &stride);
            if (pixels == nil)
                return NULL;
            decoded = [NSArray arrayWithObjects: pixels, [NSNumber numberWithUnsignedLong: stride], nil];
            [_packedPixels setObject: decoded forKey: cacheKey];
        }
    }
    uint32_t packedHeight = le32(packed->valueBytes + 16);
    if (y > packedHeight || height > packedHeight - y)
        return NULL;
    uint32_t topY = packedHeight - y - height;
    return createImageFromPixels([decoded objectAtIndex: 0], [[decoded objectAtIndex: 1] unsignedLongValue],
                                 le32(packed->valueBytes + 24), x, topY, width, height);
}

- (CGImageRef)copyImageOfRendition:(_CUICarRendition *)rendition {
    Span value = valueSpan(rendition);
    uint32_t pixelFormat = le32(value.bytes + 24);
    if (pixelFormat == PixelFormatJPEG) {
        // The payload is the JPEG file as it was given to actool, with the same wrapper as a PDF.
        Span payload;
        if (!payloadOfDWAR(value, &payload))
            return NULL;
        CFDataRef data = CFDataCreate(NULL, payload.bytes, payload.length);
        CGImageSourceRef source = CGImageSourceCreateWithData(data, NULL);
        CFRelease(data);
        if (source == NULL)
            return NULL;
        CGImageRef image = CGImageSourceGetCount(source) > 0 ? CGImageSourceCreateImageAtIndex(source, 0, NULL) : NULL;
        CFRelease(source);
        return image;
    }
    if (le16(value.bytes + 36) == RenditionLayoutInternalLink)
        return [self copyLinkedImage: value];
    size_t stride = 0;
    NSData *pixels = decodeBitmapPixels(value, &stride);
    if (pixels == nil)
        return NULL;
    return createImageFromPixels(pixels, stride, pixelFormat, 0, 0, le32(value.bytes + 12), le32(value.bytes + 16));
}

- (NSData *)payloadOfRendition:(_CUICarRendition *)rendition {
    Span payload, data;
    if (!payloadOfDWAR(valueSpan(rendition), &payload))
        return nil;
    // The flags of a data set's record are 1 when its contents are LZFSE compressed (a set whose compression type
    // is "lossless"); other values are not read.
    if ([self kindOfRendition: rendition] == CUIRenditionKindData && renditionData(valueSpan(rendition), &data)) {
        uint32_t flags = le32(data.bytes + 4);
        if (flags == 1)
            return isLZFSEStream(payload) ? decodedLZFSEStream(payload) : nil;
        if (flags != 0)
            return nil;
    }
    if (le32(rendition->valueBytes + 24) == PixelFormatSVG)
        return svgDocument(payload);
    return [NSData dataWithBytes: payload.bytes length: payload.length];
}

- (NSString *)typeIdentifierOfRendition:(_CUICarRendition *)rendition {
    NSString *typeIdentifier = nil;
    Span utiSpan;
    // The entry of a catalog compiled by actool: the length of the string (with its NUL) as a little-endian word, a
    // reserved word, then the string.
    if (renditionTLV(valueSpan(rendition), TLVUTI, &utiSpan) && utiSpan.length > 8) {
        size_t declared = le32(utiSpan.bytes), available = utiSpan.length - 8;
        size_t length = strnlen((const char *) utiSpan.bytes + 8, declared < available ? declared : available);
        if (length > 0)
            typeIdentifier = stringOfSpan((Span) { utiSpan.bytes + 8, length });
    }
    return [typeIdentifier length] > 0 ? typeIdentifier : @"public.data";
}

// The rendition's layout (that of the link record, for a packed image) says how a sliced image is cut: 20 and
// 21 in three across, 23 and 24 in three down, 30 and 31 in nine; the first of each pair tiles the middle and
// the second stretches it. A TLV 1001 holds the number of pieces and their rectangles (x, y, width, height), top
// row first. actool keeps only as much of the middle as the set asks for, so the image is that much smaller than
// its source. Established on macOS 26.7.3 (test tests/appkit-asset-catalog-slices.m of darling-cocotron).
- (BOOL)getSlicesOfRendition:(_CUICarRendition *)rendition
                         top:(CGFloat *)top
                        left:(CGFloat *)left
                      bottom:(CGFloat *)bottom
                       right:(CGFloat *)right
                        tile:(BOOL *)tile {
    Span value = valueSpan(rendition), link, slices;
    uint16_t layout = le16(value.bytes + 36);
    if (layout == RenditionLayoutInternalLink) {
        if (!renditionTLV(value, TLVInternalLink, &link) || link.length < 26)
            return NO;
        layout = le16(link.bytes + 24);
    }
    BOOL across = layout == 20 || layout == 21, down = layout == 23 || layout == 24, nine = layout == 30 || layout == 31;
    if (!across && !down && !nine)
        return NO;
    size_t count = nine ? 9 : 3;
    if (!renditionTLV(value, TLVSlices, &slices) || slices.length < 4 + 16 * count || le32(slices.bytes) != count)
        return NO;
    CGFloat scale = [self scaleOfRendition: rendition];
    const uint8_t *first = slices.bytes + 4;
    *top = *left = *bottom = *right = 0;
    if (across || nine) {
        *left = le32(first + 8) / scale;
        *right = le32(first + 2 * 16 + 8) / scale;
    }
    if (down || nine) {
        *top = le32(first + 12) / scale;
        *bottom = le32(first + (nine ? 6 : 2) * 16 + 12) / scale;
    }
    *tile = layout == 20 || layout == 23 || layout == 30;
    return YES;
}

- (_CUICarColor *)colorOfRendition:(_CUICarRendition *)rendition {
    Span value = valueSpan(rendition), record;
    if (le16(value.bytes + 36) != RenditionLayoutColor ||
        !spanFrom(value, RenditionHeaderSize + (size_t) le32(value.bytes + 168), &record))
        return nil;
    if (record.length < 16 || memcmp(record.bytes, "RLOC", 4) != 0)
        return nil;
    uint32_t space = le32(record.bytes + 8) & 0xff;
    uint32_t flags = (le32(record.bytes + 8) >> 8) & 0xffffff;
    uint32_t count = le32(record.bytes + 12);
    if (count == 0 || count > 4 || count > (record.length - 16) / 8)
        return nil;
    static const CFStringRef *const spaces[] = {
        NULL, &kCGColorSpaceSRGB, &kCGColorSpaceGenericGrayGamma2_2, &kCGColorSpaceDisplayP3,
        &kCGColorSpaceExtendedSRGB, &kCGColorSpaceExtendedLinearSRGB, &kCGColorSpaceExtendedGray,
    };
    BOOL gray = space == 2 || space == 6;
    BOOL rgb = space == 1 || space == 3 || space == 4 || space == 5;
    NSString *systemName = nil;
    if (flags == ColorFlagSystemReference) {
        Span trailer;
        if (spanFrom(record, 16 + 8 * (size_t) count, &trailer))
            systemName = systemColorNameOfRecord(trailer);
    }
    BOOL shapeKnown = gray ? count == 2 : (rgb && count == 4);
    BOOL flagsKnown = flags == 0 || (flags == ColorFlagSystemReference && systemName != nil);
    if (!shapeKnown || !flagsKnown) {
        noteSkippedColorRecord(space, flags, count);
        return nil;
    }

    _CUICarColor *color = [[[_CUICarColor alloc] init] autorelease];
    color->rendition = [rendition retain];
    color->colorSpaceName = *spaces[space];
    color->componentCount = count;
    color->systemColorName = [systemName copy];
    for (uint32_t i = 0; i < count; i++)
        color->components[i] = leDouble(record.bytes + 16 + 8 * i);
    return color;
}

@end
