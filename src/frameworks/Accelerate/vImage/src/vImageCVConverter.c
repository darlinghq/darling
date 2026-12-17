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
    if (!validSpan(src, h, w * 3) || !validSpan(dst, h, w * 3))
        return kvImageInvalidRowBytes;
    if (plan->cgToCv) {
        VIPlanRun(plan->colorPlan, src->data, src->rowBytes, dst->data, dst->rowBytes, w, h);
        for (size_t y = 0; y < h; y++) {
            uint8_t *row = (uint8_t *)dst->data + y * dst->rowBytes;
            swapBGRRow(row, row, w);
        }
        return kvImageNoError;
    }
    uint8_t *tmp = malloc(w * 3);
    if (!tmp)
        return kvImageMemoryAllocationError;
    for (size_t y = 0; y < h; y++) {
        swapBGRRow((const uint8_t *)src->data + y * src->rowBytes, tmp, w);
        VIPlanRun(plan->colorPlan, tmp, w * 3, (uint8_t *)dst->data + y * dst->rowBytes, dst->rowBytes, w, 1);
    }
    free(tmp);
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
        return kvImageUnsupportedConversion;
    if (!srcs[0].data || !dests[0].data)
        return kvImageInvalidParameter;
    if (plan->desc->packing == VIPacking24BGR)
        return run24BGR(plan, srcs, dests);
    size_t srcBpp = plan->cgToCv ? plan->cgVI.bpp : plan->desc->bpp;
    size_t dstBpp = plan->cgToCv ? plan->desc->bpp : plan->cgVI.bpp;
    if (!validSpan(&srcs[0], dests[0].height, (dests[0].width * srcBpp + 7) / 8) ||
        !validSpan(&dests[0], dests[0].height, (dests[0].width * dstBpp + 7) / 8))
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
    if (bgColor)
        for (int i = 0; i < (VIFormatIsGray(&cgVI) && !cgToCv ? 1 : 3); i++)
            plan->bg[i] = bgColor[i];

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
            .bpc = 32, .bpp = 128, .isFloat = true, .order = VIOrderDefault, .space = cvSpace,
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
