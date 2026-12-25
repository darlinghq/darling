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
// only (guest probe G-XM65). Tests of this file: tests/src/vimage_histogram.c.
// The histogram functions of the SDK's vImage Histogram.h. The arithmetic, the flags and the errors follow guest probe
// G-XM65 (Apple's library called in a Darling guest, arm64 only; x86_64 is assumed to match). Where Apple's library
// crashes on NULL, the error is kvImageNullPointerArgument.
//
// Differences from Apple:
// - the NaN results of ContrastStretch_PlanarF and ARGBFFFF are 0x7fc00000; Apple's vary between elements;
// - the caller's temp buffer is used only when it is 8-byte aligned.
//
// Where Apple differs from the header, this follows Apple:
// - a destination smaller than the source is accepted. The histogram is still that of the whole source. Equalization
//   and the 8-bit ends-in percentages count the destination's pixels (the equalized byte wraps), the float ends-in
//   percentages the source's, except percent_low of ARGBFFFF (that exception rests on a single probed line).
//   ContrastStretch_PlanarF and ARGBFFFF look at the destination's region only;
// - the float EndsInContrastStretch writes a ramp from 0 to 1, whatever minVal and maxVal are;
// - percent_low + percent_high equal to 100 is rejected;
// - Equalization_Planar8 and ARGB8888 return kvImageNoError without writing for a flag they do not know;
// - HistogramSpecification_ARGBFFFF returns kvImageNoError for the histogram arguments its siblings reject;
// - the float transforms ignore unknown flags, and ContrastStretch_ARGBFFFF ignores kvImageLeaveAlphaUnchanged;
// - ContrastStretch_ARGBFFFF multiplies by Arm's reciprocal estimate of the input range after two Newton steps.
//
// Inferred, not settled by the probe:
// - fused multiply-add in the float formulas when minVal is not 0 (the probed cases that tell them apart are few);
// - kvImageLeaveAlphaUnchanged in ContrastStretch_ARGB8888 (the probed alpha was mapped onto itself), and that
//   HistogramCalculation leaves the alpha histogram untouched;
// - a histogram_entries of 0 or minVal above maxVal for the float ContrastStretch alone (the probe combined them);
// - kvImageGetTempBufferSize with other faults, and a NULL argument with other faults.

#include <Accelerate/vImage.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#pragma STDC FP_CONTRACT OFF

typedef enum { EQUALIZE, SPECIFY, STRETCH, ENDS } Operation;

// How a cumulative count of the image, scaled to the desired histogram's total, picks between two of its levels:
// rounded to a whole count and then the nearer level, or compared with the midpoint of the two, rounded up or not.
typedef enum { ROUNDED, MIDPOINT, MIDPOINT_UP } Match;

// Arm's FRECPE estimate of 1 / d, as the Arm Architecture Reference Manual defines it with the default FPCR.
static float reciprocal_estimate(float d) {
    uint32_t bits;
    memcpy(&bits, &d, sizeof(bits));
    const uint32_t sign = bits & 0x80000000, magnitude = bits & 0x7fffffff;
    if (magnitude > 0x7f800000)
        return d + d;
    if (magnitude == 0x7f800000) {
        bits = sign;
    } else if (magnitude < 0x00200000) {
        // below 2^-128 the reciprocal overflows
        bits = sign | 0x7f800000;
    } else {
        int exponent = magnitude >> 23;
        uint32_t fraction = magnitude & 0x7fffff;
        if (!exponent) {
            if (!(fraction & 0x400000)) {
                exponent = -1;
                fraction <<= 1;
            }
            fraction = (fraction << 1) & 0x7fffff;
        }
        const uint32_t a = (256 + (fraction >> 15)) * 2 + 1;
        const uint32_t estimate = ((1u << 19) / a + 1) / 2;
        int result = 253 - exponent;
        fraction = (estimate & 0xff) << 15;
        if (result == 0) {
            fraction = 0x400000 | (fraction >> 1);
        } else if (result == -1) {
            fraction = 0x200000 | (fraction >> 2);
            result = 0;
        }
        bits = sign | ((uint32_t)result << 23) | fraction;
    }
    memcpy(&d, &bits, sizeof(d));
    return d;
}

