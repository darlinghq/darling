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

#import "ScannerImage.h"
#import <ImageIO/ImageIO.h>
#include <stdlib.h>
#include <string.h>

static void releasePixels(void *info, const void *data, size_t size)
{
    free(info);
}

CGImageRef ScannerImageCreate(const SANEImage *image)
{
    BOOL color = image->bitsPerPixel == 24;
    size_t rowBytes = (size_t)image->width * (color ? 4 : 1);
    uint8_t *pixels = malloc(rowBytes * image->height);
    if (!pixels) {
        return NULL;
    }
    for (int y = 0; y < image->height; y++) {
        const uint8_t *in = image->pixels + (size_t)y * image->bytesPerRow;
        uint8_t *out = pixels + (size_t)y * rowBytes;
        if (color) {
            for (int x = 0; x < image->width; x++) {
                memcpy(out + x * 4, in + x * 3, 3);
                out[x * 4 + 3] = 255;
            }
        } else if (image->bitsPerPixel == 1) {
            for (int x = 0; x < image->width; x++) {
                out[x] = (in[x / 8] & (0x80 >> (x % 8))) ? 255 : 0;
            }
        } else {
            memcpy(out, in, rowBytes);
        }
    }
    CGColorSpaceRef space = color ? CGColorSpaceCreateDeviceRGB() : CGColorSpaceCreateDeviceGray();
    CGDataProviderRef provider = CGDataProviderCreateWithData(pixels, pixels, rowBytes * image->height, releasePixels);
    CGImageRef result = CGImageCreate(image->width, image->height, 8, color ? 32 : 8, rowBytes, space,
        color ? (CGBitmapInfo)kCGImageAlphaNoneSkipLast : (CGBitmapInfo)kCGImageAlphaNone, provider, NULL, NO,
        kCGRenderingIntentDefault);
    CGDataProviderRelease(provider);
    CGColorSpaceRelease(space);
    return result;
}

// The formats ImageIO can write here.
NSString *ScannerImageExtension(NSString *uti)
{
    return [@{ @"public.tiff": @"tiff", @"public.jpeg": @"jpeg", @"public.png": @"png" } objectForKey:uti];
}

NSURL *ScannerImageWrite(const SANEImage *image, NSURL *directory, NSString *name, NSString *uti, NSUInteger dpi)
{
    NSString *extension = ScannerImageExtension(uti);
    if ([[name pathExtension] caseInsensitiveCompare:extension] == NSOrderedSame) {
        name = [name stringByDeletingPathExtension];
    }
    NSURL *url = [directory URLByAppendingPathComponent:[name stringByAppendingPathExtension:extension]];
    for (int i = 1; [[NSFileManager defaultManager] fileExistsAtPath:[url path]]; i++) {
        url = [directory URLByAppendingPathComponent:
            [[NSString stringWithFormat:@"%@ %d", name, i] stringByAppendingPathExtension:extension]];
    }
    CGImageRef cgImage = ScannerImageCreate(image);
    CGImageDestinationRef destination = cgImage
        ? CGImageDestinationCreateWithURL((CFURLRef)url, (CFStringRef)uti, 1, NULL) : NULL;
    BOOL written = NO;
    if (destination) {
        NSDictionary *properties = @{ (NSString *)kCGImagePropertyDPIWidth: @(dpi),
            (NSString *)kCGImagePropertyDPIHeight: @(dpi) };
        CGImageDestinationAddImage(destination, cgImage, (CFDictionaryRef)properties);
        written = CGImageDestinationFinalize(destination)
            && [[NSFileManager defaultManager] fileExistsAtPath:[url path]];
        CFRelease(destination);
    }
    CGImageRelease(cgImage);
    return written ? url : nil;
}
