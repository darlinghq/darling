/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#import "CIPlanarBuffer.h"
#include <stdlib.h>

#ifndef __ppc__

#include "CVPixelBufferGuard.h"

typedef struct {
    float kr, kb;               // the shares of red and blue in luma
    float black, luma, chroma;  // luma of black, and the ranges of luma and chroma, out of 255
} CIMatrix;

static CIMatrix matrixOf(CVPixelBufferRef buffer)
{
    BOOL full = CVPixelBufferGetPixelFormatType(buffer) == kCVPixelFormatType_420YpCbCr8BiPlanarFullRange;
    CIMatrix bt601 = {0.299, 0.114, 0, 255, 255}, bt709 = {0.2126, 0.0722, 0, 255, 255};
    CIMatrix smpte240 = {0.212, 0.087, 0, 255, 255}, bt2020 = {0.2627, 0.0593, 0, 255, 255};
    CFTypeRef name = CVBufferGetAttachment(buffer, kCVImageBufferYCbCrMatrixKey, NULL);
    // QUIRK: without a known matrix, full range is read and written as BT.601 and video range as BT.709. Not
    // documented. Evidence: black-box observation on macOS 26.7.3 (tier 2). Tests: coreimage_planar_buffer and
    // coreimage_render_planar ("no matrix").
    CIMatrix m = full ? bt601 : bt709;
    if (name != NULL) {
        if (CFEqual(name, kCVImageBufferYCbCrMatrix_ITU_R_601_4)) {
            m = bt601;
        } else if (CFEqual(name, kCVImageBufferYCbCrMatrix_ITU_R_709_2)) {
            m = bt709;
        } else if (CFEqual(name, kCVImageBufferYCbCrMatrix_SMPTE_240M_1995)) {
            m = smpte240;
        } else if (CFEqual(name, kCVImageBufferYCbCrMatrix_ITU_R_2020)) {
            m = bt2020;
        }
    }
    if (!full) {
        m.black = 16;
        m.luma = 219;
        m.chroma = 224;
    }
    return m;
}

static inline uint8_t byte(float v)
{
    return v <= 0 ? 0 : v >= 255 ? 255 : (uint8_t) (v + 0.5f);
}

bool CIPlanarBufferIsSupported(CVPixelBufferRef buffer)
{
    OSType format = CVPixelBufferGetPixelFormatType(buffer);
    return format == kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange || format == kCVPixelFormatType_420YpCbCr8BiPlanarFullRange;
}

/* The two planes of a locked buffer, when they hold the pixels of the whole buffer: one of a buffer around the caller's
   memory may be missing, have no address or have a stride below a row. */
static bool planesOf(CVPixelBufferRef buffer, uint8_t **luma, size_t *lumaStride, uint8_t **chroma, size_t *chromaStride)
{
    size_t width = CVPixelBufferGetWidth(buffer), height = CVPixelBufferGetHeight(buffer);
    return CVPixelBufferGuardPlane(buffer, 0, 1, width, height, luma, lumaStride) &&
        CVPixelBufferGuardPlane(buffer, 1, 2, (width + 1) / 2, (height + 1) / 2, chroma, chromaStride);
}