// The estimate after two Newton steps (FRECPS: 2 - d * r, which is 2 for infinity times 0). d is not 0.
static float reciprocal(float d) {
    float r = reciprocal_estimate(d);
    for (int i = 0; i < 2; i++)
        r *= isinf(d) && r == 0 ? 2.0f : fmaf(-d, r, 2.0f);
    return r;
}

// Adds b to *rest modulo n, for both below n, and returns the carry.
static uint64_t add_below(uint64_t *rest, uint64_t b, uint64_t n) {
    const bool carry = *rest >= n - b;
    *rest = carry ? *rest - (n - b) : *rest + b;
    return carry;
}

// floor(c * d / n) and its remainder, for c <= n and n > 0, where the product may not fit in 64 bits.
static uint64_t scaled(uint64_t c, uint64_t d, uint64_t n, uint64_t *rest) {
    const uint64_t whole = d / n, part = d % n;
    uint64_t quotient = 0;
    *rest = 0;
    for (int bit = 63; bit >= 0; bit--) {
        quotient = 2 * quotient + add_below(rest, *rest, n);
        if ((c >> bit) & 1)
            quotient += whole + add_below(rest, part, n);
    }
    return quotient;
}

static size_t next_used(const vImagePixelCount *desired, size_t j, size_t n) {
    while (j < n && !desired[j])
        j++;
    return j;
}

// Whether to go on from the level whose cumulative count is `here` to the next one, at `there` (here < there), when
// the image's scaled count is q + rest / n.
static bool next_level(uint64_t here, uint64_t there, uint64_t q, uint64_t rest, uint64_t n, Match match) {
    if (match == ROUNDED) {
        const uint64_t wanted = q + (rest >= n - rest);
        return there <= wanted || (here <= wanted && there - wanted < wanted - here);
    }
    // here + there < 2 * q + k, without the sum
    const unsigned k = (rest ? rest <= n - rest ? 1 : 2 : 0) + (match == MIDPOINT_UP);
    if (there <= q)
        return true;
    return here <= q && (there - q < k || there - q - k < q - here);
}

// Histogram specification: for each cumulative count of the image, a level among those the desired histogram has
// pixels in. With an empty desired histogram every level is 0.
static void invert(const uint64_t *cumulative, uint64_t total, const vImagePixelCount *desired, size_t n, Match match,
                   uint32_t *level) {
    uint64_t sum = 0;
    for (size_t j = 0; j < n; j++)
        sum = sum + desired[j] < sum ? UINT64_MAX : sum + desired[j];
    if (!sum) {
        memset(level, 0, n * sizeof(*level));
        return;
    }
    size_t at = next_used(desired, 0, n), next = next_used(desired, at + 1, n);
    uint64_t here = desired[at];
    for (size_t i = 0; i < n; i++) {
        uint64_t rest;
        const uint64_t q = scaled(cumulative[i], sum, total, &rest);
        while (next < n) {
            const uint64_t there = here + desired[next] < here ? UINT64_MAX : here + desired[next];
            if (!next_level(here, there, q, rest, total, match))
                break;
            at = next;
            here = there;
            next = next_used(desired, at + 1, n);
        }
        level[i] = (uint32_t)at;
    }
}

// The levels an ends-in stretch maps to the two ends: the first with `low` pixels at or below it, and the first with
// fewer than `high` pixels above it (the last level if none has).
static void ends_in(const uint64_t *cumulative, size_t n, uint64_t low, uint64_t high, size_t *first, size_t *last) {
    size_t a = 0, b = 0;
    while (a < n - 1 && cumulative[a] < low)
        a++;
    while (b < n - 1 && cumulative[n - 1] - cumulative[b] >= high)
        b++;
    *first = a;
    *last = b;
}

