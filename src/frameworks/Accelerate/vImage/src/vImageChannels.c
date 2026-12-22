/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM40). Tests of this file: tests/src/vimage_channel_ops.c.
// Functions that move channels around without changing their depth, as described in the SDK's vImage Conversion.h.
// Values are copied bit for bit. What the header leaves open follows guest probe G-XM40 (Apple's library called in a
// Darling guest, arm64 only; x86_64 is assumed to match). Where Apple's library crashes on NULL, the error is
// kvImageNullPointerArgument.

/* Keep runtime NULL argument checks intact under -O2. */
#define VIMAGE_NON_NULL(...)
#include <Accelerate/vImage.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#define ANY_FLAGS (~(vImage_Flags)0)
#define STRICT_FLAGS ((vImage_Flags)(kvImageDoNotTile | kvImageGetTempBufferSize))
#define EXTRACT_FLAGS (STRICT_FLAGS | kvImagePrintDiagnosticsToConsole)

// Where one channel of a destination pixel comes from. A constant has no stride.
typedef struct {
    const uint8_t *data;
    size_t rowBytes, step;
} Channel;

static Channel channel_of(const vImage_Buffer *buf, unsigned index, unsigned channels, size_t size) {
    return (Channel){ (const uint8_t *)buf->data + index * size, buf->rowBytes, channels * size };
}

static Channel constant_channel(const void *value) {
    return (Channel){ value, 0, 0 };
}

// Every channel of a pixel is read before the pixel is written, which covers the in-place cases of the header.
static inline __attribute__((always_inline)) void copy_pixels(const vImage_Buffer *dest, const Channel *in,
                                                             unsigned channels, size_t size) {
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        uint8_t *out = (uint8_t *)dest->data + y * dest->rowBytes;
        for (vImagePixelCount x = 0; x < dest->width; x++) {
            uint8_t pixel[16];
            for (unsigned c = 0; c < channels; c++)
                memcpy(pixel + c * size, in[c].data + y * in[c].rowBytes + x * in[c].step, size);
            memcpy(out + x * channels * size, pixel, channels * size);
        }
    }
}

// The constant sizes let the compiler turn the copies into loads and stores.
static void copy_channels(const vImage_Buffer *dest, const Channel *in, unsigned channels, size_t size) {
    switch (size) {
        case 1: copy_pixels(dest, in, channels, 1); break;
        case 2: copy_pixels(dest, in, channels, 2); break;
        default: copy_pixels(dest, in, channels, 4); break;
    }
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM40). Tests of this file: tests/src/vimage_channel_ops.c.
// Where a bad argument and a bad flag are reported, around the temp buffer query and the empty destination.
typedef enum {
    ARGUMENT_FIRST,  // argument, flags, query, empty
    ARGUMENT_LAST,   // flags, query, empty, argument
    EMPTY_FIRST,     // query, empty, flags
} Order;

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM40). Tests of this file: tests/src/vimage_channel_ops.c.
// NULL structures and then sizes come first, NULL data last. A short rowBytes is not an error. *work is set when there
// are pixels to write.
static vImage_Error check(const vImage_Buffer *dest, const vImage_Buffer *src, const vImage_Buffer *other,
                          vImage_Flags flags, vImage_Flags allowed, bool invalid, Order order, bool *work) {
    *work = false;
    if (!dest || !src || !other)
        return kvImageNullPointerArgument;
    if (dest->width > src->width || dest->height > src->height ||
        dest->width > other->width || dest->height > other->height)
        return kvImageRoiLargerThanInputBuffer;
    if (order == ARGUMENT_FIRST && invalid)
        return kvImageInvalidParameter;
    if (order != EMPTY_FIRST && (flags & ~allowed))
        return kvImageUnknownFlagsBit;
    if (flags & allowed & kvImageGetTempBufferSize)
        return kvImageNoError;
    if (dest->width == 0 || dest->height == 0)
        return kvImageNoError;
    if (flags & ~allowed)
        return kvImageUnknownFlagsBit;
    if (invalid)
        return kvImageInvalidParameter;
    if (!dest->data || !src->data || !other->data)
        return kvImageNullPointerArgument;
    *work = true;
    return kvImageNoError;
}

// ---- permute, insert, overwrite with a constant, byte swap

static const uint8_t identity[4] = { 0, 1, 2, 3 };

