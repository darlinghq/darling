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

/* The Image Compression Manager: decompression of single images
 * (DecompressImage) and the byte order of image descriptions. References:
 * Inside Macintosh: QuickTime, "Image Compression Manager" (DecompressImage,
 * image descriptions); Apple Technical Q&A QA1598 (an image description is
 * kept in native byte order in memory and in big-endian order in files, its
 * extensions always big-endian). */

#include <QuickTime/QuickTime.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MacMemory.h>
#include <ImageIO/ImageIO.h>
#include <libkern/OSByteOrder.h>
#include <stdlib.h>
#include <string.h>

#include "qt_video.h"

#ifndef __LP64__

/* The fixed part of an image description, before any color table. */
#define DESCRIPTION_FIXED 86

/* Whether a color table follows the fixed part: clutID 0 for an indexed
 * depth. */
static int has_color_table(SInt16 depth, SInt16 clut)
{
    return clut == 0 && depth >= 1 && depth <= 8;
}

#if !__BIG_ENDIAN__
static void swap_color_table(ImageDescription *d, Boolean to_native)
{
    const size_t room = d->idSize > DESCRIPTION_FIXED ?
                        (size_t)d->idSize - DESCRIPTION_FIXED : 0;
    UInt8 *t = (UInt8 *)d + DESCRIPTION_FIXED;

    if (room < 8)
        return;
    /* The entry count, read in the order the table is in now. */
    SInt16 size = *(SInt16 *)(t + 6);
    if (to_native)
        size = (SInt16)OSSwapInt16((UInt16)size);
    *(UInt32 *)t = OSSwapInt32(*(UInt32 *)t);
    *(UInt16 *)(t + 4) = OSSwapInt16(*(UInt16 *)(t + 4));
    *(UInt16 *)(t + 6) = OSSwapInt16(*(UInt16 *)(t + 6));
    if (size < 0 || size > 255)
        return;
    for (size_t i = 0; i <= (size_t)size && 8 + (i + 1) * 8 <= room; i++)
        for (int k = 0; k < 4; k++) {
            UInt16 *p = (UInt16 *)(t + 8 + i * 8 + k * 2);
            *p = OSSwapInt16(*p);
        }
}

static void swap_fixed(ImageDescription *d)
{
    d->idSize = (SInt32)OSSwapInt32(d->idSize);
    d->cType = OSSwapInt32(d->cType);
    d->resvd1 = (SInt32)OSSwapInt32(d->resvd1);
    d->resvd2 = (SInt16)OSSwapInt16(d->resvd2);
    d->dataRefIndex = (SInt16)OSSwapInt16(d->dataRefIndex);
    d->version = (SInt16)OSSwapInt16(d->version);
    d->revisionLevel = (SInt16)OSSwapInt16(d->revisionLevel);
    d->vendor = (SInt32)OSSwapInt32(d->vendor);
    d->temporalQuality = OSSwapInt32(d->temporalQuality);
    d->spatialQuality = OSSwapInt32(d->spatialQuality);
    d->width = (SInt16)OSSwapInt16(d->width);
    d->height = (SInt16)OSSwapInt16(d->height);
    d->hRes = (Fixed)OSSwapInt32(d->hRes);
    d->vRes = (Fixed)OSSwapInt32(d->vRes);
    d->dataSize = (SInt32)OSSwapInt32(d->dataSize);
    d->frameCount = (SInt16)OSSwapInt16(d->frameCount);
    d->depth = (SInt16)OSSwapInt16(d->depth);
    d->clutID = (SInt16)OSSwapInt16(d->clutID);
}
#endif

/* The fields of the description and its color table change byte order; the
 * extensions after them stay big-endian. On a big-endian machine nothing
 * changes. */
static OSErr flip_description(ImageDescriptionHandle desc, Boolean to_native)
{
    if (!desc || !*desc)
        return paramErr;
#if __BIG_ENDIAN__
    (void)to_native;
#else
    ImageDescription *d = *desc;
    if (to_native)
        swap_fixed(d);
    if (has_color_table(d->depth, d->clutID))
        swap_color_table(d, to_native);
    if (!to_native)
        swap_fixed(d);
#endif
    return noErr;
}

OSErr EndianImageDescription_BtoN(ImageDescriptionHandle desc)
{
    return flip_description(desc, true);
}

OSErr EndianImageDescription_NtoB(ImageDescriptionHandle desc)
{
    return flip_description(desc, false);
}

/* The colors of an indexed image: the table after the description when
 * clutID is 0, otherwise the standard table (NULL). */
