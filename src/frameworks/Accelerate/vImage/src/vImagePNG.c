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


// The filters of the PNG standard, section "Filter Algorithms" (www.w3.org/TR/PNG-Filters.html), undone in place on
// every scanline of a range. They work on bytes: the byte to the left is that of the same channel in the pixel
// before, or the byte before for pixels smaller than a byte. What lies outside the buffer counts as 0.
// QUIRK: macOS behaviour that the public documentation does not give. Evidence: black-box observation (tier 2) of
// Apple's vImage, loaded from the macOS shared cache in a Darling guest, arm64 only (guest probe G-XM79).
// Pixels of whole bytes give macOS's image, and flags are ignored.
// Not copied: macOS rounds other pixels (1, 2, 4 and 12 bits were tried) up to whole bytes and so writes past the
// scanline, and it returns no error for what is refused below with the parameters and the range.

#include <Accelerate/vImage.h>
#include <stdlib.h>

static uint8_t paeth(int left, int above, int corner) {
    int estimate = left + above - corner;
    int toLeft = abs(estimate - left), toAbove = abs(estimate - above), toCorner = abs(estimate - corner);
    return toLeft <= toAbove && toLeft <= toCorner ? left : toAbove <= toCorner ? above : corner;
}

vImage_Error vImagePNGDecompressionFilter(const vImage_Buffer *buffer, vImagePixelCount startScanline,
        vImagePixelCount scanlineCount, uint32_t bitsPerPixel, uint32_t filterMethodNumber, uint32_t filterType,
        vImage_Flags flags) {
    (void)flags;
    if (!buffer || !buffer->data)
        return kvImageNullPointerArgument;
    if (filterMethodNumber != 0 || filterType > kvImage_PNG_FILTER_VALUE_PAETH || !bitsPerPixel)
        return kvImageInvalidParameter;
    if (startScanline > buffer->height || scanlineCount > buffer->height - startScanline)
        return kvImageRoiLargerThanInputBuffer;
    if (buffer->width > (SIZE_MAX - 7) / bitsPerPixel)
        return kvImageInvalidParameter;

    const size_t length = (buffer->width * bitsPerPixel + 7) / 8, step = ((size_t)bitsPerPixel + 7) / 8;
    if (buffer->rowBytes < length)
        return kvImageInvalidRowBytes;
    for (size_t y = startScanline; y < startScanline + scanlineCount; ++y) {
        uint8_t *line = (uint8_t *)buffer->data + y * buffer->rowBytes;
        const uint8_t *previous = y ? line - buffer->rowBytes : NULL;
        for (size_t i = 0; i < length; ++i) {
            int left = i >= step ? line[i - step] : 0, above = previous ? previous[i] : 0;
            int corner = previous && i >= step ? previous[i - step] : 0;
            switch (filterType) {
                case kvImage_PNG_FILTER_VALUE_SUB: line[i] += left; break;
                case kvImage_PNG_FILTER_VALUE_UP: line[i] += above; break;
                case kvImage_PNG_FILTER_VALUE_AVG: line[i] += (left + above) / 2; break;
                case kvImage_PNG_FILTER_VALUE_PAETH: line[i] += paeth(left, above, corner); break;
            }
        }
    }
    return kvImageNoError;
}