static bool percent_valid(unsigned low, unsigned high) { return low < 100 && high < 100 - low; }

// ---- HistogramCalculation

// Planes (channels == 1) or interleaved bytes; histogram[c] receives 256 counts of channel c, from channel `from` on.
static void count_bytes(const vImage_Buffer *src, size_t width, size_t height, unsigned channels, unsigned from,
                        uint64_t histogram[][256]) {
    memset(histogram, 0, channels * sizeof(histogram[0]));
    for (size_t y = 0; y < height; y++) {
        const uint8_t *in = (const uint8_t *)src->data + y * src->rowBytes;
        for (size_t x = 0; x < width; x++)
            for (unsigned c = from; c < channels; c++)
                histogram[c][in[x * channels + c]]++;
    }
}

static vImage_Error calculate_bytes(const vImage_Buffer *src, vImagePixelCount *const *histogram, unsigned channels,
                                    vImage_Flags flags) {
    if (!src)
        return kvImageNullPointerArgument;
    for (unsigned c = 0; c < channels; c++)
        if (!histogram[c])
            return kvImageNullPointerArgument;
    if (flags & kvImageGetTempBufferSize)
        return kvImageNoError;
    if (!src->data && src->width && src->height)
        return kvImageNullPointerArgument;
    const unsigned from = channels == 4 && (flags & kvImageLeaveAlphaUnchanged) ? 1 : 0;
    uint64_t counts[4][256];
    count_bytes(src, src->width, src->height, channels, from, counts);
    for (unsigned c = from; c < channels; c++)
        for (unsigned i = 0; i < 256; i++)
            histogram[c][i] = (vImagePixelCount)counts[c][i];
    return kvImageNoError;
}

// The bin of a value: entries * (x - minVal) / (maxVal - minVal), limited to the histogram. NaN counts in bin 0.
static inline size_t bin_of(const uint8_t *p, float min, float scale, unsigned entries) {
    float x;
    memcpy(&x, p, sizeof(x));
    const float t = (x - min) * scale;
    if (!(t > 0))
        return 0;
    return t >= (float)(entries - 1) ? entries - 1 : (size_t)t;
}

static vImage_Error calculate_floats(const vImage_Buffer *src, vImagePixelCount *const *histogram, unsigned channels,
                                     unsigned entries, float min, float max, vImage_Flags flags) {
    if (!src)
        return kvImageNullPointerArgument;
    for (unsigned c = 0; c < channels; c++)
        if (!histogram[c])
            return kvImageNullPointerArgument;
    if (!entries || min > max)
        return kvImageInvalidParameter;
    if (flags & kvImageGetTempBufferSize) {
        const uint64_t size = (uint64_t)entries * channels * 8;
        return size > PTRDIFF_MAX ? kvImageMemoryAllocationError : (vImage_Error)size;
    }
    if (!src->data && src->width && src->height)
        return kvImageNullPointerArgument;
    const unsigned from = channels == 4 && (flags & kvImageLeaveAlphaUnchanged) ? 1 : 0;
    const float scale = (float)entries / (max - min);
    for (unsigned c = from; c < channels; c++)
        memset(histogram[c], 0, (size_t)entries * sizeof(vImagePixelCount));
    for (size_t y = 0; y < src->height; y++) {
        const uint8_t *in = (const uint8_t *)src->data + y * src->rowBytes;
        for (size_t x = 0; x < src->width; x++)
            for (unsigned c = from; c < channels; c++)
                histogram[c][bin_of(in + (x * channels + c) * 4, min, scale, entries)]++;
    }
    return kvImageNoError;
}

vImage_Error vImageHistogramCalculation_Planar8(const vImage_Buffer *src, vImagePixelCount *histogram,
                                                vImage_Flags flags) {
    return calculate_bytes(src, &histogram, 1, flags);
}

