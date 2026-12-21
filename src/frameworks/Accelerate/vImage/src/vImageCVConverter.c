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

/* Keep runtime NULL argument checks intact under -O2. */
#define VIMAGE_NON_NULL(...)
#include <Accelerate/vImage.h>
#include "vImageCVImageFormatInternal.h"
#include "vImageConverterInternal.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define VI_HOST_ORDER_32 VIOrder32Big
#else
#define VI_HOST_ORDER_32 VIOrder32Little
#endif

struct VICVPlan {
    bool cgToCv;
    const VICVFormatDesc *desc;
    vImageBufferTypeCode cgOrder[2];
    VIColorPlan *colorPlan;
    VIFormat cgVI;
    vImage_ARGBToYpCbCrMatrix matrix;
    double invMatrix[9];
    vImageChannelDescription chDesc[4];
    bool alphaIsOne;
    double bg[3];
};

static VISpace classifyCVColorSpace(CGColorSpaceRef cs) {
    VISpace s = VIClassifyColorSpace(cs);
    if (s != VISpaceInvalid || !cs)
        return s;
    CFStringRef name = CGColorSpaceCopyName(cs);
    if (name && CFEqual(name, kCGColorSpaceITUR_709))
        s = VISpaceSRGB;
    if (name)
        CFRelease(name);
    return s;
}

static bool computeInvMatrix(const vImage_ARGBToYpCbCrMatrix *m, double inv[9]) {
    double a[9] = { m->R_Yp, m->G_Yp, m->B_Yp, m->R_Cb, m->G_Cb, m->B_Cb_R_Cr, m->B_Cb_R_Cr, m->G_Cr, m->B_Cr };
    double c00 = a[4] * a[8] - a[5] * a[7], c01 = a[5] * a[6] - a[3] * a[8], c02 = a[3] * a[7] - a[4] * a[6];
    double det = a[0] * c00 + a[1] * c01 + a[2] * c02;
    if (!isfinite(det) || fabs(det) <= 1e-7)
        return false;
    double s = 1.0 / det;
    inv[0] = c00 * s; inv[1] = (a[2] * a[7] - a[1] * a[8]) * s; inv[2] = (a[1] * a[5] - a[2] * a[4]) * s;
    inv[3] = c01 * s; inv[4] = (a[0] * a[8] - a[2] * a[6]) * s; inv[5] = (a[2] * a[3] - a[0] * a[5]) * s;
    inv[6] = c02 * s; inv[7] = (a[1] * a[6] - a[0] * a[7]) * s; inv[8] = (a[0] * a[4] - a[1] * a[3]) * s;
    return true;
}

static inline double clampRange(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }

static inline uint16_t encodeChClamped(const vImageChannelDescription *d, double v, bool chroma, double maxVal) {
    double raw = (double)d->zero + (chroma ? 2.0 : 1.0) * v * ((double)d->full - (double)d->zero);
    double c = clampRange(raw, (double)d->min, (double)d->max);
    if (isnan(c) || c <= 0.0)
        return 0;
    if (c >= maxVal)
        return (uint16_t)maxVal;
    return (uint16_t)floor(clampRange(c, 0.0, maxVal) + 0.5);
}

static inline uint8_t encodeChU8(const vImageChannelDescription *d, double v, bool chroma) {
    return (uint8_t)encodeChClamped(d, v, chroma, 255.0);
}

static inline uint16_t encodeChU16(const vImageChannelDescription *d, double v, bool chroma) {
    return encodeChClamped(d, v, chroma, 65535.0);
}

static inline double decodeCh(const vImageChannelDescription *d, double raw, bool chroma) {
    double span = (double)d->full - (double)d->zero;
    if (span == 0.0)
        return 0.0;
    double c = clampRange(raw, (double)d->min, (double)d->max);
    return (chroma ? 0.5 : 1.0) * (c - (double)d->zero) / span;
}

