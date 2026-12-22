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
// only (guest probe G-XM60 and G-XM67). Tests of this file: tests/src/vimage_10bit.c.
// The conversions between 10-bit RGB pixels and ARGB pixels, as declared in the SDK's vImage Conversion.h. The
// rounding, the accepted ranges and flags and the errors follow guest probes G-XM60 and G-XM67 (Apple's library called
// in a Darling guest, arm64 only; x86_64 is assumed to match). Where Apple's library crashes on NULL, the error is
// kvImageNullPointerArgument.
//
// Not copied:
// - ARGB2101010 to ARGB16Q12 with ranges 64...940 and 100...118 gives an opaque alpha of 4095, except in the last
//   width % 8 pixels (seen with 64...940); here it is 4096, as for 0...1023;
// - ARGB16Q12 to ARGB/XRGB2101010 lets an outputMin or outputMax outside 0...1023 spill into the neighbouring fields;
//   here both are limited to 0...1023, as Apple limits them for RGBA1010102;
// - from floats with rangeMin > 0, a scaled float that overflows int32 once rangeMin is added (about 2^31/range and up,
//   +inf) wraps negative on Apple, giving rangeMin, or 0 with kvImageDoNotClamp; here it gives the maximum;
// - to ARGB16Q12, the saturation Conversion.h specifies applies to every range. Apple differs for narrow ranges,
//   mostly wrapping modulo 65536 (seen with 100...103 and 100...118, possible for widths of 127 or less),
//   and from RGBA1010102 with -70000...70000, where x - rangeMin is truncated to int16;
// - from ARGB16Q12 to the three 10-bit formats with -70000...70000: Apple's results are unexplained.
//
// Widening conversions do not work in place; Apple's in-place results also differ from its separate-buffer ones.

#include <Accelerate/vImage.h>
#include <math.h>
#include <stdbool.h>
#include <string.h>
#include "vImageInternal.h"

// The ARGB side of a conversion.
typedef enum { TYPE_8, TYPE_16Q12, TYPE_16U, TYPE_F, TYPE_16F } Type;
// RGBA1010102 is R, G, B, A from the top bit down, big endian; the others are A or X, R, G, B, little endian.
typedef enum { RGBA1010102, XRGB2101010, ARGB2101010 } Packed;

typedef struct {
    int64_t min, size;          // the 10-bit range
    int64_t scale;              // from the range to 8 bits or 16Q12, in 1/32768
    int32_t outMin, outMax;     // limits of the colour fields made from 16Q12
} Range;

static inline int64_t clamp(int64_t value, int64_t low, int64_t high) {
    value = value < low ? low : value;
    return value > high ? high : value;
}

