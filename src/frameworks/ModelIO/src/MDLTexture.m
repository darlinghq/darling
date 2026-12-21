/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <ModelIO/MDLTexture.h>
#import "MDLInternal.h"
#include <string.h>

#ifdef __LP64__
#import <CoreGraphics/CoreGraphics.h>
#import <ImageIO/ImageIO.h>
#endif

#ifdef __LP64__
@implementation MDLTexture {
    NSData *_data;
    BOOL _topLeftOrigin;
    NSString *_name;
    vector_int2 _dimensions;
    NSInteger _rowStride;
    NSUInteger _channelCount;
    MDLTextureChannelEncoding _channelEncoding;
    BOOL _isCube;
}

static NSUInteger BytesPerChannel(MDLTextureChannelEncoding encoding)
{
    switch (encoding)
    {
        case MDLTextureChannelEncodingUInt8: return 1;
        case MDLTextureChannelEncodingUInt16: case MDLTextureChannelEncodingFloat16: case MDLTextureChannelEncodingFloat16SR: return 2;
        case MDLTextureChannelEncodingUInt24: return 3;
        case MDLTextureChannelEncodingUInt32: case MDLTextureChannelEncodingFloat32: return 4;
    }
    return 0;
}

- (instancetype)initWithData:(NSData *)pixelData
               topLeftOrigin:(BOOL)topLeftOrigin
                        name:(NSString *)name
                  dimensions:(vector_int2)dimensions
                   rowStride:(NSInteger)rowStride
                channelCount:(NSUInteger)channelCount
             channelEncoding:(MDLTextureChannelEncoding)channelEncoding
                      isCube:(BOOL)isCube
{
    const NSUInteger channelBytes = BytesPerChannel(channelEncoding);
    if (pixelData == nil || dimensions.x <= 0 || dimensions.y <= 0 || channelCount == 0 || channelBytes == 0 ||
        rowStride < (NSInteger) (dimensions.x * channelCount * channelBytes) ||
        (isCube && dimensions.y != dimensions.x * 6) ||
        pixelData.length < (NSUInteger) rowStride * (NSUInteger) dimensions.y)
    {
        [self release];
        return nil;
    }
    if ((self = [super init]))
    {
        _data = [pixelData copy];
        _topLeftOrigin = topLeftOrigin;
        _name = [name copy];
        _dimensions = dimensions;
        _rowStride = rowStride;
        _channelCount = channelCount;
        _channelEncoding = channelEncoding;
        _isCube = isCube;
    }
    return self;
}

- (void)dealloc
{
    [_data release];
    [_name release];
    [super dealloc];
}

- (vector_int2)dimensions { return _dimensions; }
- (NSInteger)rowStride { return _rowStride; }
- (NSUInteger)channelCount { return _channelCount; }
- (NSUInteger)mipLevelCount { return 1; }
- (MDLTextureChannelEncoding)channelEncoding { return _channelEncoding; }
- (BOOL)isCube { return _isCube; }
- (BOOL)hasAlphaValues { return _channelCount == 4; }

- (NSString *)name
{
    return _name;
}

- (void)setName:(NSString *)name
{
    if (_name != name)
    {
        [_name release];
        _name = [name copy];
    }
}

// The rows of each image (the whole texture, or each face of a cube) in the opposite order
- (NSData *)flippedData
{
    const NSUInteger faceRows = _isCube ? (NSUInteger) _dimensions.x : (NSUInteger) _dimensions.y;
    const NSUInteger faces = _isCube ? 6 : 1;
    NSMutableData *flipped = [NSMutableData dataWithLength:(NSUInteger) _rowStride * (NSUInteger) _dimensions.y];
    const char *from = _data.bytes;
    char *to = flipped.mutableBytes;
    for (NSUInteger face = 0; face < faces; face++)
    {
        for (NSUInteger row = 0; row < faceRows; row++)
        {
            memcpy(to + (face * faceRows + row) * (NSUInteger) _rowStride,
                   from + (face * faceRows + (faceRows - 1 - row)) * (NSUInteger) _rowStride, (NSUInteger) _rowStride);
        }
    }
    return flipped;
}

- (NSData *)texelDataWithTopLeftOrigin
{
    return _topLeftOrigin ? _data : [self flippedData];
}

- (NSData *)texelDataWithBottomLeftOrigin
{
    return _topLeftOrigin ? [self flippedData] : _data;
}