static int description_palette(const ImageDescription *d,
                               uint8_t palette[256][3])
{
    if (!has_color_table(d->depth, d->clutID) ||
        d->idSize < DESCRIPTION_FIXED + 8)
        return 0;
    const UInt8 *t = (const UInt8 *)d + DESCRIPTION_FIXED;
    const UInt16 flags = *(const UInt16 *)(t + 4);
    const SInt16 size = *(const SInt16 *)(t + 6);
    if (size < 0 || size > 255 ||
        (size_t)d->idSize - DESCRIPTION_FIXED < 8 + ((size_t)size + 1) * 8)
        return 0;
    memset(palette, 0, 256 * 3);
    for (int i = 0; i <= size; i++) {
        const UInt16 *e = (const UInt16 *)(t + 8 + i * 8);
        /* In a device color table the position is the index. */
        const unsigned index = flags & 0x8000 ? (unsigned)i : e[0] & 0xFF;
        palette[index][0] = e[1] >> 8;
        palette[index][1] = e[2] >> 8;
        palette[index][2] = e[3] >> 8;
    }
    return 1;
}

/* An image of a format that ImageIO reads (JPEG, PNG, TIFF, GIF, BMP), drawn
 * over the pixels already in argb. */
static int imageio_decode(const void *data, size_t length, int width,
                          int height, uint8_t *argb)
{
    if (!length)
        return 0;
    CFDataRef bytes = CFDataCreate(NULL, data, (CFIndex)length);
    CGImageSourceRef source = bytes ? CGImageSourceCreateWithData(bytes, NULL)
                                    : NULL;
    CGImageRef image = source ? CGImageSourceCreateImageAtIndex(source, 0, NULL)
                              : NULL;
    if (source)
        CFRelease(source);
    if (bytes)
        CFRelease(bytes);
    if (!image)
        return 0;
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(argb, width, height, 8,
        (size_t)width * 4, space,
        kCGBitmapByteOrder32Big | kCGImageAlphaNoneSkipFirst);
    CGColorSpaceRelease(space);
    if (context) {
        CGContextDrawImage(context, CGRectMake(0, 0, width, height), image);
        CGContextRelease(context);
    }
    CGImageRelease(image);
    return context != NULL;
}

/* The image is decompressed into memory of its own size, which starts white,
 * and CopyBits puts it into the destination: srcRect of the image (all of it
 * if NULL) scaled to dstRect of the pixel map (its bounds if NULL), in the
 * transfer mode, through the mask. The data is dataSize bytes long. */
OSErr DecompressImage(Ptr data, ImageDescriptionHandle desc, PixMapHandle dst,
                      const Rect *srcRect, const Rect *dstRect, short mode,
                      RgnHandle mask)
{
    if (!data || !desc || !*desc || !dst || !*dst)
        return paramErr;

    const ImageDescription *d = *desc;
    const int width = d->width, height = d->height;
    const size_t length = d->dataSize > 0 ? (size_t)d->dataSize : 0;
    if (d->idSize < DESCRIPTION_FIXED || width <= 0 || height <= 0 ||
        width > 4096 || height > 4096)
        return badImageDescription;

    uint8_t *argb = malloc((size_t)width * height * 4);
    if (!argb)
        return memFullErr;
    memset(argb, 0xFF, (size_t)width * height * 4);

    int done;
    if (qt_video_codec_supported(d->cType, d->depth)) {
        uint8_t palette[256][3];
        const int own = description_palette(d, palette);
        done = qt_video_decode_image(d->cType, d->depth, width, height,
                                     own ? (const uint8_t (*)[3])palette : NULL,
                                     data, length, argb);
    } else {
        done = imageio_decode(data, length, width, height, argb);
    }
    if (!done) {
        free(argb);
        return noCodecErr;
    }

    const Rect bounds = { 0, 0, (short)height, (short)width };
    GWorldPtr image = NULL;
    if (NewGWorldFromPtr(&image, k32ARGBPixelFormat, &bounds, NULL, NULL, 0,
                         (Ptr)argb, width * 4) != noErr || !image) {
        free(argb);
        return memFullErr;
    }
    const RGBColor black = { 0, 0, 0 }, white = { 0xFFFF, 0xFFFF, 0xFFFF };
    RGBColor fore, back;
    GetForeColor(&fore);
    GetBackColor(&back);
    RGBForeColor(&black);
    RGBBackColor(&white);
    const Rect target = dstRect ? *dstRect : (*dst)->bounds;
    CopyBits(GetPortBitMapForCopyBits(image), (const BitMap *)*dst,
             srcRect ? srcRect : &bounds, &target, mode, mask);
    RGBForeColor(&fore);
    RGBBackColor(&back);
    DisposeGWorld(image);
    free(argb);
    return noErr;
}

#endif
