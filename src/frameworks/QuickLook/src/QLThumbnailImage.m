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

// Pictures of what is in a file, for QLThumbnailImageCreate and for QuickLookThumbnailing: images and the first
// page of PDF documents.
//
// Every QUIRK here is Tier 2 (black-box), macOS 26.7.3, tests/src/quicklook_thumbnails.m.

#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import "QLThumbnailImage.h"

typedef void (^Drawing)(CGContextRef context, CGRect rect);

// Draws something of the given size, scaled into the largest size, and in icon mode in the middle of a canvas.
static CGImageRef drawing(CGSize size, CGSize largest, BOOL grows, BOOL isIcon, CGRect *contentRect, Drawing draw)
{
    // QUIRK: the content of an icon leaves a margin of 6 percent on each side.
    double room = isIcon ? 0.88 : 1.0;
    double scale = fmin(largest.width * room / size.width, largest.height * room / size.height);
    if (!grows)
        scale = fmin(scale, 1.0);
    double width = fmax(1.0, round(size.width * scale)), height = fmax(1.0, round(size.height * scale));
    double canvasWidth = isIcon ? round(largest.width) : width, canvasHeight = isIcon ? round(largest.height) : height;
    // Far more than a thumbnail needs, and little enough for the numbers below.
    if (!(canvasWidth >= 1.0 && canvasWidth <= 32768.0 && canvasHeight >= 1.0 && canvasHeight <= 32768.0))
        return NULL;

    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef context = CGBitmapContextCreate(NULL, (size_t)canvasWidth, (size_t)canvasHeight, 8, (size_t)canvasWidth * 4, space,
        kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    CGColorSpaceRelease(space);
    if (!context)
        return NULL;
    CGRect rect = CGRectMake(floor((canvasWidth - width) / 2.0), floor((canvasHeight - height) / 2.0), width, height);
    CGContextClearRect(context, CGRectMake(0, 0, canvasWidth, canvasHeight));
    CGContextSetInterpolationQuality(context, kCGInterpolationHigh);
    if (isIcon) { // QUIRK: a clear image is on white paper in an icon.
        CGContextSetRGBFillColor(context, 1, 1, 1, 1);
        CGContextFillRect(context, rect);
    }
    draw(context, rect);
    CGImageRef image = CGBitmapContextCreateImage(context);
    CGContextRelease(context);
    // QUIRK: only an icon has a content rectangle, in pixels.
    if (contentRect)
        *contentRect = isIcon ? rect : CGRectZero;
    return image;
}

static CGImageRef imageThumbnail(NSURL *url, CGSize largest, BOOL isIcon, CGRect *contentRect)
{
    CGImageSourceRef source = CGImageSourceCreateWithURL((CFURLRef)url, NULL);
    if (!source)
        return NULL;
    // Turned the way the camera was held.
    NSDictionary *options = @{
        (id)kCGImageSourceCreateThumbnailFromImageAlways: @YES,
        (id)kCGImageSourceCreateThumbnailWithTransform: @YES,
    };
    CGImageRef image = CGImageSourceCreateThumbnailAtIndex(source, 0, (CFDictionaryRef)options);
    CFRelease(source);
    if (!image)
        return NULL;
    // QUIRK: a small image stays as it is, except in an icon.
    CGImageRef thumbnail = drawing(CGSizeMake(CGImageGetWidth(image), CGImageGetHeight(image)), largest, isIcon, isIcon, contentRect,
        ^(CGContextRef context, CGRect rect) { CGContextDrawImage(context, rect, image); });
    CGImageRelease(image);
    return thumbnail;
}

static CGImageRef pageThumbnail(NSURL *url, CGSize largest, BOOL isIcon, CGRect *contentRect)
{
    CGPDFDocumentRef document = CGPDFDocumentCreateWithURL((CFURLRef)url);
    if (!document)
        return NULL;
    CGImageRef thumbnail = NULL;
    CGPDFPageRef page = CGPDFDocumentIsUnlocked(document) ? CGPDFDocumentGetPage(document, 1) : NULL;
    CGRect box = page ? CGPDFPageGetBoxRect(page, kCGPDFCropBox) : CGRectZero;
    if (box.size.width > 0 && box.size.height > 0) {
        BOOL isTurned = CGPDFPageGetRotationAngle(page) % 180 != 0;
        CGSize size = isTurned ? CGSizeMake(box.size.height, box.size.width) : box.size;
        // QUIRK: a small page is made larger. The paper is white.
        thumbnail = drawing(size, largest, YES, isIcon, contentRect, ^(CGContextRef context, CGRect rect) {
            CGContextSetRGBFillColor(context, 1, 1, 1, 1);
            CGContextFillRect(context, rect);
            CGContextClipToRect(context, rect);
            // CGPDFPageGetDrawingTransform does not enlarge a page.
            CGContextTranslateCTM(context, rect.origin.x, rect.origin.y);
            CGContextScaleCTM(context, rect.size.width / size.width, rect.size.height / size.height);
            CGContextConcatCTM(context, CGPDFPageGetDrawingTransform(page, kCGPDFCropBox, CGRectMake(0, 0, size.width, size.height), 0, false));
            CGContextDrawPDFPage(context, page);
        });
    }
    CGPDFDocumentRelease(document);
    return thumbnail;
}

CGImageRef _DarlingQLThumbnailCreate(NSURL *url, UTType *type, CGSize size, double scale, BOOL isIcon, CGRect *contentRect)
{
    CGSize largest = CGSizeMake(size.width * scale, size.height * scale);
    if (![url isFileURL] || !(largest.width > 0 && largest.height > 0))
        return NULL;
    // QUIRK: the type comes from the name alone. An image without an extension has no thumbnail.
    if (!type)
        type = [UTType typeWithFilenameExtension:[url pathExtension]];
    // Some damaged documents raise an exception while they are read or drawn.
    @try {
        if ([type conformsToType:UTTypeImage])
            return imageThumbnail(url, largest, isIcon, contentRect);
        if ([type conformsToType:UTTypePDF])
            return pageThumbnail(url, largest, isIcon, contentRect);
    } @catch (NSException *exception) {
        NSLog(@"no thumbnail of %@: %@", url, exception);
    }
    return NULL; // Not done yet: text, web pages, movies, and what plug-ins and extensions draw.
}

// An icon has no frame and no shadow, which macOS adds.
CGImageRef QLThumbnailImageCreate(CFAllocatorRef allocator, CFURLRef url, CGSize maxThumbnailSize, CFDictionaryRef options)
{
    NSNumber *scale = [(NSDictionary *)options objectForKey:(id)kQLThumbnailOptionScaleFactorKey];
    NSNumber *isIcon = [(NSDictionary *)options objectForKey:(id)kQLThumbnailOptionIconModeKey];
    return _DarlingQLThumbnailCreate((NSURL *)url, nil, maxThumbnailSize, scale ? [scale doubleValue] : 1.0, [isIcon boolValue], NULL);
}