uint8_t *CIPlanarBufferCopyRGBA(CVPixelBufferRef buffer)
{
    size_t width = CVPixelBufferGetWidth(buffer), height = CVPixelBufferGetHeight(buffer);
    size_t chromaWidth = (width + 1) / 2, chromaHeight = (height + 1) / 2;
    CVPixelBufferLockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
    uint8_t *luma, *chroma;
    size_t lumaStride, chromaStride;
    // The planes are checked before anything is allocated: a buffer around the caller's memory can claim any size.
    if (width == 0 || height == 0 || width > SIZE_MAX / 4 / height ||
        !planesOf(buffer, &luma, &lumaStride, &chroma, &chromaStride)) {
        CVPixelBufferUnlockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
        return NULL;
    }
    uint8_t *rgba = malloc(width * height * 4);
    // A line of Cb and one of Cr, with one more sample at each end.
    float *cb = malloc((chromaWidth + 2) * 2 * sizeof(float)), *cr = cb + chromaWidth + 2;
    if (rgba == NULL || cb == NULL) {
        CVPixelBufferUnlockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
        free(rgba);
        free(cb);
        return NULL;
    }
    CIMatrix m = matrixOf(buffer);
    float scale = 255 / m.luma, crToR = 2 * (1 - m.kr) * 255 / m.chroma, cbToB = 2 * (1 - m.kb) * 255 / m.chroma;
    float crToG = crToR * m.kr / (1 - m.kr - m.kb), cbToG = cbToB * m.kb / (1 - m.kr - m.kb);
    for (size_t row = 0; row < height; row++) {
        // A chroma sample is in the middle of its four pixels: the nearest line has three quarters of the weight.
        size_t near = row / 2, other = row & 1 ? (near + 1 < chromaHeight ? near + 1 : near) : (near > 0 ? near - 1 : 0);
        const uint8_t *a = chroma + near * chromaStride, *b = chroma + other * chromaStride, *y = luma + row * lumaStride;
        for (size_t i = 0; i < chromaWidth; i++) {
            cb[i + 1] = (3 * a[2 * i] + b[2 * i]) * 0.0625f - 32;
            cr[i + 1] = (3 * a[2 * i + 1] + b[2 * i + 1]) * 0.0625f - 32;
        }
        cb[0] = cb[1];
        cr[0] = cr[1];
        cb[chromaWidth + 1] = cb[chromaWidth];
        cr[chromaWidth + 1] = cr[chromaWidth];
        uint8_t *out = rgba + row * width * 4;
        for (size_t i = 0; i < width; i++, out += 4) {
            size_t c = i / 2 + 1, d = i & 1 ? c + 1 : c - 1;
            float l = (y[i] - m.black) * scale, u = 3 * cb[c] + cb[d], v = 3 * cr[c] + cr[d];
            out[0] = byte(l + crToR * v);
            out[1] = byte(l - cbToG * u - crToG * v);
            out[2] = byte(l + cbToB * u);
            out[3] = 255;
        }
    }
    CVPixelBufferUnlockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
    free(cb);
    return rgba;
}

void CIPlanarBufferWriteRGBA(CVPixelBufferRef buffer, const uint8_t *rgba, size_t x, size_t y, size_t width, size_t height)
{
    CIMatrix m = matrixOf(buffer);
    float kg = 1 - m.kr - m.kb, scale = m.luma / 255;
    float r = m.kr * scale, g = kg * scale, b = m.kb * scale;
    float toCb = m.chroma / 255 / 2 / (1 - m.kb), toCr = m.chroma / 255 / 2 / (1 - m.kr);
    CVPixelBufferLockBaseAddress(buffer, 0);
    uint8_t *luma, *chroma;
    size_t lumaStride, chromaStride;
    if (!planesOf(buffer, &luma, &lumaStride, &chroma, &chromaStride)) {
        CVPixelBufferUnlockBaseAddress(buffer, 0);
        return;
    }
    for (size_t row = 0; row < height; row++) {
        const uint8_t *p = rgba + row * width * 4;
        uint8_t *out = luma + (y + row) * lumaStride + x;
        for (size_t i = 0; i < width; i++) {
            out[i] = byte(m.black + r * p[4 * i] + g * p[4 * i + 1] + b * p[4 * i + 2]);
        }
    }
    // A chroma sample is the mean of its four pixels, or of those that are written.
    for (size_t line = y / 2; line < (y + height + 1) / 2; line++) {
        size_t top = line * 2 < y ? y : line * 2, bottom = line * 2 + 2 > y + height ? y + height : line * 2 + 2;
        const uint8_t *p = rgba + (top - y) * width * 4, *q = rgba + (bottom - 1 - y) * width * 4;
        uint8_t *out = chroma + line * chromaStride;
        for (size_t c = x / 2; c < (x + width + 1) / 2; c++) {
            size_t left = (c * 2 < x ? 0 : c * 2 - x) * 4, right = (c * 2 + 1 >= x + width ? width - 1 : c * 2 + 1 - x) * 4;
            float red = (p[left] + p[right] + q[left] + q[right]) * 0.25f;
            float green = (p[left + 1] + p[right + 1] + q[left + 1] + q[right + 1]) * 0.25f;
            float blue = (p[left + 2] + p[right + 2] + q[left + 2] + q[right + 2]) * 0.25f;
            float l = m.kr * red + kg * green + m.kb * blue;
            out[2 * c] = byte(128 + (blue - l) * toCb);
            out[2 * c + 1] = byte(128 + (red - l) * toCr);
        }
    }
    CVPixelBufferUnlockBaseAddress(buffer, 0);
}

#endif