static inline uint32_t float_bits(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

// The float alpha argument of the XRGB2101010 sources; NaN passes.
static inline float float_alpha(float alpha, vImage_Flags flags) {
    if (flags & kvImageDoNotClamp)
        return alpha;
    return alpha < 0 ? 0 : alpha > 1 ? 1 : alpha;
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM60 and G-XM67). Tests of this file: tests/src/vimage_10bit.c.
// One colour of an ARGB pixel, as the bits of its element, from a 10-bit field. Apple rounds some conversions another
// way in the pixels after the last whole vector of a row; tail is set for them.
static inline __attribute__((always_inline)) uint32_t from_field(Type type, uint32_t field, const Range *range,
                                                                 bool noClamp, bool tail) {
    const int64_t value = (int64_t)field - range->min;
    switch (type) {
        case TYPE_8:
            return (uint32_t)clamp((value * range->scale + 16384) >> 15, 0, 255);
        case TYPE_16Q12:
            if (tail)
                return (uint16_t)clamp((value * 4096 + range->size / 2) / range->size, INT16_MIN, INT16_MAX);
            return (uint16_t)clamp((value * range->scale + 16384) >> 15, INT16_MIN, INT16_MAX);
        case TYPE_16U:
            return (uint32_t)clamp((value * 65535 + (range->size >> 1)) / range->size, 0, 65535);
        default: {
            int64_t t = noClamp ? field : clamp(field, range->min, range->min + range->size);
            float result = (float)(t - range->min) * (1.0f / (float)range->size);
            // The product can be just below 1 for the top of the range. A tail field equal to rangeMax was not probed.
            if (tail && !noClamp && value > range->size)
                result = 1.0f;
            return type == TYPE_F ? float_bits(result) : float_to_half(result);
        }
    }
}

// The alpha element made from the 2-bit alpha.
static inline __attribute__((always_inline)) uint32_t from_alpha(Type type, uint32_t alpha) {
    switch (type) {
        case TYPE_8:
            return alpha * 85;
        case TYPE_16Q12:
            return (alpha * 4096 + 1) / 3;
        case TYPE_16U:
            return (alpha * 65535 + 1) / 3;
        case TYPE_F:
            return float_bits((float)alpha / 3.0f);
        default:
            return float_to_half((float)alpha / 3.0f);
    }
}

// One field of a 10-bit pixel from an element of an ARGB pixel; channel 0 is alpha.
static inline __attribute__((always_inline)) uint32_t to_field(Type type, unsigned channel, uint32_t element,
                                                               const Range *range, bool noClamp) {
    const int64_t mul = channel ? range->size : 3, add = channel ? range->min : 0, limit = channel ? 1023 : 3;
    switch (type) {
        case TYPE_8:
            return (uint32_t)clamp((element * mul + 127) / 255 + add, 0, limit);
        case TYPE_16U: {
            if (!channel)
                return (element * 3 + 32767) / 65535;
            // A rounded factor instead of the exact quotient.
            int64_t factor = ((mul << 22) + 32767) / 65535;
            return (uint32_t)clamp(((element * factor + (1 << 21)) >> 22) + add, 0, limit);
        }
        case TYPE_16Q12: {
            int64_t t = (((int16_t)element * mul + 2048) >> 12) + add;
            return (uint32_t)clamp(t, channel ? range->outMin : 0, channel ? range->outMax : 3);
        }
        default: {
            float value;
            memcpy(&value, &element, sizeof(value));
            value *= (float)mul;
            // Nearest, ties to even; NaN is 0.
            int64_t t = value != value ? 0 : llrintf(fminf(fmaxf(value, -0x1p31f), 0x1p31f));
            t += add;
            return (uint32_t)(noClamp ? clamp(t, 0, limit) : clamp(t, add, add + mul));
        }
    }
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM60 and G-XM67). Tests of this file: tests/src/vimage_10bit.c.
// Errors in Apple's order. *work is set when there are pixels to write.
static vImage_Error check(const vImage_Buffer *src, const vImage_Buffer *dest, Packed packed, Type type, bool toARGB,
                          int32_t rangeMin, int32_t rangeMax, int32_t outMin, int32_t outMax,
                          const uint8_t *permuteMap, vImage_Flags flags, bool *work) {
    // These two limit the range instead of rejecting it, and look at the map later than the others.
    const bool rgba8 = packed == RGBA1010102 && type == TYPE_8;
    *work = false;
    if (!src || !dest)
        return kvImageNullPointerArgument;
    if (dest->width > src->width || dest->height > src->height)
        return kvImageRoiLargerThanInputBuffer;

    vImage_Flags known = kvImageDoNotTile | kvImageGetTempBufferSize;
    if ((type == TYPE_8 && (toARGB || packed == RGBA1010102)) || (type == TYPE_16U && toARGB && packed == RGBA1010102))
        known |= kvImagePrintDiagnosticsToConsole;
    if (type == TYPE_F || type == TYPE_16F)
        known |= kvImageDoNotClamp;
    if (flags & ~known)
        return kvImageUnknownFlagsBit;

    const bool anyRange = rgba8 || (type == TYPE_16Q12 && (packed == RGBA1010102 || !toARGB));
    if (rangeMin >= rangeMax || (!anyRange && (rangeMin < 0 || rangeMax > 1023)))
        return kvImageInvalidParameter;
    // Nothing is left of a range wholly outside the field once it is limited.
    if (rgba8 && (rangeMin >= 1023 || rangeMax <= 0))
        return kvImageInvalidParameter;
    if (type == TYPE_16Q12 && !toARGB && outMin > outMax)
        return kvImageInvalidParameter;

    bool badMap = permuteMap && (permuteMap[0] > 3 || permuteMap[1] > 3 || permuteMap[2] > 3 || permuteMap[3] > 3);
    if (badMap && !rgba8)
        return kvImageInvalidParameter;
    if ((flags & kvImageGetTempBufferSize) || dest->width == 0 || dest->height == 0)
        return kvImageNoError;
    if (badMap)
        return kvImageInvalidParameter;
    if (!src->data || !dest->data)
        return kvImageNullPointerArgument;
    *work = true;
    return kvImageNoError;
}

// alpha holds the element of the destination's alpha for XRGB2101010 sources. Each pixel is read before it is written.
static inline __attribute__((always_inline)) vImage_Error convert(
        const vImage_Buffer *src, const vImage_Buffer *dest, Packed packed, Type type, bool toARGB, uint32_t alpha,
        int32_t rangeMin, int32_t rangeMax, int32_t outMin, int32_t outMax, const uint8_t permuteMap[4],
        vImage_Flags flags) {
    bool work;
    vImage_Error error = check(src, dest, packed, type, toARGB, rangeMin, rangeMax, outMin, outMax, permuteMap, flags,
                               &work);
    if (!work)
        return error;

    if (packed == RGBA1010102 && type == TYPE_8) {
        rangeMin = (int32_t)clamp(rangeMin, 0, 1023);
        rangeMax = (int32_t)clamp(rangeMax, 0, 1023);
    }
    const int64_t size = (int64_t)rangeMax - rangeMin;
    const int64_t one = type == TYPE_8 ? 255 : 4096;
    // The factor is rounded up for 8 bits.
    const Range range = { rangeMin, size, ((one << 15) + (type == TYPE_8 ? size - 1 : size / 2)) / size,
                          (int32_t)clamp(outMin, 0, 1023), (int32_t)clamp(outMax, 0, 1023) };

    static const uint8_t identity[4] = { 0, 1, 2, 3 };
    const uint8_t *map = permuteMap ? permuteMap : identity;
    const bool noClamp = flags & kvImageDoNotClamp;
    const size_t bytes = type == TYPE_8 ? 1 : type == TYPE_F ? 4 : 2;
    const size_t srcPixel = toARGB ? 4 : 4 * bytes, destPixel = toARGB ? 4 * bytes : 4;

    vImagePixelCount tailStart = dest->width;
    if (type == TYPE_F)
        tailStart -= dest->width % 4;
    else if (type == TYPE_16Q12 && packed == RGBA1010102)
        tailStart -= dest->width % 8;

    for (vImagePixelCount y = 0; y < dest->height; y++) {
        const uint8_t *in = (const uint8_t *)src->data + y * src->rowBytes;
        uint8_t *out = (uint8_t *)dest->data + y * dest->rowBytes;
        for (vImagePixelCount x = 0; x < dest->width; x++, in += srcPixel, out += destPixel) {
            if (toARGB) {
                uint32_t word, value[4];
                memcpy(&word, in, sizeof(word));
                if (packed == RGBA1010102)
                    word = __builtin_bswap32(word);
                value[0] = packed == XRGB2101010 ? alpha
                         : from_alpha(type, packed == RGBA1010102 ? word & 3 : word >> 30);
                for (unsigned c = 1; c < 4; c++) {
                    unsigned shift = (packed == RGBA1010102 ? 32 : 30) - 10 * c;
                    value[c] = from_field(type, (word >> shift) & 1023, &range, noClamp, x >= tailStart);
                }
                // Both architectures are little endian: the element is the low bytes of the value.
                for (unsigned c = 0; c < 4; c++)
                    memcpy(out + c * bytes, &value[map[c]], bytes);
            } else {
                uint32_t element[4] = { 0 }, field[4];
                for (unsigned c = 0; c < 4; c++)
                    memcpy(&element[c], in + c * bytes, bytes);
                for (unsigned c = 0; c < 4; c++)
                    field[c] = to_field(type, c, element[map[c]], &range, noClamp);
                uint32_t word;
                if (packed == RGBA1010102) {
                    word = __builtin_bswap32(field[1] << 22 | field[2] << 12 | field[3] << 2 | field[0]);
                } else {
                    uint32_t a = packed == XRGB2101010 ? 0 : field[0];
                    word = a << 30 | field[1] << 20 | field[2] << 10 | field[3];
                }
                memcpy(out, &word, sizeof(word));
            }
        }
    }
    return kvImageNoError;
}

#define TO_ARGB(name, packed, type) \
    vImage_Error vImageConvert_##name(const vImage_Buffer *src, const vImage_Buffer *dest, int32_t rangeMin, \
                                      int32_t rangeMax, const uint8_t permuteMap[4], vImage_Flags flags) { \
        return convert(src, dest, packed, type, true, 0, rangeMin, rangeMax, 0, 0, permuteMap, flags); \
    }