// dest[c] = values[c] where copyMask selects channel c (0x8 is the first), else src[map[c]]. Consecutive values are
// valueStep bytes apart: 0 repeats a scalar.
static vImage_Error permute_insert(const vImage_Buffer *src, const vImage_Buffer *dest, unsigned channels,
                                   size_t size, const uint8_t *map, uint8_t copyMask, const void *values,
                                   size_t valueStep, bool invalid, vImage_Flags flags, vImage_Flags allowed,
                                   Order order) {
    for (unsigned c = 0; c < channels; c++)
        invalid = invalid || map[c] >= channels;
    bool work;
    vImage_Error error = check(dest, src, src, flags, allowed, invalid, order, &work);
    if (!work)
        return error;
    Channel in[4];
    for (unsigned c = 0; c < channels; c++) {
        in[c] = (copyMask & (0x8 >> c)) ? constant_channel((const uint8_t *)values + c * valueStep)
                                        : channel_of(src, map[c], channels, size);
    }
    copy_channels(dest, in, channels, size);
    return kvImageNoError;
}

#define PERMUTE(name, size, allowed) \
    vImage_Error name(const vImage_Buffer *src, const vImage_Buffer *dest, const uint8_t permuteMap[4], \
                      vImage_Flags flags) { \
        if (!permuteMap) \
            return kvImageNullPointerArgument; \
        return permute_insert(src, dest, 4, size, permuteMap, 0, NULL, 0, false, flags, allowed, ARGUMENT_FIRST); \
    }

PERMUTE(vImagePermuteChannels_ARGB8888, 1, ANY_FLAGS)
PERMUTE(vImagePermuteChannels_ARGB16U, 2, STRICT_FLAGS)
PERMUTE(vImagePermuteChannels_ARGB16F, 2, STRICT_FLAGS)
PERMUTE(vImagePermuteChannels_ARGBFFFF, 4, ANY_FLAGS)

vImage_Error vImagePermuteChannels_RGB888(const vImage_Buffer *src, const vImage_Buffer *dest,
                                          const uint8_t permuteMap[3], vImage_Flags flags) {
    // The header allows a NULL map as the identity; Apple's library crashes on it.
    return permute_insert(src, dest, 3, 1, permuteMap ? permuteMap : identity, 0, NULL, 0, false, flags, STRICT_FLAGS, ARGUMENT_LAST);
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM40). Tests of this file: tests/src/vimage_channel_ops.c.
// copyMask bits above 0xf are ignored.
#define MASKED_INSERT(name, type, size) \
    vImage_Error name(const vImage_Buffer *src, const vImage_Buffer *dest, const uint8_t permuteMap[4], \
                      uint8_t copyMask, const type backgroundColor, vImage_Flags flags) { \
        if (!permuteMap || !backgroundColor) \
            return kvImageNullPointerArgument; \
        return permute_insert(src, dest, 4, size, permuteMap, copyMask, backgroundColor, size, false, flags, \
                              STRICT_FLAGS, ARGUMENT_FIRST); \
    }

MASKED_INSERT(vImagePermuteChannelsWithMaskedInsert_ARGB8888, Pixel_8888, 1)
MASKED_INSERT(vImagePermuteChannelsWithMaskedInsert_ARGB16U, Pixel_ARGB_16U, 2)
MASKED_INSERT(vImagePermuteChannelsWithMaskedInsert_ARGBFFFF, Pixel_FFFF, 4)

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM40). Tests of this file: tests/src/vimage_channel_ops.c.
// The overwrites below ignore their flags, kvImageGetTempBufferSize included. A copyMask above 0xf is refused only if
// it selects no channel (seen for 0x10 and 0x80 against 0x1f and 0xff).
static bool selects_nothing(uint8_t copyMask) {
    return copyMask && !(copyMask & 0xf);
}

#define OVERWRITE_SCALAR(name, type) \
    vImage_Error name(type scalar, const vImage_Buffer *src, const vImage_Buffer *dest, uint8_t copyMask, \
                      vImage_Flags flags) { \
        return permute_insert(src, dest, 4, sizeof(type), identity, copyMask, &scalar, 0, selects_nothing(copyMask), \
                              kvImageNoFlags, STRICT_FLAGS, ARGUMENT_FIRST); \
    }

OVERWRITE_SCALAR(vImageOverwriteChannelsWithScalar_ARGB8888, Pixel_8)
OVERWRITE_SCALAR(vImageOverwriteChannelsWithScalar_ARGBFFFF, Pixel_F)

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM40). Tests of this file: tests/src/vimage_channel_ops.c.
// The header's pseudocode ORs the_pixel into the row; only its selected channels are taken, as for scalars. The 16-bit
// function takes any copyMask.
#define OVERWRITE_PIXEL(name, type, size) \
    vImage_Error name(const type the_pixel, const vImage_Buffer *src, const vImage_Buffer *dest, uint8_t copyMask, \
                      vImage_Flags flags) { \
        if (!the_pixel) \
            return kvImageNullPointerArgument; \
        return permute_insert(src, dest, 4, size, identity, copyMask, the_pixel, size, \
                              size != 2 && selects_nothing(copyMask), kvImageNoFlags, STRICT_FLAGS, ARGUMENT_FIRST); \
    }

