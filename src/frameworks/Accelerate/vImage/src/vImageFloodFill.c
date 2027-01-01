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

// vImageFloodFill of the SDK's vImage Transform.h: fills the whole connected component, as the header says.
// Apple's (black-box, macOS 26.7.3 x86_64) leaves parts of some components unfilled: on random images, with
// 4-connectivity for every pixel size and with 8-connectivity for Planar16U. That is not reproduced.
//
// QUIRK: the caller's temp buffer is not used, and kvImageGetTempBufferSize fills like any other accepted flag. The
// header only lists kvImageDoNotTile. Evidence: black-box, tier 2, macOS 26.7.3 x86_64 and arm64.
// Test: tests/src/vimage_lookup_tables.c (testFlood).

#include <Accelerate/vImage.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct { vImagePixelCount x, y; } Seed;

typedef struct {
    Seed *points;
    size_t count, capacity;
} Stack;

static bool push(Stack *stack, vImagePixelCount x, vImagePixelCount y) {
    if (stack->count == stack->capacity) {
        const size_t capacity = stack->capacity ? 2 * stack->capacity : 256;
        Seed *points = realloc(stack->points, capacity * sizeof(*points));
        if (!points)
            return false;
        stack->points = points;
        stack->capacity = capacity;
    }
    stack->points[stack->count++] = (Seed){ x, y };
    return true;
}

// Fills the area of the seed's colour, one horizontal run at a time. `value` is one pixel of `size` bytes.
// QUIRK: kvImageGetTempBufferSize and kvImagePrintDiagnosticsToConsole are accepted beside kvImageDoNotTile; the
// order is NULL image, data or value, then connectivity, then flags; a seed outside the image is no error. Not
// documented. Evidence: black-box, tier 2, macOS 26.7.3 x86_64 and arm64.
// Test: tests/src/vimage_lookup_tables.c (testFlood).
static vImage_Error flood(const vImage_Buffer *image, vImagePixelCount seedX, vImagePixelCount seedY, const void *value,
                          size_t size, int connectivity, vImage_Flags flags) {
    if (!image || !image->data || !value)
        return kvImageNullPointerArgument;
    if (connectivity != 4 && connectivity != 8)
        return kvImageInvalidParameter;
    if (flags & ~(vImage_Flags)(kvImageDoNotTile | kvImageGetTempBufferSize | kvImagePrintDiagnosticsToConsole))
        return kvImageUnknownFlagsBit;
    if (seedX >= image->width || seedY >= image->height)
        return kvImageNoError;

#define PIXEL(x, y) ((uint8_t *)image->data + (y) * image->rowBytes + (x) * size)
    uint8_t old[8];
    memcpy(old, PIXEL(seedX, seedY), size);
    if (!memcmp(old, value, size))
        return kvImageNoError;

    Stack stack = { 0 };
    bool ok = push(&stack, seedX, seedY);
    while (ok && stack.count) {
        const Seed p = stack.points[--stack.count];
        if (memcmp(PIXEL(p.x, p.y), old, size))
            continue;
        vImagePixelCount left = p.x, right = p.x + 1;
        while (left && !memcmp(PIXEL(left - 1, p.y), old, size))
            left--;
        while (right < image->width && !memcmp(PIXEL(right, p.y), old, size))
            right++;
        for (vImagePixelCount x = left; x < right; x++)
            memcpy(PIXEL(x, p.y), value, size);

        // one seed for every run of the old colour that touches this one in the rows above and below
        if (connectivity == 8) {
            left -= left > 0;
            right += right < image->width;
        }
        for (int dy = -1; dy <= 1; dy += 2) {
            if (dy < 0 ? !p.y : p.y + 1 == image->height)
                continue;
            bool inRun = false;
            for (vImagePixelCount x = left; ok && x < right; x++) {
                const bool match = !memcmp(PIXEL(x, p.y + dy), old, size);
                if (match && !inRun)
                    ok = push(&stack, x, p.y + dy);
                inRun = match;
            }
        }
    }
#undef PIXEL
    free(stack.points);
    return ok ? kvImageNoError : kvImageMemoryAllocationError;
}

vImage_Error vImageFloodFill_Planar8(const vImage_Buffer *srcDest, void *tempBuffer, vImagePixelCount seedX,
                                     vImagePixelCount seedY, Pixel_8 newValue, int connectivity, vImage_Flags flags) {
    return flood(srcDest, seedX, seedY, &newValue, 1, connectivity, flags);
}

vImage_Error vImageFloodFill_Planar16U(const vImage_Buffer *srcDest, void *tempBuffer, vImagePixelCount seedX,
                                       vImagePixelCount seedY, Pixel_16U newValue, int connectivity, vImage_Flags flags) {
    return flood(srcDest, seedX, seedY, &newValue, 2, connectivity, flags);
}

vImage_Error vImageFloodFill_ARGB8888(const vImage_Buffer *srcDest, void *tempBuffer, vImagePixelCount seedX,
                                      vImagePixelCount seedY, Pixel_8888 newValue, int connectivity, vImage_Flags flags) {
    return flood(srcDest, seedX, seedY, newValue, 4, connectivity, flags);
}

vImage_Error vImageFloodFill_ARGB16U(const vImage_Buffer *srcDest, void *tempBuffer, vImagePixelCount seedX,
                                     vImagePixelCount seedY, Pixel_ARGB_16U newValue, int connectivity, vImage_Flags flags) {
    return flood(srcDest, seedX, seedY, newValue, 8, connectivity, flags);
}
