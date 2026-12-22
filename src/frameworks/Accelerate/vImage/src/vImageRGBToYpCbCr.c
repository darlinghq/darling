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

// The ARGB to YpCbCr conversions of the SDK's vImage Conversion.h and their info generator. Arithmetic, errors, flags
// and geometry follow guest probes G-XM60, G-XM66 and G-XM68 (Apple's library called in a Darling guest, arm64 only;
// x86_64 is assumed to match). Where Apple's library crashes on NULL, the error is kvImageNullPointerArgument.
//
// The generator's differences from Apple:
// - ARGB types that are not in vImageARGBType (-1, 3) and the YpCbCr type 15 are unsupported; Apple accepts them;
// - which pixel ranges and matrices Apple refuses is only known from samples. Here the biases and range maxima must lie
//   within the codes of the destination depth, with no negative span, and the matrix entries in -4...4. NaN entries
//   pass and count as 0 (Apple's results show that only through 444AYpCbCr8), and zero spans pass, as on Apple. That
//   negative biases are refused is an inference;
// - a refused call leaves outInfo as it was; Apple writes to it in some of them.

/* Keep runtime NULL argument checks intact under -O2. */
#define VIMAGE_NON_NULL(...)
#include <Accelerate/vImage.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#pragma STDC FP_CONTRACT OFF

#define RGB_TO_YPCBCR_MAGIC 0x52475931u

typedef struct {
    uint32_t magic;
    vImage_YpCbCrPixelRange range;
    vImage_ARGBToYpCbCrMatrix matrix;
} Info;

_Static_assert(sizeof(Info) <= sizeof(((vImage_ARGBToYpCbCr *)0)->opaque), "Info exceeds the opaque storage");

// 0 for a type that does not exist.
static int ypcbcr_depth(vImageYpCbCrType type) {
    switch (type) {
        case kvImage422CbYpCrYp8:
        case kvImage422YpCbYpCr8:
        case kvImage422CbYpCrYp8_AA8:
        case kvImage420Yp8_Cb8_Cr8:
        case kvImage420Yp8_CbCr8:
        case kvImage444AYpCbCr8:
        case kvImage444CrYpCb8:
        case kvImage444CbYpCrA8:
            return 8;
        case kvImage444CrYpCb10:
        case kvImage422CrYpCbYpCbYpCbYpCrYpCrYp10:
            return 10;
        case kvImage422CbYpCrYp16:
        case kvImage444AYpCbCr16:
            return 16;
        default:
            return 0;
    }
}

// NaN entries become 0. False for a range or matrix that the generator refuses; top is the largest code. It also keeps
// the converters' arithmetic in bounds for an info that someone else filled in.
static bool is_valid_info(vImage_YpCbCrPixelRange r, vImage_ARGBToYpCbCrMatrix *matrix, int32_t top) {
    float m[8];
    memcpy(m, matrix, sizeof(m));
    for (int i = 0; i < 8; i++) {
        if (isnan(m[i]))
            m[i] = 0;
        if (m[i] < -4 || m[i] > 4)
            return false;
    }
    memcpy(matrix, m, sizeof(m));
    return r.Yp_bias >= 0 && r.CbCr_bias >= 0 && r.YpRangeMax <= top && r.CbCrRangeMax <= top &&
           r.YpRangeMax >= r.Yp_bias && r.CbCrRangeMax >= r.CbCr_bias;
}

vImage_Error vImageConvert_ARGBToYpCbCr_GenerateConversion(const vImage_ARGBToYpCbCrMatrix *matrix,
        const vImage_YpCbCrPixelRange *pixelRange, vImage_ARGBToYpCbCr *outInfo, vImageARGBType inARGBType,
        vImageYpCbCrType outYpCbCrType, vImage_Flags flags) {
    if (flags & ~(vImage_Flags)(kvImageDoNotTile | kvImagePrintDiagnosticsToConsole))
        return kvImageUnknownFlagsBit;
    if (!matrix || !pixelRange || !outInfo)
        return kvImageNullPointerArgument;

    // The order is that of the YpCbCr to ARGB generator: the YpCbCr type, the range and matrix, the pair of types.
    const int depth = ypcbcr_depth(outYpCbCrType);
    if (!depth)
        return kvImageUnsupportedConversion;
    Info info = { RGB_TO_YPCBCR_MAGIC, *pixelRange, *matrix };
    if (!is_valid_info(info.range, &info.matrix, (1 << depth) - 1))
        return kvImageInvalidParameter;
    if (inARGBType != kvImageARGB8888 && !(depth == 10 && inARGBType == kvImageARGB16Q12) &&
        !(depth == 16 && inARGBType == kvImageARGB16U))
        return kvImageUnsupportedConversion;

    memset(outInfo->opaque, 0, sizeof(outInfo->opaque));
    memcpy(outInfo->opaque, &info, sizeof(info));
    return kvImageNoError;
}