vImage_Error vImageHistogramCalculation_ARGB8888(const vImage_Buffer *src, vImagePixelCount *histogram[4],
                                                 vImage_Flags flags) {
    return histogram ? calculate_bytes(src, histogram, 4, flags) : kvImageNullPointerArgument;
}

vImage_Error vImageHistogramCalculation_PlanarF(const vImage_Buffer *src, vImagePixelCount *histogram,
                                                unsigned int histogram_entries, Pixel_F minVal, Pixel_F maxVal,
                                                vImage_Flags flags) {
    return calculate_floats(src, &histogram, 1, histogram_entries, minVal, maxVal, flags);
}

vImage_Error vImageHistogramCalculation_ARGBFFFF(const vImage_Buffer *src, vImagePixelCount *histogram[4],
                                                 unsigned int histogram_entries, Pixel_F minVal, Pixel_F maxVal,
                                                 vImage_Flags flags) {
    return histogram ? calculate_floats(src, histogram, 4, histogram_entries, minVal, maxVal, flags)
                     : kvImageNullPointerArgument;
}

// ---- 8-bit transforms

// (v - first) * 255 / (last - first) in double precision, truncated: 0 up to first and 255 from `full` on.
static void ramp(uint8_t table[256], size_t first, size_t last, size_t full) {
    for (size_t v = 0; v < 256; v++)
        table[v] = v >= full ? 255 : v <= first ? 0 : (uint8_t)((double)(v - first) * (255.0 / (double)(last - first)));
}

static void byte_table(Operation op, const uint64_t histogram[256], uint64_t pixels, const vImagePixelCount *desired,
                       unsigned low, unsigned high, uint8_t table[256]) {
    uint64_t cumulative[256], sum = 0;
    for (unsigned v = 0; v < 256; v++)
        cumulative[v] = sum += histogram[v];
    if (op == EQUALIZE) {
        for (unsigned v = 0; v < 256; v++)
            table[v] = (uint8_t)(uint64_t)((double)cumulative[v] * (255.0 / (double)pixels) + 0.5);
    } else if (op == SPECIFY) {
        uint32_t level[256];
        invert(cumulative, sum, desired, 256, ROUNDED, level);
        for (unsigned v = 0; v < 256; v++)
            table[v] = (uint8_t)level[v];
    } else if (op == ENDS) {
        size_t first, last;
        ends_in(cumulative, 256, (pixels * low + 99) / 100, (pixels * high + 99) / 100, &first, &last);
        ramp(table, first, last, last);
    } else {
        size_t first = 0, last = 255;
        while (first < 255 && !histogram[first])
            first++;
        while (last > 0 && !histogram[last])
            last--;
        if (first < last) {
            // the largest level is computed too, and truncates to 254 for some ranges
            ramp(table, first, last, last + 1);
        } else {
            // a single level stays
            for (unsigned v = 0; v < 256; v++)
                table[v] = (uint8_t)v;
        }
    }
}

