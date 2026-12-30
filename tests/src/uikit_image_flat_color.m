// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Private -[UIImage _flatImageWithColor:] method:
// selector registration, subclass inheritance, encoding, IMP image origin,
// solid-color pixel replacement preserving alpha coverage/scale/orientation,
// nil color safety, and empty UIImage handling.

#import <UIKit/UIKit.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@interface UIImage (TestFlatImageWithColor)
- (nullable UIImage *)_flatImageWithColor:(nullable UIColor *)color;
@end

@interface TestImageSubclass : UIImage
@end

@implementation TestImageSubclass
@end

static int failures = 0;

static void expect(int cond, const char *what)
{
	printf("%s: %s\n", cond ? "ok" : "FAIL", what);
	if (!cond) failures++;
}

static int readPixels2x2(CGImageRef img, unsigned char out[16])
{
	memset(out, 0, 16);
	if (img == NULL)
		return 0;
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef ctx = CGBitmapContextCreate(out, 2, 2, 8, 8, space, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
	CGColorSpaceRelease(space);
	if (ctx == NULL)
		return 0;
	CGContextDrawImage(ctx, CGRectMake(0, 0, 2, 2), img);
	CGContextRelease(ctx);
	return 1;
}

int main(void)
{
	@autoreleasepool {
		SEL sel = @selector(_flatImageWithColor:);
		expect([UIImage instancesRespondToSelector:sel], "UIImage responds to _flatImageWithColor:");
		expect([TestImageSubclass instancesRespondToSelector:sel], "subclass inherits _flatImageWithColor:");

		Method m = class_getInstanceMethod([UIImage class], sel);
		expect(m != NULL, "instance method registered");
		if (m) {
			char ret[16] = {0};
			method_getReturnType(m, ret, sizeof(ret));
			expect(strcmp(ret, @encode(id)) == 0, "returns id");
			expect(method_getNumberOfArguments(m) == 3, "takes 1 explicit arg");

			Method ref = class_getInstanceMethod([UIImage class], @selector(imageWithTintColor:));
			Dl_info mInfo = {0}, refInfo = {0};
			expect(ref != NULL
				&& dladdr((const void *)method_getImplementation(m), &mInfo) != 0
				&& dladdr((const void *)method_getImplementation(ref), &refInfo) != 0
				&& mInfo.dli_fbase == refInfo.dli_fbase,
				"_flatImageWithColor: IMP originates in same image as imageWithTintColor:");
		}

		if ([UIImage instancesRespondToSelector:sel]) {
			// Build a 2x2 RGBA bitmap: (0,0)=opaque blue, (1,0)=transparent, row 1=opaque white.
			unsigned char srcData[16] = {
				0, 0, 255, 255,   0, 0, 0, 0,
				255, 255, 255, 255,  255, 255, 255, 255,
			};
			CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
			CGContextRef ctx = CGBitmapContextCreate(srcData, 2, 2, 8, 8, space, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
			CGColorSpaceRelease(space);
			CGImageRef cgSrc = ctx != NULL ? CGBitmapContextCreateImage(ctx) : NULL;
			if (ctx != NULL)
				CGContextRelease(ctx);
			expect(cgSrc != NULL, "created source 2x2 CGImage");

			if (cgSrc != NULL) {
				UIImage *src = [UIImage imageWithCGImage:cgSrc scale:2.0 orientation:UIImageOrientationRight];
				CGImageRelease(cgSrc);

				UIImage *flat = [src _flatImageWithColor:[UIColor redColor]];
				expect(flat != nil && flat != src, "returns distinct non-nil tinted UIImage");
				expect([flat CGImage] != NULL, "tinted image has CGImage");
				expect(flat.scale == 2.0, "preserves scale");
				expect(flat.imageOrientation == UIImageOrientationRight, "preserves orientation");
				expect(flat.renderingMode == UIImageRenderingModeAlwaysOriginal, "uses AlwaysOriginal rendering mode");

				unsigned char out[16];
				expect(readPixels2x2([flat CGImage], out), "reads tinted pixels");
				// Pixel (0,0): opaque blue -> opaque red
				expect(out[0] > 200 && out[1] < 50 && out[2] < 50 && out[3] > 200, "opaque pixel recolored to red");
				// Pixel (1,0): transparent -> stays transparent
				expect(out[7] == 0, "transparent pixel stays transparent");

				UIImage *dynFlat = [src _flatImageWithColor:[UIColor systemGray2Color]];
				expect(dynFlat != nil && [dynFlat CGImage] != NULL, "dynamic color returns tinted UIImage");
				expect(readPixels2x2([dynFlat CGImage], out), "reads dynamic-color tinted pixels");
				expect(out[0] > 80 && out[1] > 80 && out[2] > 80 && out[3] > 200 && out[7] == 0,
					"dynamic color recolors opaque pixel to gray and keeps transparency");

				UIImage *nilTinted = [src _flatImageWithColor:nil];
				expect(nilTinted != nil && [nilTinted CGImage] != NULL, "nil color returns valid UIImage");
				expect(readPixels2x2([nilTinted CGImage], out), "reads nil-color pixels");
				expect(out[0] < 50 && out[2] > 200 && out[3] > 200 && out[7] == 0,
					"nil color preserves original pixels");
			}

			UIImage *empty = [[UIImage alloc] init];
			UIImage *emptyRed = [empty _flatImageWithColor:[UIColor redColor]];
			UIImage *emptyNil = [empty _flatImageWithColor:nil];
			expect(emptyRed != nil && [emptyRed CGImage] == NULL, "empty image with color returns non-nil empty UIImage");
			expect(emptyNil != nil && [emptyNil CGImage] == NULL, "empty image with nil color returns non-nil empty UIImage");
		}

		printf("%s\n", failures == 0 ? "PASS" : "FAILED");
		fflush(stdout);
		return failures == 0 ? 0 : 1;
	}
}