static inline uint16_t readU16LE(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static inline void writeU16LE(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

static bool vicvRowBytes(size_t w, size_t bpp, size_t *out) {
    size_t bits = 0;
    if (__builtin_mul_overflow(w, bpp, &bits) || bits > SIZE_MAX - 7)
        return false;
    *out = (bits + 7) / 8;
    return true;
}

static bool validSpan(const vImage_Buffer *b, size_t rows, size_t rowUsed) {
    if (rows == 0 || rowUsed == 0)
        return true;
    return b->rowBytes >= rowUsed && (rows - 1) <= (SIZE_MAX - rowUsed) / b->rowBytes;
}

static void swapBGRRow(const uint8_t *src, uint8_t *dst, size_t w) {
    for (size_t x = 0; x < w; x++) {
        uint8_t t = src[x * 3];
        dst[x * 3] = src[x * 3 + 2];
        dst[x * 3 + 1] = src[x * 3 + 1];
        dst[x * 3 + 2] = t;
    }
}

static vImage_Error run24BGR(const VICVPlan *plan, const vImage_Buffer *src, const vImage_Buffer *dst) {
    size_t w = dst->width, h = dst->height;
    const vImage_Buffer *cg = plan->cgToCv ? src : dst;
    const vImage_Buffer *cv = plan->cgToCv ? dst : src;
    size_t cgRB = 0, cvRB = 0;
    if (!vicvRowBytes(w, plan->cgVI.bpp, &cgRB) || !vicvRowBytes(w, 24, &cvRB) ||
        !validSpan(cg, h, cgRB) || !validSpan(cv, h, cvRB))
        return kvImageInvalidRowBytes;
    if (plan->cgToCv) {
        VIPlanRun(plan->colorPlan, src->data, src->rowBytes, dst->data, dst->rowBytes, w, h);
        for (size_t y = 0; y < h; y++) {
            uint8_t *row = (uint8_t *)dst->data + y * dst->rowBytes;
            swapBGRRow(row, row, w);
        }
        return kvImageNoError;
    }
    uint8_t *tmp = malloc(cvRB);
    if (!tmp)
        return kvImageMemoryAllocationError;
    for (size_t y = 0; y < h; y++) {
        swapBGRRow((const uint8_t *)src->data + y * src->rowBytes, tmp, w);
        VIPlanRun(plan->colorPlan, tmp, cvRB, (uint8_t *)dst->data + y * dst->rowBytes, dst->rowBytes, w, 1);
    }
    free(tmp);
    return kvImageNoError;
}

static void rgbToYcc(const VICVPlan *plan, const float *rgba, double *ycc) {
    const vImage_ARGBToYpCbCrMatrix *m = &plan->matrix;
    double r = rgba[0], g = rgba[1], b = rgba[2];
    ycc[0] = m->R_Yp * r + m->G_Yp * g + m->B_Yp * b;
    ycc[1] = m->R_Cb * r + m->G_Cb * g + m->B_Cb_R_Cr * b;
    ycc[2] = m->B_Cb_R_Cr * r + m->G_Cr * g + m->B_Cr * b;
    ycc[3] = plan->alphaIsOne ? 1.0 : rgba[3];
}

static void yccToRgb(const VICVPlan *plan, double yp, double cb, double cr, double a, float *rgba) {
    const double *iv = plan->invMatrix;
    rgba[0] = (float)(iv[0] * yp + iv[1] * cb + iv[2] * cr);
    rgba[1] = (float)(iv[3] * yp + iv[4] * cb + iv[5] * cr);
    rgba[2] = (float)(iv[6] * yp + iv[7] * cb + iv[8] * cr);
    rgba[3] = (float)(plan->alphaIsOne ? 1.0 : a);
}

static void encodeYccRow(const VICVPlan *plan, const vImage_Buffer *cv, size_t y, const float *row0, const float *row1, size_t w) {
    const vImageChannelDescription *cd = plan->chDesc;
    VIPackingKind pk = plan->desc->packing;
    if (pk == VIPackingV308 || pk == VIPackingV408 || pk == VIPackingR408 || pk == VIPackingY408 || pk == VIPackingY416) {
        uint8_t *d = (uint8_t *)cv[0].data + y * cv[0].rowBytes;
        for (size_t x = 0; x < w; x++) {
            double ycc[4];
            rgbToYcc(plan, row0 + x * 4, ycc);
            if (pk == VIPackingY416) {
                uint8_t *q = d + x * 8;
                writeU16LE(q, encodeChU16(&cd[3], ycc[3], false));
                writeU16LE(q + 2, encodeChU16(&cd[0], ycc[0], false));
                writeU16LE(q + 4, encodeChU16(&cd[1], ycc[1], true));
                writeU16LE(q + 6, encodeChU16(&cd[2], ycc[2], true));
            } else {
                uint8_t e0 = encodeChU8(&cd[0], ycc[0], false), e1 = encodeChU8(&cd[1], ycc[1], true);
                uint8_t e2 = encodeChU8(&cd[2], ycc[2], true), e3 = encodeChU8(&cd[3], ycc[3], false);
                if (pk == VIPackingV308) { d[x * 3] = e2; d[x * 3 + 1] = e0; d[x * 3 + 2] = e1; }
                else if (pk == VIPackingV408) { d[x * 4] = e1; d[x * 4 + 1] = e0; d[x * 4 + 2] = e2; d[x * 4 + 3] = e3; }
                else { d[x * 4] = e3; d[x * 4 + 1] = e0; d[x * 4 + 2] = e1; d[x * 4 + 3] = e2; }
            }
        }
        return;
    }
    if (pk == VIPacking2vuy || pk == VIPackingYuvs || pk == VIPackingYuvf || pk == VIPackingV216) {
        uint8_t *d = (uint8_t *)cv[0].data + y * cv[0].rowBytes;
        for (size_t x = 0; x < w; x += 2) {
            double y0[4], y1[4];
            rgbToYcc(plan, row0 + x * 4, y0);
            if (x + 1 < w) rgbToYcc(plan, row0 + (x + 1) * 4, y1); else memcpy(y1, y0, sizeof(y0));
            double cb = 0.5 * (y0[1] + y1[1]), cr = 0.5 * (y0[2] + y1[2]);
            if (pk == VIPackingV216) {
                uint8_t *q = d + (x / 2) * 8;
                writeU16LE(q, encodeChU16(&cd[1], cb, true)); writeU16LE(q + 2, encodeChU16(&cd[0], y0[0], false));
                writeU16LE(q + 4, encodeChU16(&cd[2], cr, true)); writeU16LE(q + 6, encodeChU16(&cd[0], y1[0], false));
            } else {
                uint8_t eY0 = encodeChU8(&cd[0], y0[0], false), eY1 = encodeChU8(&cd[0], y1[0], false);
                uint8_t eCb = encodeChU8(&cd[1], cb, true), eCr = encodeChU8(&cd[2], cr, true);
                uint8_t *q = d + (x / 2) * 4;
                if (pk == VIPacking2vuy) { q[0] = eCb; q[1] = eY0; q[2] = eCr; q[3] = eY1; }
                else { q[0] = eY0; q[1] = eCb; q[2] = eY1; q[3] = eCr; }
            }
        }
        return;
    }
    uint8_t *yp = (uint8_t *)cv[0].data + y * cv[0].rowBytes;
    for (size_t x = 0; x < w; x++) {
        double ycc[4];
        rgbToYcc(plan, row0 + x * 4, ycc);
        yp[x] = encodeChU8(&cd[0], ycc[0], false);
    }
    size_t vSub = (pk == VIPackingBi420 || pk == VIPackingTri420) ? 2 : 1;
    size_t hSub = (pk == VIPackingBi444) ? 1 : 2;
    if ((y % vSub) != 0)
        return;
    size_t cy = y / vSub;
    uint8_t *c0 = (uint8_t *)cv[1].data + cy * cv[1].rowBytes;
    uint8_t *c1 = (pk == VIPackingTri420) ? ((uint8_t *)cv[2].data + cy * cv[2].rowBytes) : NULL;
    for (size_t x = 0; x < w; x += hSub) {
        double sumCb = 0, sumCr = 0;
        int cnt = 0;
        for (size_t dy = 0; dy < vSub; dy++) {
            const float *r = (dy == 0 || !row1) ? row0 : row1;
            for (size_t dx = 0; dx < hSub && (x + dx) < w; dx++) {
                double ycc[4];
                rgbToYcc(plan, r + (x + dx) * 4, ycc);
                sumCb += ycc[1]; sumCr += ycc[2]; cnt++;
            }
        }
        uint8_t eCb = encodeChU8(&cd[1], sumCb / cnt, true), eCr = encodeChU8(&cd[2], sumCr / cnt, true);
        if (c1) { c0[x / hSub] = eCb; c1[x / hSub] = eCr; }
        else { c0[(x / hSub) * 2] = eCb; c0[(x / hSub) * 2 + 1] = eCr; }
    }
}

static void decodeYccRow(const VICVPlan *plan, const vImage_Buffer *cv, size_t y, float *rgba, size_t w) {
    const vImageChannelDescription *cd = plan->chDesc;
    VIPackingKind pk = plan->desc->packing;
    if (pk == VIPackingV308 || pk == VIPackingV408 || pk == VIPackingR408 || pk == VIPackingY408 || pk == VIPackingY416) {
        const uint8_t *s = (const uint8_t *)cv[0].data + y * cv[0].rowBytes;
        for (size_t x = 0; x < w; x++) {
            double rY = 0, rCb = 0, rCr = 0, rA = cd[3].full;
            if (pk == VIPackingV308) { rCr = s[x * 3]; rY = s[x * 3 + 1]; rCb = s[x * 3 + 2]; }
            else if (pk == VIPackingV408) { rCb = s[x * 4]; rY = s[x * 4 + 1]; rCr = s[x * 4 + 2]; rA = s[x * 4 + 3]; }
            else if (pk == VIPackingR408 || pk == VIPackingY408) { rA = s[x * 4]; rY = s[x * 4 + 1]; rCb = s[x * 4 + 2]; rCr = s[x * 4 + 3]; }
            else { const uint8_t *q = s + x * 8; rA = readU16LE(q); rY = readU16LE(q + 2); rCb = readU16LE(q + 4); rCr = readU16LE(q + 6); }
            yccToRgb(plan, decodeCh(&cd[0], rY, false), decodeCh(&cd[1], rCb, true), decodeCh(&cd[2], rCr, true), decodeCh(&cd[3], rA, false), rgba + x * 4);
        }
        return;
    }
    if (pk == VIPacking2vuy || pk == VIPackingYuvs || pk == VIPackingYuvf || pk == VIPackingV216) {
        const uint8_t *s = (const uint8_t *)cv[0].data + y * cv[0].rowBytes;
        for (size_t x = 0; x < w; x++) {
            double rY, rCb, rCr;
            if (pk == VIPackingV216) {
                const uint8_t *q = s + (x / 2) * 8;
                rCb = readU16LE(q); rY = (x & 1) ? readU16LE(q + 6) : readU16LE(q + 2); rCr = readU16LE(q + 4);
            } else if (pk == VIPacking2vuy) {
                const uint8_t *q = s + (x / 2) * 4;
                rCb = q[0]; rY = (x & 1) ? q[3] : q[1]; rCr = q[2];
            } else {
                const uint8_t *q = s + (x / 2) * 4;
                rY = (x & 1) ? q[2] : q[0]; rCb = q[1]; rCr = q[3];
            }
            yccToRgb(plan, decodeCh(&cd[0], rY, false), decodeCh(&cd[1], rCb, true), decodeCh(&cd[2], rCr, true), 1.0, rgba + x * 4);
        }
        return;
    }
    size_t vSub = (pk == VIPackingBi420 || pk == VIPackingTri420) ? 2 : 1;
    size_t hSub = (pk == VIPackingBi444) ? 1 : 2;
    const uint8_t *yp = (const uint8_t *)cv[0].data + y * cv[0].rowBytes;
    const uint8_t *c0 = (const uint8_t *)cv[1].data + (y / vSub) * cv[1].rowBytes;
    const uint8_t *c1 = (pk == VIPackingTri420) ? ((const uint8_t *)cv[2].data + (y / vSub) * cv[2].rowBytes) : NULL;
    for (size_t x = 0; x < w; x++) {
        size_t cx = x / hSub;
        double rCb = c1 ? c0[cx] : c0[cx * 2];
        double rCr = c1 ? c1[cx] : c0[cx * 2 + 1];
        yccToRgb(plan, decodeCh(&cd[0], yp[x], false), decodeCh(&cd[1], rCb, true), decodeCh(&cd[2], rCr, true), 1.0, rgba + x * 4);
    }
}

static vImage_Error validateYccBuffers(const VICVPlan *plan, const vImage_Buffer *cv, size_t w, size_t h) {
    VIPackingKind pk = plan->desc->packing;
    if (plan->desc->bufferCount == 1) {
        size_t bpr = 0;
        bool ok = true;
        if (pk == VIPackingV308) ok = vicvRowBytes(w, 24, &bpr);
        else if (pk == VIPackingV408 || pk == VIPackingR408 || pk == VIPackingY408) ok = vicvRowBytes(w, 32, &bpr);
        else if (pk == VIPackingY416) ok = vicvRowBytes(w, 64, &bpr);
        else {
            size_t blocks = (w / 2) + (w & 1);
            ok = vicvRowBytes(blocks, pk == VIPackingV216 ? 64 : 32, &bpr);
        }
        if (!ok) return kvImageInvalidRowBytes;
        if (!cv[0].data) return kvImageInvalidParameter;
        return validSpan(&cv[0], h, bpr) ? kvImageNoError : kvImageInvalidRowBytes;
    }
    size_t vSub = (pk == VIPackingBi420 || pk == VIPackingTri420) ? 2 : 1;
    size_t hSub = (pk == VIPackingBi444) ? 1 : 2;
    size_t cw = (w + hSub - 1) / hSub, ch = (h + vSub - 1) / vSub;
    if (cv[0].width < w || cv[0].height < h || cv[1].width < cw || cv[1].height < ch)
        return kvImageRoiLargerThanInputBuffer;
    if (!cv[0].data || !cv[1].data)
        return kvImageInvalidParameter;
    size_t c1rb = 0;
    if (!vicvRowBytes(cw, pk == VIPackingTri420 ? 8 : 16, &c1rb) ||
        !validSpan(&cv[0], h, w) || !validSpan(&cv[1], ch, c1rb))
        return kvImageInvalidRowBytes;
    if (plan->desc->bufferCount == 3) {
        if (cv[2].width < cw || cv[2].height < ch) return kvImageRoiLargerThanInputBuffer;
        if (!cv[2].data) return kvImageInvalidParameter;
        if (!validSpan(&cv[2], ch, cw)) return kvImageInvalidRowBytes;
    }
    return kvImageNoError;
}

static vImage_Error runYpCbCr(const VICVPlan *plan, const vImage_Buffer *srcs, const vImage_Buffer *dests) {
    size_t w = dests[0].width, h = dests[0].height;
    const vImage_Buffer *cg = plan->cgToCv ? srcs : dests;
    const vImage_Buffer *cv = plan->cgToCv ? dests : srcs;
    if (cg->width < w || cg->height < h || cv[0].width < w || cv[0].height < h)
        return kvImageRoiLargerThanInputBuffer;
    if (!cg->data)
        return kvImageInvalidParameter;
    size_t cgRowBytes = 0;
    if (!vicvRowBytes(w, plan->cgVI.bpp, &cgRowBytes) || !validSpan(cg, h, cgRowBytes))
        return kvImageInvalidRowBytes;
    vImage_Error ve = validateYccBuffers(plan, cv, w, h);
    if (ve != kvImageNoError)
        return ve;
    size_t scratchBytes = 0;
    if (__builtin_mul_overflow(w, 4 * sizeof(float), &scratchBytes))
        return kvImageMemoryAllocationError;
    float *row0 = malloc(scratchBytes);
    float *row1 = plan->cgToCv ? malloc(scratchBytes) : NULL;
    if (!row0 || (plan->cgToCv && !row1)) {
        free(row0); free(row1);
        return kvImageMemoryAllocationError;
    }
    if (plan->cgToCv) {
        for (size_t y = 0; y < h; y += 2) {
            VIPlanRun(plan->colorPlan, (const uint8_t *)cg->data + y * cg->rowBytes, cg->rowBytes, row0, scratchBytes, w, 1);
            if (y + 1 < h) {
                VIPlanRun(plan->colorPlan, (const uint8_t *)cg->data + (y + 1) * cg->rowBytes, cg->rowBytes, row1, scratchBytes, w, 1);
                encodeYccRow(plan, cv, y, row0, row1, w);
                encodeYccRow(plan, cv, y + 1, row1, NULL, w);
            } else {
                encodeYccRow(plan, cv, y, row0, NULL, w);
            }
        }
    } else {
        for (size_t y = 0; y < h; y++) {
            decodeYccRow(plan, cv, y, row0, w);
            VIPlanRun(plan->colorPlan, row0, scratchBytes, (uint8_t *)cg->data + y * cg->rowBytes, cg->rowBytes, w, 1);
        }
    }
    free(row0);
    free(row1);
    return kvImageNoError;
}

void VICVPlanDestroy(VICVPlan *plan) {
    if (!plan) return;
    if (plan->colorPlan) VIPlanDestroy(plan->colorPlan);
    free(plan);
}

unsigned long VICVPlanSrcCount(const VICVPlan *plan) { return plan->cgToCv ? 1 : plan->desc->bufferCount; }
unsigned long VICVPlanDstCount(const VICVPlan *plan) { return plan->cgToCv ? plan->desc->bufferCount : 1; }
const vImageBufferTypeCode *VICVPlanSrcOrder(const VICVPlan *plan) { return plan->cgToCv ? plan->cgOrder : plan->desc->bufferOrder; }
const vImageBufferTypeCode *VICVPlanDstOrder(const VICVPlan *plan) { return plan->cgToCv ? plan->desc->bufferOrder : plan->cgOrder; }

vImage_Error VICVPlanRun(const VICVPlan *plan, const vImage_Buffer *srcs, const vImage_Buffer *dests, vImage_Flags flags) {
    if (!srcs || !dests)
        return kvImageNullPointerArgument;
    if (flags & ~(vImage_Flags)(kvImagePrintDiagnosticsToConsole | kvImageDoNotTile | kvImageHighQualityResampling | kvImageGetTempBufferSize))
        return kvImageUnknownFlagsBit;
    if (flags & kvImageGetTempBufferSize)
        return 0;
    if (srcs[0].height < dests[0].height || srcs[0].width < dests[0].width)
        return kvImageRoiLargerThanInputBuffer;
    if (dests[0].height == 0 || dests[0].width == 0)
        return kvImageNoError;
    if (plan->desc->isYpCbCr)
        return runYpCbCr(plan, srcs, dests);
    if (!srcs[0].data || !dests[0].data)
        return kvImageInvalidParameter;
    if (plan->desc->packing == VIPacking24BGR)
        return run24BGR(plan, srcs, dests);
    size_t srcBpp = plan->cgToCv ? plan->cgVI.bpp : plan->desc->bpp;
    size_t dstBpp = plan->cgToCv ? plan->desc->bpp : plan->cgVI.bpp;
    size_t srcRB = 0, dstRB = 0;
    if (!vicvRowBytes(dests[0].width, srcBpp, &srcRB) || !vicvRowBytes(dests[0].width, dstBpp, &dstRB) ||
        !validSpan(&srcs[0], dests[0].height, srcRB) || !validSpan(&dests[0], dests[0].height, dstRB))
        return kvImageInvalidRowBytes;
    VIPlanRun(plan->colorPlan, srcs[0].data, srcs[0].rowBytes, dests[0].data, dests[0].rowBytes, dests[0].width, dests[0].height);
    return kvImageNoError;
}

static vImage_Error validateConverterInputs(const vImage_CGImageFormat *cg, vImageCVImageFormatRef cv, vImage_Flags flags,
                                            VIFormat *outCG, VISpace *outCVSpace) {
    if (!cg || !cv)
        return kvImageNullPointerArgument;
    if (flags & ~(vImage_Flags)(kvImagePrintDiagnosticsToConsole | kvImageHighQualityResampling | kvImageDoNotTile))
        return kvImageUnknownFlagsBit;
    vImage_Error e = VIFormatFromCG(cg, outCG);
    if (e != kvImageNoError)
        return e;
    if (!cv->colorSpace)
        return kvImageCVImageFormat_ColorSpace;
    if (cv->desc->isYpCbCr && !cv->hasMatrix)
        return kvImageCVImageFormat_ConversionMatrix;
    if (cv->desc->needsChromaSiting && !cv->chromaSiting)
        return kvImageCVImageFormat_ChromaSiting;
    *outCVSpace = classifyCVColorSpace(cv->colorSpace);
    if (*outCVSpace == VISpaceInvalid)
        return kvImageColorSyncIsAbsent;
    return (cv->desc->packing == VIPackingNone) ? kvImageUnsupportedConversion : kvImageNoError;
}

static vImageConverterRef createCGCVConverter(bool cgToCv, const vImage_CGImageFormat *cg, vImageCVImageFormatRef cv,
                                              const CGFloat *bgColor, vImage_Flags flags, vImage_Error *error) {
    VIFormat cgVI;
    VISpace cvSpace;
    vImage_Error e = validateConverterInputs(cg, cv, flags, &cgVI, &cvSpace);
    if (e != kvImageNoError) {
        if (error) *error = e;
        return NULL;
    }
    VICVPlan *plan = calloc(1, sizeof(*plan));
    if (!plan) {
        if (error) *error = kvImageMemoryAllocationError;
        return NULL;
    }
    plan->cgToCv = cgToCv;
    plan->desc = cv->desc;
    plan->cgOrder[0] = kvImageBufferTypeCode_CGFormat;
    plan->cgOrder[1] = kvImageBufferTypeCode_EndOfList;
    plan->cgVI = cgVI;
    plan->alphaIsOne = (cv->alphaIsOneHint != 0);
    if (bgColor) {
        int bgComps = cgToCv ? ((cv->desc->colorModel == kCGColorSpaceModelMonochrome) ? 1 : 3)
                             : (VIFormatIsGray(&cgVI) ? 1 : 3);
        for (int i = 0; i < bgComps; i++)
            plan->bg[i] = bgColor[i];
    }

    VIFormat cvVI;
    if (cv->desc->isYpCbCr) {
        plan->matrix = cv->matrix;
        if (!computeInvMatrix(&cv->matrix, plan->invMatrix)) {
            VICVPlanDestroy(plan);
            if (error) *error = kvImageInvalidCVImageFormat;
            return NULL;
        }
        memcpy(plan->chDesc, cv->channelDescriptions, sizeof(plan->chDesc));
        cvVI = (VIFormat){
            .bpc = 32, .bpp = 128, .isFloat = true, .order = VI_HOST_ORDER_32, .space = cvSpace,
            .alphaInfo = (cv->desc->hasAlpha && !plan->alphaIsOne) ? VIAlphaLast : VIAlphaNone,
        };
    } else {
        cvVI = (VIFormat){
            .bpc = cv->desc->bpc, .bpp = cv->desc->bpp, .isFloat = cv->desc->isFloat,
            .order = cv->desc->order, .space = cvSpace,
            .alphaInfo = (cv->desc->hasAlpha && plan->alphaIsOne)
                ? (cv->desc->alphaInfo == VIAlphaFirst ? VIAlphaNoneSkipFirst : VIAlphaNoneSkipLast)
                : cv->desc->alphaInfo,
        };
    }
    plan->colorPlan = cgToCv ? VIPlanCreate(&cgVI, &cvVI, plan->bg) : VIPlanCreate(&cvVI, &cgVI, plan->bg);
    if (!plan->colorPlan) {
        VICVPlanDestroy(plan);
        if (error) *error = kvImageMemoryAllocationError;
        return NULL;
    }
    vImageConverterRef conv = VICreateConverterWithCVPlan(plan, flags, error);
    if (!conv)
        VICVPlanDestroy(plan);
    return conv;
}

vImageConverterRef vImageConverter_CreateForCGToCVImageFormat(const vImage_CGImageFormat *srcFormat, vImageCVImageFormatRef destFormat,
                                                              const CGFloat *backgroundColor, vImage_Flags flags, vImage_Error *error) {
    return createCGCVConverter(true, srcFormat, destFormat, backgroundColor, flags, error);
}

vImageConverterRef vImageConverter_CreateForCVToCGImageFormat(vImageCVImageFormatRef srcFormat, const vImage_CGImageFormat *destFormat,
                                                              const CGFloat *backgroundColor, vImage_Flags flags, vImage_Error *error) {
    return createCGCVConverter(false, destFormat, srcFormat, backgroundColor, flags, error);
}