OVERWRITE_PIXEL(vImageOverwriteChannelsWithPixel_ARGB8888, Pixel_8888, 1)
OVERWRITE_PIXEL(vImageOverwriteChannelsWithPixel_ARGB16U, Pixel_ARGB_16U, 2)
OVERWRITE_PIXEL(vImageOverwriteChannelsWithPixel_ARGBFFFF, Pixel_FFFF, 4)

vImage_Error vImageByteSwap_Planar16U(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags) {
    static const uint8_t swapped[2] = { 1, 0 };
    // One 16-bit pixel is two one-byte channels.
    return permute_insert(src, dest, 2, 1, swapped, 0, NULL, 0, false, flags, STRICT_FLAGS, EMPTY_FIRST);
}

// ---- overwrite from a second buffer

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM40). Tests of this file: tests/src/vimage_channel_ops.c.
// dest[c] = newSrc[c] where copyMask selects channel c, else origSrc[c]. A planar newSrc (newChannels 1) is used for
// every selected channel. The flags are ignored.
static vImage_Error replace_float(const vImage_Buffer *newSrc, unsigned newChannels, const vImage_Buffer *origSrc,
                                  const vImage_Buffer *dest, uint8_t copyMask, bool invalid) {
    bool work;
    vImage_Error error = check(dest, origSrc, newSrc, kvImageNoFlags, STRICT_FLAGS, invalid, ARGUMENT_FIRST, &work);
    if (!work)
        return error;

    // A plane sharing dest's memory would be overwritten by the wider pixels before it is read.
    void *staged = NULL;
    vImage_Buffer plane;
    if (newChannels == 1 && newSrc->data == dest->data) {
        staged = calloc(dest->height, dest->width * sizeof(Pixel_F));
        if (!staged)
            return kvImageMemoryAllocationError;
        plane = (vImage_Buffer){ staged, dest->height, dest->width, dest->width * sizeof(Pixel_F) };
        Channel from = channel_of(newSrc, 0, 1, sizeof(Pixel_F));
        copy_channels(&plane, &from, 1, sizeof(Pixel_F));
        newSrc = &plane;
    }

    Channel in[4];
    for (unsigned c = 0; c < 4; c++) {
        in[c] = (copyMask & (0x8 >> c))
                    ? channel_of(newSrc, newChannels == 1 ? 0 : c, newChannels, sizeof(Pixel_F))
                    : channel_of(origSrc, c, 4, sizeof(Pixel_F));
    }
    copy_channels(dest, in, 4, sizeof(Pixel_F));
    free(staged);
    return kvImageNoError;
}

vImage_Error vImageOverwriteChannels_ARGBFFFF(const vImage_Buffer *newSrc, const vImage_Buffer *origSrc,
                                              const vImage_Buffer *dest, uint8_t copyMask, vImage_Flags flags) {
    return replace_float(newSrc, 1, origSrc, dest, copyMask, copyMask > 0xf);
}

vImage_Error vImageSelectChannels_ARGBFFFF(const vImage_Buffer *newSrc, const vImage_Buffer *origSrc,
                                           const vImage_Buffer *dest, uint8_t copyMask, vImage_Flags flags) {
    return replace_float(newSrc, 4, origSrc, dest, copyMask, false);
}

// ---- extract

static vImage_Error extract(const vImage_Buffer *src, const vImage_Buffer *dest, long channelIndex, size_t size,
                            vImage_Flags flags) {
    bool work;
    vImage_Error error = check(dest, src, src, flags, EXTRACT_FLAGS, channelIndex < 0 || channelIndex > 3,
                               ARGUMENT_FIRST, &work);
    if (!work)
        return error;
    Channel in = channel_of(src, (unsigned)channelIndex, 4, size);
    copy_channels(dest, &in, 1, size);
    return kvImageNoError;
}

#define EXTRACT(name, size) \
    vImage_Error name(const vImage_Buffer *src, const vImage_Buffer *dest, long channelIndex, vImage_Flags flags) { \
        return extract(src, dest, channelIndex, size, flags); \
    }

EXTRACT(vImageExtractChannel_ARGB8888, 1)
EXTRACT(vImageExtractChannel_ARGB16U, 2)
EXTRACT(vImageExtractChannel_ARGBFFFF, 4)

// ---- table lookup

static vImage_Error look_up(const vImage_Buffer *src, const vImage_Buffer *dest, unsigned channels,
                            const Pixel_8 *const tables[], vImage_Flags flags) {
    bool work;
    vImage_Error error = check(dest, src, src, flags, kvImageDoNotTile, false, EMPTY_FIRST, &work);
    if (!work)
        return error;
    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *in = (const uint8_t *)src->data + y * src->rowBytes;
        uint8_t *out = (uint8_t *)dest->data + y * dest->rowBytes;
        for (vImagePixelCount x = 0; x < dest->width; x++) {
            for (unsigned c = 0; c < channels; c++) {
                uint8_t value = in[x * channels + c];
                out[x * channels + c] = tables[c] ? tables[c][value] : value;
            }
        }
    }
    return kvImageNoError;
}

