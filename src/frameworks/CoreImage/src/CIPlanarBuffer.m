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
    // QUIRK: without a known matrix, full range is read as BT.601 and video range as BT.709. Not
    // documented. Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: coreimage_planar_buffer ("no matrix").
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

uint8_t *CIPlanarBufferCopyRGBA(CVPixelBufferRef buffer)
{
    size_t width = CVPixelBufferGetWidth(buffer), height = CVPixelBufferGetHeight(buffer);
    size_t chromaWidth = (width + 1) / 2, chromaHeight = (height + 1) / 2;
    uint8_t *rgba = malloc(width * height * 4);
    // A line of Cb and one of Cr, with one more sample at each end.
    float *cb = malloc((chromaWidth + 2) * 2 * sizeof(float)), *cr = cb + chromaWidth + 2;
    if (rgba == NULL || cb == NULL) {
        free(rgba);
        free(cb);
        return NULL;
    }
    CIMatrix m = matrixOf(buffer);
    float scale = 255 / m.luma, crToR = 2 * (1 - m.kr) * 255 / m.chroma, cbToB = 2 * (1 - m.kb) * 255 / m.chroma;
    float crToG = crToR * m.kr / (1 - m.kr - m.kb), cbToG = cbToB * m.kb / (1 - m.kr - m.kb);
    CVPixelBufferLockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
    const uint8_t *luma = CVPixelBufferGetBaseAddressOfPlane(buffer, 0), *chroma = CVPixelBufferGetBaseAddressOfPlane(buffer, 1);
    size_t lumaStride = CVPixelBufferGetBytesPerRowOfPlane(buffer, 0), chromaStride = CVPixelBufferGetBytesPerRowOfPlane(buffer, 1);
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

#endif