// XRGB2101010 sources take the alpha of the result as an argument; element is its bits.
#define XRGB_TO_ARGB(name, type, AlphaType, element) \
    vImage_Error vImageConvert_##name(const vImage_Buffer *src, AlphaType alpha, const vImage_Buffer *dest, \
                                      int32_t rangeMin, int32_t rangeMax, const uint8_t permuteMap[4], \
                                      vImage_Flags flags) { \
        return convert(src, dest, XRGB2101010, type, true, element, rangeMin, rangeMax, 0, 0, permuteMap, flags); \
    }

#define FROM_ARGB(name, packed, type) \
    vImage_Error vImageConvert_##name(const vImage_Buffer *src, const vImage_Buffer *dest, int32_t rangeMin, \
                                      int32_t rangeMax, const uint8_t permuteMap[4], vImage_Flags flags) { \
        return convert(src, dest, packed, type, false, 0, rangeMin, rangeMax, 0, 0, permuteMap, flags); \
    }

#define FROM_ARGB16Q12(name, packed) \
    vImage_Error vImageConvert_##name(const vImage_Buffer *src, const vImage_Buffer *dest, int32_t rangeMin, \
                                      int32_t rangeMax, int32_t outMin, int32_t outMax, \
                                      const uint8_t permuteMap[4], vImage_Flags flags) { \
        return convert(src, dest, packed, TYPE_16Q12, false, 0, rangeMin, rangeMax, outMin, outMax, permuteMap, \
                       flags); \
    }

