// CFLAGS: -framework Foundation -framework CoreImage
// Copyright (C) 2026 Darling developers
//
// CoreImage constants that apps import as dictionary keys: the scale and aspect ratio inputs of the scale filters,
// the filter category attribute and categories, the image colour space option and the context output option. A
// missing export is bound to an unmapped address by dyld, so using one crashes the app at the first read. Each
// constant is checked for being a non-empty NSString that differs from the others of its group, and the
// 10 macOS 26.1 (Build 25B78) probed constants are verified against their observed string values.
// Prints OK, or the failures with a non-zero exit status.
#import <CoreImage/CoreImage.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static int g_failures = 0;

static void checkGroup(const char *group, NSArray<NSString *> *values)
{
	for (NSUInteger i = 0; i < values.count; i++) {
		NSString *v = values[i];
		if (![v isKindOfClass:[NSString class]] || [v length] == 0) {
			printf("FAIL: %s constant %lu is nil, not an NSString or empty\n", group, (unsigned long)i);
			g_failures++;
			continue;
		}
		for (NSUInteger j = 0; j < i; j++)
			if ([values[j] isKindOfClass:[NSString class]] && [v isEqualToString:values[j]]) {
				printf("FAIL: %s constants %lu and %lu are both '%s'\n", group, (unsigned long)j, (unsigned long)i, [v UTF8String]);
				g_failures++;
			}
	}
}

static void checkValue(const char *name, NSString *actual, NSString *expected)
{
	if (![actual isKindOfClass:[NSString class]] || ![actual isEqualToString:expected]) {
		printf("FAIL: %s is '%s' (expected '%s')\n", name,
			actual ? [[actual description] UTF8String] : "(null)", [expected UTF8String]);
		g_failures++;
	}
}

#define CHECK_VAL(sym, exp) checkValue(#sym, sym, exp)

int main(void)
{
	@autoreleasepool {
		checkGroup("input", @[ kCIInputScaleKey, kCIInputAspectRatioKey, kCIInputImageKey, kCIInputRadiusKey ]);
		checkGroup("category", @[ kCIAttributeFilterCategories, kCICategoryColorEffect, kCICategoryInterlaced,
			kCICategoryNonSquarePixels, kCICategoryStillImage, kCICategoryVideo ]);
		checkGroup("options", @[ kCIImageColorSpace, kCIContextOutputPremultiplied ]);

		// Exact string values observed on macOS 26.1 (Build 25B78).
		CHECK_VAL(kCIInputScaleKey, @"inputScale");
		CHECK_VAL(kCIInputAspectRatioKey, @"inputAspectRatio");
		CHECK_VAL(kCIAttributeFilterCategories, @"CIAttributeFilterCategories");
		CHECK_VAL(kCICategoryColorEffect, @"CICategoryColorEffect");
		CHECK_VAL(kCICategoryInterlaced, @"CICategoryInterlaced");
		CHECK_VAL(kCICategoryNonSquarePixels, @"CICategoryNonSquarePixels");
		CHECK_VAL(kCICategoryStillImage, @"CICategoryStillImage");
		CHECK_VAL(kCICategoryVideo, @"CICategoryVideo");
		CHECK_VAL(kCIImageColorSpace, @"CIImageColorSpace");
		CHECK_VAL(kCIContextOutputPremultiplied, @"output_premultiplied");
	}
	printf(g_failures ? "FAILED\n" : "OK\n");
	return g_failures ? 1 : 0;
}
