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

#ifndef VIMAGE_CV_IMAGE_FORMAT_INTERNAL_H
#define VIMAGE_CV_IMAGE_FORMAT_INTERNAL_H

#include <Accelerate/vImage.h>
#include <CoreFoundation/CFRuntime.h>
#include "vImageInternal.h"

typedef enum {
    VIRangeU8Full = 0,
    VIRangeU16Full,
    VIRangeFloat,
    VIRangeU5,
    VIRangeU10Full,
    VIRangeU1,
    VIRangeYCbCr8Video,
    VIRangeYCbCr8Full,
    VIRangeYCbCr10Video,
    VIRangeYCbCr10Full,
    VIRangeYCbCr16Video,
} VIRangeKind;

typedef enum {
    VIPackingNone = 0,
    VIPackingVIFormat,
    VIPacking24BGR,
    VIPacking2vuy,
    VIPackingYuvs,
    VIPackingYuvf,
    VIPackingV308,
    VIPackingV408,
    VIPackingR408,
    VIPackingY408,
    VIPackingY416,
    VIPackingV216,
    VIPackingBi420,
    VIPackingBi422,
    VIPackingBi444,
    VIPackingTri420,
} VIPackingKind;

typedef struct {
    uint32_t formatCode;
    CGColorSpaceModel colorModel;
    uint8_t channelCount;
    bool hasAlpha;
    bool isYpCbCr;
    bool needsChromaSiting;
    VIRangeKind rangeKind;
    VIPackingKind packing;
    uint8_t bufferCount;
    vImageBufferTypeCode channelNames[5];
    vImageBufferTypeCode bufferOrder[5];
    uint32_t bpc, bpp, alphaInfo, order;
    bool isFloat;
} VICVFormatDesc;

struct vImageCVImageFormat {
    CFRuntimeBase base;
    const VICVFormatDesc *desc;
    CGColorSpaceRef colorSpace;
    CFStringRef chromaSiting;
    bool hasMatrix;
    vImageMatrixType matrixType;
    vImage_ARGBToYpCbCrMatrix matrix;
    const vImage_ARGBToYpCbCrMatrix *predefinedMatrix;
    int alphaIsOneHint;
    vImageChannelDescription channelDescriptions[4];
    void *userData;
    void (*userDataReleaseCallback)(vImageCVImageFormatRef, void *);
};

#endif
