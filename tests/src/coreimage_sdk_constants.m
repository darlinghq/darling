// CFLAGS: -framework Foundation -framework CoreImage
// Copyright (C) 2026 Darling developers
//
// CoreImage constants that apps import as dictionary keys: the scale and aspect ratio inputs of the scale filters,
// the filter category attribute and categories, the image colour space option and the context output option. A
// missing export is bound to an unmapped address by dyld, so using one crashes the app at the first read. Each
// constant is checked for being a non-empty NSString that differs from the others of its group.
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

int main(void)
{
	@autoreleasepool {
		checkGroup("input", @[ kCIInputScaleKey, kCIInputAspectRatioKey, kCIInputImageKey, kCIInputRadiusKey ]);
		checkGroup("category", @[ kCIAttributeFilterCategories, kCICategoryColorEffect, kCICategoryInterlaced,
			kCICategoryNonSquarePixels, kCICategoryStillImage, kCICategoryVideo ]);
		checkGroup("options", @[ kCIImageColorSpace, kCIContextOutputPremultiplied ]);
	}
	printf(g_failures ? "FAILED\n" : "OK\n");
	return g_failures ? 1 : 0;
}