vImage_Error vImageTableLookUp_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest,
                                       const Pixel_8 table[256], vImage_Flags flags) {
    if (!table)
        return kvImageNullPointerArgument;
    const Pixel_8 *const tables[1] = { table };
    return look_up(src, dest, 1, tables, flags);
}

vImage_Error vImageTableLookUp_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
                                        const Pixel_8 alphaTable[256], const Pixel_8 redTable[256],
                                        const Pixel_8 greenTable[256], const Pixel_8 blueTable[256],
                                        vImage_Flags flags) {
    // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
    // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
    // only (guest probe G-XM40). Tests of this file: tests/src/vimage_channel_ops.c.
    // A NULL table leaves its channel unchanged.
    const Pixel_8 *const tables[4] = { alphaTable, redTable, greenTable, blueTable };
    return look_up(src, dest, 4, tables, flags);
}

// ---- fills

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM40). Tests of this file: tests/src/vimage_channel_ops.c.
// The fills ignore their flags and, except vImageBufferFill_ARGB8888, write their rows at whatever stride they are
// given. The probe did not call vImageBufferFill_ARGB8888: its flags are covered by the QUIRK below, and its rowBytes
// check is Darling's own.
static vImage_Error fill(const vImage_Buffer *dest, const void *color, unsigned channels, size_t size,
                         bool checkRowBytes) {
    if (!dest || !color)
        return kvImageNullPointerArgument;
    // An empty buffer has no pixels to write, so it is not an error and its data pointer is unused.
    if (dest->width == 0 || dest->height == 0)
        return kvImageNoError;
    if (!dest->data)
        return kvImageNullPointerArgument;
    size_t pixel = channels * size;
    if (checkRowBytes && (dest->width > SIZE_MAX / pixel || dest->rowBytes < dest->width * pixel ||
                          dest->rowBytes > SIZE_MAX / dest->height))
        return kvImageInvalidRowBytes;

    Channel in[4];
    for (unsigned c = 0; c < channels; c++)
        in[c] = constant_channel((const uint8_t *)color + c * size);
    copy_channels(dest, in, channels, size);
    return kvImageNoError;
}

#define BUFFER_FILL(name, type, channels, checkRowBytes) \
    vImage_Error name(const vImage_Buffer *dest, const type color, vImage_Flags flags) { \
        return fill(dest, color, channels, sizeof(type) / (channels), checkRowBytes); \
    }

// QUIRK: the flags are not validated. kvImageNoFlags and kvImageDoNotTile are the documented
// values, but unknown bits and the other kvImage flags are accepted and ignored (alpha is never
// preserved) instead of returning kvImageUnknownFlagsBit. Evidence: black-box observation on
// macOS 26.7 (tier 2). Test: vimage_buffer_fill_argb8888 (unknown flags, "quirk" checks).
BUFFER_FILL(vImageBufferFill_ARGB8888, Pixel_8888, 4, true)
BUFFER_FILL(vImageBufferFill_ARGB16U, Pixel_ARGB_16U, 4, false)
BUFFER_FILL(vImageBufferFill_ARGB16S, Pixel_ARGB_16S, 4, false)
BUFFER_FILL(vImageBufferFill_ARGB16F, Pixel_ARGB_16F, 4, false)
BUFFER_FILL(vImageBufferFill_ARGBFFFF, Pixel_FFFF, 4, false)
BUFFER_FILL(vImageBufferFill_CbCr8, Pixel_88, 2, false)
BUFFER_FILL(vImageBufferFill_CbCr16U, Pixel_16U16U, 2, false)
BUFFER_FILL(vImageBufferFill_CbCr16S, Pixel_16S16S, 2, false)

#define PLANAR_FILL(name, type) \
    vImage_Error name(type scalar, const vImage_Buffer *dest, vImage_Flags flags) { \
        return fill(dest, &scalar, 1, sizeof(type), false); \
    }

PLANAR_FILL(vImageOverwriteChannelsWithScalar_Planar8, Pixel_8)
PLANAR_FILL(vImageOverwriteChannelsWithScalar_Planar16U, Pixel_16U)
PLANAR_FILL(vImageOverwriteChannelsWithScalar_Planar16S, Pixel_16S)
PLANAR_FILL(vImageOverwriteChannelsWithScalar_Planar16F, Pixel_16F)
PLANAR_FILL(vImageOverwriteChannelsWithScalar_PlanarF, Pixel_F)