// desired[c], low[c] and high[c] belong to channel c; each is used by one operation only. dest may be src.
static vImage_Error transform_bytes(const vImage_Buffer *src, const vImage_Buffer *dest, unsigned channels,
                                    Operation op, const vImagePixelCount *const *desired, const unsigned *low,
                                    const unsigned *high, vImage_Flags flags) {
    if (!src || !dest)
        return kvImageNullPointerArgument;
    for (unsigned c = 0; c < channels; c++)
        if (op == SPECIFY && !desired[c])
            return kvImageNullPointerArgument;
    if (dest->width > src->width || dest->height > src->height)
        return kvImageRoiLargerThanInputBuffer;
    if (!dest->width || !dest->height)
        return kvImageNoError;
    for (unsigned c = 0; op == ENDS && c < channels; c++)
        if (!percent_valid(low[c], high[c]))
            return kvImageInvalidParameter;
    if (!(flags & kvImageGetTempBufferSize) && (!src->data || !dest->data))
        return kvImageNullPointerArgument;
    const vImage_Flags allowed = kvImageDoNotTile | kvImageGetTempBufferSize
                                 | (channels == 4 ? kvImageLeaveAlphaUnchanged : 0);
    if (flags & ~allowed)
        return op == EQUALIZE ? kvImageNoError : kvImageUnknownFlagsBit;
    if (flags & kvImageGetTempBufferSize)
        return kvImageNoError;

    uint64_t histogram[4][256];
    count_bytes(src, src->width, src->height, channels, 0, histogram);
    uint8_t table[4][256];
    for (unsigned c = 0; c < channels; c++) {
        if (c == 0 && channels == 4 && (flags & kvImageLeaveAlphaUnchanged)) {
            for (unsigned v = 0; v < 256; v++)
                table[c][v] = (uint8_t)v;
            continue;
        }
        byte_table(op, histogram[c], (uint64_t)dest->width * dest->height, op == SPECIFY ? desired[c] : NULL,
                   op == ENDS ? low[c] : 0, op == ENDS ? high[c] : 0, table[c]);
    }
    for (size_t y = 0; y < dest->height; y++) {
        const uint8_t *in = (const uint8_t *)src->data + y * src->rowBytes;
        uint8_t *out = (uint8_t *)dest->data + y * dest->rowBytes;
        for (size_t x = 0; x < dest->width; x++)
            for (unsigned c = 0; c < channels; c++)
                out[x * channels + c] = table[c][in[x * channels + c]];
    }
    return kvImageNoError;
}

vImage_Error vImageEqualization_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags) {
    return transform_bytes(src, dest, 1, EQUALIZE, NULL, NULL, NULL, flags);
}

vImage_Error vImageEqualization_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags) {
    return transform_bytes(src, dest, 4, EQUALIZE, NULL, NULL, NULL, flags);
}

vImage_Error vImageHistogramSpecification_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                  const vImagePixelCount *desired_histogram, vImage_Flags flags) {
    return transform_bytes(src, dest, 1, SPECIFY, &desired_histogram, NULL, NULL, flags);
}

vImage_Error vImageHistogramSpecification_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                   const vImagePixelCount *desired_histogram[4],
                                                   vImage_Flags flags) {
    if (!desired_histogram)
        return kvImageNullPointerArgument;
    return transform_bytes(src, dest, 4, SPECIFY, desired_histogram, NULL, NULL, flags);
}

vImage_Error vImageContrastStretch_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags) {
    return transform_bytes(src, dest, 1, STRETCH, NULL, NULL, NULL, flags);
}

vImage_Error vImageContrastStretch_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest, vImage_Flags flags) {
    return transform_bytes(src, dest, 4, STRETCH, NULL, NULL, NULL, flags);
}

vImage_Error vImageEndsInContrastStretch_Planar8(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                 unsigned int percent_low, unsigned int percent_high,
                                                 vImage_Flags flags) {
    return transform_bytes(src, dest, 1, ENDS, NULL, &percent_low, &percent_high, flags);
}

vImage_Error vImageEndsInContrastStretch_ARGB8888(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                  const unsigned int percent_low[4],
                                                  const unsigned int percent_high[4], vImage_Flags flags) {
    if (!percent_low || !percent_high)
        return kvImageNullPointerArgument;
    return transform_bytes(src, dest, 4, ENDS, NULL, percent_low, percent_high, flags);
}

// ---- float transforms

// pixels * percent / 100, rounded half to even.
static uint64_t percent_of(uint64_t pixels, unsigned percent) {
    const uint64_t product = pixels * percent, whole = product / 100, rest = product % 100;
    return whole + (rest > 50 || (rest == 50 && whole % 2));
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM65). Tests of this file: tests/src/vimage_histogram.c.
// The float ends-in table: 0 below `first`, 1 above `last`, and between them a ramp computed as Apple's is, in groups
// of four from a base that grows by four steps, then by a running sum. It may end a little below or above 1.
static void ends_table(float *table, size_t n, size_t first, size_t last) {
    for (size_t i = 0; i < n; i++)
        table[i] = i >= last ? 1.0f : 0.0f;
    if (last <= first)
        return;
    const float step = 1.0f / (float)(last - first);
    float base = 0;
    size_t i = first;
    for (; last + 1 - i >= 4; i += 4) {
        for (int k = 0; k < 4; k++)
            table[i + k] = fmaf((float)k, step, base);
        base += 4 * step;
    }
    for (; i <= last; i++) {
        table[i] = base;
        base += step;
    }
}

// QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
// black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
// only (guest probe G-XM65). Tests of this file: tests/src/vimage_histogram.c.
// The checks all of them share, in Apple's order. *work is set when there are pixels to write; otherwise the result is
// the error or, for a size query, temp_size.
static vImage_Error check_floats(const vImage_Buffer *src, const vImage_Buffer *dest, bool parameters_valid,
                                 uint64_t temp_size, vImage_Flags flags, bool *work) {
    *work = false;
    if (!src || !dest)
        return kvImageNullPointerArgument;
    if (dest->width > src->width || dest->height > src->height)
        return kvImageRoiLargerThanInputBuffer;
    if (!dest->width || !dest->height)
        return kvImageNoError;
    if (!parameters_valid)
        return kvImageInvalidParameter;
    if (flags & kvImageGetTempBufferSize)
        return temp_size > PTRDIFF_MAX ? kvImageMemoryAllocationError : (vImage_Error)temp_size;
    if (!src->data || !dest->data)
        return kvImageNullPointerArgument;
    *work = true;
    return kvImageNoError;
}

// Equalization, specification and ends-in stretch: a table with one output value per bin of each channel.
static vImage_Error transform_floats(const vImage_Buffer *src, const vImage_Buffer *dest, void *temp,
                                     unsigned channels, Operation op, const vImagePixelCount *const *desired,
                                     const unsigned *low, const unsigned *high, unsigned entries, float min, float max,
                                     vImage_Flags flags) {
    bool valid = entries && !(min > max);
    for (unsigned c = 0; c < channels; c++) {
        if (op == SPECIFY && !desired[c])
            return kvImageNullPointerArgument;
        if (op == ENDS && !percent_valid(low[c], high[c]))
            valid = false;
    }
    // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
    // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
    // only (guest probe G-XM65). Tests of this file: tests/src/vimage_histogram.c.
    // Apple's sizes: at least the 8 bytes a bin of counts and 4 bytes a bin and channel of table used here
    const uint64_t need = (uint64_t)entries * channels * (op == SPECIFY ? 20 : 12);
    bool work;
    const vImage_Error error = check_floats(src, dest, valid, need, flags, &work);
    if (!work)
        return error;
    if (need > SIZE_MAX)
        return kvImageMemoryAllocationError;

    void *own = NULL;
    if (!temp || (uintptr_t)temp % sizeof(uint64_t)) {
        temp = own = malloc((size_t)need);
        if (!own)
            return kvImageMemoryAllocationError;
    }
    uint64_t *cumulative = temp;
    float *tables = (float *)(cumulative + entries);
    uint32_t *level = NULL;
    if (op == SPECIFY) {
        level = malloc((size_t)entries * sizeof(*level));
        if (!level) {
            free(own);
            return kvImageMemoryAllocationError;
        }
    }

    const uint64_t total = (uint64_t)dest->width * dest->height;
    // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
    // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
    // only (guest probe G-XM65). Tests of this file: tests/src/vimage_histogram.c.
    // the ends-in percentages count the source's pixels, but percent_low of the four channel function the
    // destination's (a single probed line tells that one apart)
    const uint64_t pixels = (uint64_t)src->width * src->height, low_pixels = channels == 4 ? total : pixels;
    const float scale = (float)entries / (max - min), span = max - min;
    const unsigned from = channels == 4 && (flags & kvImageLeaveAlphaUnchanged) ? 1 : 0;
    for (unsigned c = from; c < channels; c++) {
        float *table = tables + (size_t)c * entries;
        memset(cumulative, 0, (size_t)entries * sizeof(*cumulative));
        for (size_t y = 0; y < src->height; y++) {
            const uint8_t *in = (const uint8_t *)src->data + y * src->rowBytes;
            for (size_t x = 0; x < src->width; x++)
                cumulative[bin_of(in + (x * channels + c) * 4, min, scale, entries)]++;
        }
        for (size_t i = 1; i < entries; i++)
            cumulative[i] += cumulative[i - 1];

        if (op == EQUALIZE) {
            const float step = span / (float)total;
            for (size_t i = 0; i < entries; i++)
                table[i] = fmaf((float)cumulative[i], step, min);
        } else if (op == SPECIFY) {
            invert(cumulative, cumulative[entries - 1], desired[c], entries,
                   channels == 4 ? MIDPOINT_UP : MIDPOINT, level);
            for (size_t i = 0; i < entries; i++)
                table[i] = entries > 1 ? fmaf((float)level[i] / (float)(entries - 1), span, min) : min;
        } else {
            size_t first, last;
            ends_in(cumulative, entries, percent_of(low_pixels, low[c]), percent_of(pixels, high[c]), &first, &last);
            ends_table(table, entries, first, last);
        }
    }

    for (size_t y = 0; y < dest->height; y++) {
        const uint8_t *in = (const uint8_t *)src->data + y * src->rowBytes;
        uint8_t *out = (uint8_t *)dest->data + y * dest->rowBytes;
        for (size_t x = 0; x < dest->width; x++)
            for (unsigned c = 0; c < channels; c++) {
                const size_t at = (x * channels + c) * 4;
                if (c < from) {
                    memmove(out + at, in + at, 4);
                } else {
                    const size_t i = bin_of(in + at, min, scale, entries);
                    memcpy(out + at, &tables[(size_t)c * entries + i], 4);
                }
            }
    }
    free(level);
    free(own);
    return kvImageNoError;
}

