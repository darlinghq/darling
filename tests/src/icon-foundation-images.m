// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

@interface IconTestImage : NSObject
- (instancetype)initWithCGImage:(CGImageRef)image scale:(CGFloat)scale;
- (instancetype)initWithData:(NSData *)data uuid:(NSUUID *)uuid;
- (NSData *)data;
- (CGSize)pixelSize;
@end

@interface IconTestBag : NSObject
- (instancetype)initWithImages:(NSArray *)images;
- (NSArray *)images;
- (NSArray *)imagesForScale:(CGFloat)scale;
- (id)imageForSize:(CGSize)size scale:(CGFloat)scale;
@end

@interface IconTestSpecification : NSObject
+ (instancetype)macosIconSpecification;
+ (instancetype)iosAppIconSpecification;
- (NSArray *)allImageSpecifications;
- (id)imageSpecificationForSize:(CGSize)size scale:(CGFloat)scale;
- (CGSize)size;
- (CGSize)minimumSize;
- (CGFloat)scale;
- (NSSet<NSString *> *)tags;
@end

static IconTestImage *makeImage(Class cls, size_t side)
{
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, side, side, 8, side * 4, space,
		kCGBitmapByteOrder32Big | kCGImageAlphaPremultipliedLast);
	CGColorSpaceRelease(space);
	if (!context) {
		return nil;
	}
	CGContextSetRGBFillColor(context, 1, 0, 0, 1);
	CGContextFillRect(context, CGRectMake(0, 0, side, side));
	CGImageRef bitmap = CGBitmapContextCreateImage(context);
	CGContextRelease(context);
	IconTestImage *image = [[cls alloc] initWithCGImage:bitmap scale:2];
	CGImageRelease(bitmap);
	return image;
}

int main(void)
{
	@autoreleasepool {
		if (!dlopen("/System/Library/PrivateFrameworks/IconFoundation.framework/Versions/A/IconFoundation", RTLD_NOW)) {
			fprintf(stderr, "%s\n", dlerror());
			return 1;
		}
		Class imageClass = NSClassFromString(@"IFImage");
		IconTestImage *small = makeImage(imageClass, 16);
		IconTestImage *big = makeImage(imageClass, 40);
		NSData *data = small.data;
		IconTestImage *decoded = [[imageClass alloc] initWithData:data uuid:nil];
		if (!small || !big || data.length != 48 + 16 * 16 * 4 ||
		    !decoded || !CGSizeEqualToSize(decoded.pixelSize, CGSizeMake(16, 16))) {
			fprintf(stderr, "Icon bitmap dimensions or round trip failed\n");
			return 1;
		}
		const uint8_t *bytes = data.bytes;
		if (bytes[0] != 9 || bytes[12] != 2 || bytes[48] != 255 || bytes[49] || bytes[50] || bytes[51] != 255) {
			fprintf(stderr, "Wrong icon bitmap header or pixel order\n");
			return 1;
		}
		Class bagClass = NSClassFromString(@"IFImageBag");
		IconTestBag *bag = [[bagClass alloc] initWithImages:@[small, big, small]];
		if (bag.images.count != 2 || [bag imagesForScale:3].count != 2 ||
		    [bag imageForSize:CGSizeMake(7, 7) scale:2] != small ||
		    [bag imageForSize:CGSizeMake(9, 9) scale:2] != big) {
			fprintf(stderr, "Icon image lookup failed\n");
			return 1;
		}
		Class specificationClass = NSClassFromString(@"IFIconSpecification");
		IconTestSpecification *mac = [specificationClass macosIconSpecification];
		IconTestSpecification *ios = [specificationClass iosAppIconSpecification];
		IconTestSpecification *entry = [mac imageSpecificationForSize:CGSizeMake(60, 60) scale:3];
		IconTestSpecification *iosHome = [ios imageSpecificationForSize:CGSizeMake(60, 60) scale:3];
		if (mac.allImageSpecifications.count != 14 || ios.allImageSpecifications.count != 36 ||
		    !CGSizeEqualToSize(entry.size, CGSizeMake(128, 128)) || entry.scale != 2 ||
		    !CGSizeEqualToSize(entry.minimumSize, CGSizeMake(33, 33)) ||
		    !CGSizeEqualToSize(iosHome.minimumSize, CGSizeMake(57, 57)) ||
		    ![iosHome.tags containsObject:@"IFImageSpecificationTagHomeScreen"]) {
			fprintf(stderr, "Icon specification selection failed\n");
			return 1;
		}
		puts("PASS: IconFoundation bitmap encoding, lookup, and icon specifications");
	}
	return 0;
}