TO_ARGB(RGBA1010102ToARGB8888, RGBA1010102, TYPE_8)
TO_ARGB(RGBA1010102ToARGB16Q12, RGBA1010102, TYPE_16Q12)
TO_ARGB(RGBA1010102ToARGB16U, RGBA1010102, TYPE_16U)
TO_ARGB(ARGB2101010ToARGB8888, ARGB2101010, TYPE_8)
TO_ARGB(ARGB2101010ToARGB16Q12, ARGB2101010, TYPE_16Q12)
TO_ARGB(ARGB2101010ToARGB16U, ARGB2101010, TYPE_16U)
TO_ARGB(ARGB2101010ToARGBFFFF, ARGB2101010, TYPE_F)
TO_ARGB(ARGB2101010ToARGB16F, ARGB2101010, TYPE_16F)

XRGB_TO_ARGB(XRGB2101010ToARGB8888, TYPE_8, Pixel_8, alpha)
XRGB_TO_ARGB(XRGB2101010ToARGB16Q12, TYPE_16Q12, int16_t, (uint16_t)alpha)
XRGB_TO_ARGB(XRGB2101010ToARGB16U, TYPE_16U, uint16_t, alpha)
XRGB_TO_ARGB(XRGB2101010ToARGBFFFF, TYPE_F, Pixel_F, float_bits(float_alpha(alpha, flags)))
XRGB_TO_ARGB(XRGB2101010ToARGB16F, TYPE_16F, Pixel_F, float_to_half(float_alpha(alpha, flags)))

FROM_ARGB(ARGB8888ToRGBA1010102, RGBA1010102, TYPE_8)
FROM_ARGB(ARGB8888ToXRGB2101010, XRGB2101010, TYPE_8)
FROM_ARGB(ARGB8888ToARGB2101010, ARGB2101010, TYPE_8)
FROM_ARGB(ARGB16UToRGBA1010102, RGBA1010102, TYPE_16U)
FROM_ARGB(ARGB16UToXRGB2101010, XRGB2101010, TYPE_16U)
FROM_ARGB(ARGB16UToARGB2101010, ARGB2101010, TYPE_16U)
FROM_ARGB(ARGBFFFFToXRGB2101010, XRGB2101010, TYPE_F)
FROM_ARGB(ARGBFFFFToARGB2101010, ARGB2101010, TYPE_F)

FROM_ARGB16Q12(ARGB16Q12ToRGBA1010102, RGBA1010102)
FROM_ARGB16Q12(ARGB16Q12ToXRGB2101010, XRGB2101010)
FROM_ARGB16Q12(ARGB16Q12ToARGB2101010, ARGB2101010)