// Each channel's own smallest and largest value go to minVal and maxVal; the histogram size plays no part.
static vImage_Error stretch_floats(const vImage_Buffer *src, const vImage_Buffer *dest, unsigned channels,
                                   unsigned entries, float min, float max, vImage_Flags flags) {
    bool work;
    const vImage_Error error = check_floats(src, dest, entries && !(min > max), 0, flags, &work);
    if (!work)
        return error;

    float smallest[4], largest[4], step[4] = { 0 };
    bool nan[4] = { false };
    for (unsigned c = 0; c < channels; c++) {
        smallest[c] = INFINITY;
        largest[c] = -INFINITY;
    }
    for (size_t y = 0; y < dest->height; y++) {
        const uint8_t *in = (const uint8_t *)src->data + y * src->rowBytes;
        for (size_t x = 0; x < dest->width; x++)
            for (unsigned c = 0; c < channels; c++) {
                float v;
                memcpy(&v, in + (x * channels + c) * 4, sizeof(v));
                if (v != v)
                    nan[c] = true;
                if (v < smallest[c])
                    smallest[c] = v;
                if (v > largest[c])
                    largest[c] = v;
            }
    }
    for (unsigned c = 0; c < channels; c++) {
        const float range = largest[c] - smallest[c];
        if (!nan[c] && range != 0)
            step[c] = channels == 1 ? (max - min) / range : (max - min) * reciprocal(range);
    }

    for (size_t y = 0; y < dest->height; y++) {
        const uint8_t *in = (const uint8_t *)src->data + y * src->rowBytes;
        uint8_t *out = (uint8_t *)dest->data + y * dest->rowBytes;
        for (size_t x = 0; x < dest->width; x++)
            for (unsigned c = 0; c < channels; c++) {
                float v;
                memcpy(&v, in + (x * channels + c) * 4, sizeof(v));
                if (nan[c])
                    v = NAN;
                else if (largest[c] != smallest[c]) {
                    v = fmaf(v - smallest[c], step[c], min);
                    if (v != v)
                        v = NAN;
                }
                memcpy(out + (x * channels + c) * 4, &v, sizeof(v));
            }
    }
    return kvImageNoError;
}