// An image file as 8-bit RGBA texels, from the file named in the bundle (the extensions are tried in turn)
static NSData *RGBATexelsOfImageNamed(NSString *name, NSBundle *bundle, int *width, int *height)
{
    static NSString *const extensions[] = { @"png", @"jpg", @"jpeg", @"tiff", @"tif", @"bmp", @"gif" };
    NSURL *url = nil;
    if ([name pathExtension].length != 0)
        url = [bundle URLForResource:[name stringByDeletingPathExtension] withExtension:[name pathExtension]];
    for (size_t i = 0; url == nil && i < sizeof extensions / sizeof *extensions; i++)
        url = [bundle URLForResource:name withExtension:extensions[i]];
    if (url == nil)
        return nil;

    CGImageSourceRef source = CGImageSourceCreateWithURL((CFURLRef) url, NULL);
    CGImageRef image = source != NULL && CGImageSourceGetCount(source) > 0 ? CGImageSourceCreateImageAtIndex(source, 0, NULL) : NULL;
    if (source != NULL)
        CFRelease(source);
    if (image == NULL)
        return nil;

    const size_t w = CGImageGetWidth(image), h = CGImageGetHeight(image);
    NSMutableData *texels = nil;
    if (w != 0 && h != 0)
    {
        // BGRA premultiplied is the one layout the drawing code renders into natively; the bytes are then put in RGBA order
        CGColorSpaceRef colorSpace = CGColorSpaceCreateDeviceRGB();
        CGContextRef context = CGBitmapContextCreate(NULL, w, h, 8, 0, colorSpace, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
        CGColorSpaceRelease(colorSpace);
        if (context != NULL)
        {
            CGContextDrawImage(context, CGRectMake(0, 0, w, h), image);
            const uint8_t *pixels = CGBitmapContextGetData(context);
            const size_t stride = CGBitmapContextGetBytesPerRow(context);
            texels = [NSMutableData dataWithLength:w * h * 4];
            uint8_t *out = texels.mutableBytes;
            for (size_t y = 0; y < h; y++)
            {
                for (size_t x = 0; x < w; x++)
                {
                    const uint8_t *p = pixels + y * stride + x * 4;
                    uint8_t *q = out + (y * w + x) * 4;
                    q[0] = p[2]; q[1] = p[1]; q[2] = p[0]; q[3] = p[3];
                }
            }
            CGContextRelease(context);
        }
    }
    CGImageRelease(image);
    *width = (int) w;
    *height = (int) h;
    return texels;
}

+ (instancetype)textureNamed:(NSString *)name
{
    return [self textureNamed:name bundle:nil];
}

+ (instancetype)textureNamed:(NSString *)name bundle:(NSBundle *)bundle
{
    int width = 0, height = 0;
    NSData *texels = name != nil ? RGBATexelsOfImageNamed(name, bundle ?: [NSBundle mainBundle], &width, &height) : nil;
    if (texels == nil)
        return nil;
    return [[[MDLTexture alloc] initWithData:texels topLeftOrigin:YES name:name dimensions:(vector_int2){ width, height }
                                   rowStride:width * 4 channelCount:4 channelEncoding:MDLTextureChannelEncodingUInt8 isCube:NO] autorelease];
}

+ (instancetype)textureCubeWithImagesNamed:(NSArray<NSString *> *)names
{
    return [self textureCubeWithImagesNamed:names bundle:nil];
}

+ (instancetype)textureCubeWithImagesNamed:(NSArray<NSString *> *)names bundle:(NSBundle *)bundle
{
    NSBundle *searched = bundle ?: [NSBundle mainBundle];
    if (names.count == 1)
    {
        // One image holds the six faces one under the other
        int width = 0, height = 0;
        NSData *texels = RGBATexelsOfImageNamed(names[0], searched, &width, &height);
        if (texels == nil || height != width * 6)
            return nil;
        return [[[MDLTexture alloc] initWithData:texels topLeftOrigin:YES name:names[0] dimensions:(vector_int2){ width, height }
                                       rowStride:width * 4 channelCount:4 channelEncoding:MDLTextureChannelEncodingUInt8 isCube:YES] autorelease];
    }
    if (names.count != 6)
        return nil;

    // Six square images of one size
    NSMutableData *all = [NSMutableData data];
    int size = 0;
    for (NSString *name in names)
    {
        int width = 0, height = 0;
        NSData *texels = RGBATexelsOfImageNamed(name, searched, &width, &height);
        if (texels == nil || width != height || (size != 0 && width != size))
            return nil;
        size = width;
        [all appendData:texels];
    }
    return [[[MDLTexture alloc] initWithData:all topLeftOrigin:YES name:names[0] dimensions:(vector_int2){ size, size * 6 }
                                   rowStride:size * 4 channelCount:4 channelEncoding:MDLTextureChannelEncodingUInt8 isCube:YES] autorelease];
}

MDL_STUB_FORWARDING

@end

#else

@implementation MDLTexture

MDL_STUB_FORWARDING

@end

#endif
