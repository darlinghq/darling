// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#import "IconFoundationInternal.h"
#import <ImageIO/ImageIO.h>
#include <libkern/OSByteOrder.h>
#include <float.h>
#include <math.h>
#include <string.h>

// The current bitmap representation observed through IFImage.data is a
// little-endian header followed by tightly packed premultiplied RGBA bytes.
struct BitmapHeader {
	uint32_t format, length, flags, scale;
	uint32_t width, height, minimumWidth, minimumHeight;
	uint32_t canvasWidth, canvasHeight, bitsPerPixel, opacity;
};
enum { BitmapFormat = 9, BytesPerPixel = 4 };
_Static_assert(sizeof(struct BitmapHeader) == 48, "Icon bitmap header size");

static uint32_t floatToLE(float value)
{
	uint32_t bits;
	memcpy(&bits, &value, sizeof(bits));
	return OSSwapHostToLittleInt32(bits);
}

static float floatFromLE(uint32_t value)
{
	uint32_t bits = OSSwapLittleToHostInt32(value);
	float result;
	memcpy(&result, &bits, sizeof(result));
	return result;
}

static BOOL parseBitmap(NSData *data, CGSize *size, CGFloat *scale)
{
	if (data.length < sizeof(struct BitmapHeader)) {
		return NO;
	}
	struct BitmapHeader header;
	[data getBytes:&header length:sizeof(header)];
	uint32_t ratio = OSSwapLittleToHostInt32(header.scale);
	const double width = (double)floatFromLE(header.width) * ratio;
	const double height = (double)floatFromLE(header.height) * ratio;
	if (OSSwapLittleToHostInt32(header.format) != BitmapFormat ||
	    OSSwapLittleToHostInt32(header.bitsPerPixel) != 8 * BytesPerPixel ||
	    OSSwapLittleToHostInt32(header.length) != data.length - sizeof(header) ||
	    !ratio || !(width >= 1 && height >= 1 && width <= UINT32_MAX && height <= UINT32_MAX)) {
		return NO;
	}
	const uint64_t rowCount = (uint64_t)round(height);
	const uint64_t rowBytes = (uint64_t)round(width) * BytesPerPixel;
	const uint64_t payload = data.length - sizeof(header);
	if (payload % rowCount || payload / rowCount != rowBytes) {
		return NO;
	}
	*size = CGSizeMake(round(width), round(height));
	*scale = ratio;
	return YES;
}

@implementation IFImage
@synthesize data = _data, uuid = _uuid, catalog = _catalog, pixelSize = _pixelSize;
@synthesize placeholder = _placeholder, largest = _largest;

- (instancetype)initWithCGImage:(CGImageRef)image scale:(CGFloat)scale
{
	return [self initWithCGImage:image scale:scale minimumSize:CGSizeZero placeholder:NO];
}

- (instancetype)initWithCGImage:(CGImageRef)image scale:(CGFloat)scale minimumSize:(CGSize)minimumSize placeholder:(BOOL)placeholder
{
	self = [super init];
	if (!self || !image || !(scale >= 1 && (double)scale <= UINT32_MAX) || floor(scale) != scale ||
	    !(minimumSize.width >= 0 && minimumSize.height >= 0 &&
	      minimumSize.width <= FLT_MAX && minimumSize.height <= FLT_MAX)) {
		return nil;
	}
	size_t width = CGImageGetWidth(image);
	size_t height = CGImageGetHeight(image);
	const size_t maximumPixels = (UINT32_MAX - sizeof(struct BitmapHeader)) / BytesPerPixel;
	if (!width || !height || width > maximumPixels / height) {
		return nil;
	}

	size_t bytesPerRow = width * BytesPerPixel;
	size_t length = bytesPerRow * height;
	NSMutableData *data = [NSMutableData dataWithLength:sizeof(struct BitmapHeader) + length];
	struct BitmapHeader header = {
		.format = OSSwapHostToLittleInt32(BitmapFormat),
		.length = OSSwapHostToLittleInt32((uint32_t)length),
		.scale = OSSwapHostToLittleInt32((uint32_t)scale),
		.width = floatToLE((double)width / scale), .height = floatToLE((double)height / scale),
		.minimumWidth = floatToLE(minimumSize.width), .minimumHeight = floatToLE(minimumSize.height),
		.canvasWidth = floatToLE((double)width / scale), .canvasHeight = floatToLE((double)height / scale),
		.bitsPerPixel = OSSwapHostToLittleInt32(8 * BytesPerPixel), .opacity = floatToLE(1),
	};
	memcpy(data.mutableBytes, &header, sizeof(header));
	CGColorSpaceRef colorSpace = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	if (!colorSpace) {
		return nil;
	}
	CGContextRef context = CGBitmapContextCreate((uint8_t *)data.mutableBytes + sizeof(header), width, height,
		8, bytesPerRow, colorSpace, kCGBitmapByteOrder32Big | kCGImageAlphaPremultipliedLast);
	CGColorSpaceRelease(colorSpace);
	if (!context) {
		return nil;
	}
	CGContextDrawImage(context, CGRectMake(0, 0, width, height), image);
	CGContextRelease(context);
	_data = [data copy];
	_uuid = [NSUUID UUID];
	_pixelSize = CGSizeMake(width, height);
	_scale = scale;
	_placeholder = placeholder;
	return self;
}

- (instancetype)initWithData:(NSData *)data uuid:(NSUUID *)uuid
{
	self = [super init];
	if (!self || !parseBitmap(data, &_pixelSize, &_scale)) {
		return nil;
	}
	_data = [data copy];
	_uuid = uuid;
	return self;
}

- (instancetype)initWithContentsOfURL:(NSURL *)url
{
	return [self initWithContentsOfURL:url scale:1];
}

- (instancetype)initWithContentsOfURL:(NSURL *)url scale:(CGFloat)scale
{
	if (!url.isFileURL) {
		return nil;
	}
	NSData *data = [NSData dataWithContentsOfURL:url];
	if (!data) {
		return nil;
	}
	CGSize size;
	CGFloat persistedScale;
	if (parseBitmap(data, &size, &persistedScale)) {
		return [self initWithData:data uuid:nil];
	}
	CGImageSourceRef source = CGImageSourceCreateWithData((__bridge CFDataRef)data, NULL);
	if (!source) {
		return nil;
	}
	CGImageRef image = CGImageSourceCreateImageAtIndex(source, 0, NULL);
	CFRelease(source);
	if (!image) {
		return nil;
	}
	self = [self initWithCGImage:image scale:scale];
	CGImageRelease(image);
	return self;
}

+ (instancetype)imageWithContentsOfURL:(NSURL *)url
{
	return [[self alloc] initWithContentsOfURL:url];
}

- (void)setData:(NSData *)data
{
	CGSize size;
	CGFloat scale;
	if (parseBitmap(data, &size, &scale)) {
		_data = [data copy];
		_pixelSize = size;
		_scale = scale;
	}
}

- (NSData *)bitmapData { return _data; }
- (CGFloat)darlingImageScale { return _scale; }
- (CGFloat)dimension { return _scale ? MAX(_pixelSize.width, _pixelSize.height) / _scale : 0; }

- (BOOL)writeToURL:(NSURL *)url
{
	return [_data writeToURL:url atomically:YES];
}
@end