vImage_Error vImageEqualization_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer,
                                        unsigned int histogram_entries, Pixel_F minVal, Pixel_F maxVal,
                                        vImage_Flags flags) {
    return transform_floats(src, dest, tempBuffer, 1, EQUALIZE, NULL, NULL, NULL, histogram_entries, minVal, maxVal,
                            flags);
}

vImage_Error vImageEqualization_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer,
                                         unsigned int histogram_entries, Pixel_F minVal, Pixel_F maxVal,
                                         vImage_Flags flags) {
    return transform_floats(src, dest, tempBuffer, 4, EQUALIZE, NULL, NULL, NULL, histogram_entries, minVal, maxVal,
                            flags);
}

vImage_Error vImageHistogramSpecification_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                  void *tempBuffer, const vImagePixelCount *desired_histogram,
                                                  unsigned int histogram_entries, Pixel_F minVal, Pixel_F maxVal,
                                                  vImage_Flags flags) {
    return transform_floats(src, dest, tempBuffer, 1, SPECIFY, &desired_histogram, NULL, NULL, histogram_entries,
                            minVal, maxVal, flags);
}

vImage_Error vImageHistogramSpecification_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                   void *tempBuffer, const vImagePixelCount *desired_histogram[4],
                                                   unsigned int histogram_entries, Pixel_F minVal, Pixel_F maxVal,
                                                   vImage_Flags flags) {
    if (!desired_histogram)
        return kvImageNullPointerArgument;
    // QUIRK: macOS behaviour that the public vImage headers do not give, described in the comment below. Evidence:
    // black-box observation (tier 2) of Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64
    // only (guest probe G-XM65). Tests of this file: tests/src/vimage_histogram.c.
    // unlike its siblings, Apple's does nothing and reports no error for these, before it looks at the buffers
    if (!histogram_entries || minVal > maxVal)
        return kvImageNoError;
    return transform_floats(src, dest, tempBuffer, 4, SPECIFY, desired_histogram, NULL, NULL, histogram_entries,
                            minVal, maxVal, flags);
}

vImage_Error vImageContrastStretch_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer,
                                           unsigned int histogram_entries, Pixel_F minVal, Pixel_F maxVal,
                                           vImage_Flags flags) {
    (void)tempBuffer;
    return stretch_floats(src, dest, 1, histogram_entries, minVal, maxVal, flags);
}

vImage_Error vImageContrastStretch_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest, void *tempBuffer,
                                            unsigned int histogram_entries, Pixel_F minVal, Pixel_F maxVal,
                                            vImage_Flags flags) {
    (void)tempBuffer;
    return stretch_floats(src, dest, 4, histogram_entries, minVal, maxVal, flags);
}

vImage_Error vImageEndsInContrastStretch_PlanarF(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                 void *tempBuffer, unsigned int percent_low,
                                                 unsigned int percent_high, unsigned int histogram_entries,
                                                 Pixel_F minVal, Pixel_F maxVal, vImage_Flags flags) {
    return transform_floats(src, dest, tempBuffer, 1, ENDS, NULL, &percent_low, &percent_high, histogram_entries,
                            minVal, maxVal, flags);
}

vImage_Error vImageEndsInContrastStretch_ARGBFFFF(const vImage_Buffer *src, const vImage_Buffer *dest,
                                                  void *tempBuffer, const unsigned int percent_low[4],
                                                  const unsigned int percent_high[4], unsigned int histogram_entries,
                                                  Pixel_F minVal, Pixel_F maxVal, vImage_Flags flags) {
    if (!percent_low || !percent_high)
        return kvImageNullPointerArgument;
    return transform_floats(src, dest, tempBuffer, 4, ENDS, NULL, percent_low, percent_high, histogram_entries,
                            minVal, maxVal, flags);
}
