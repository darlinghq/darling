/* Copyright (C) 2026 Lubos Dolezel
 *
 * An attributed placeholder is drawn with the field's font and the placeholder
 * colour where it has none.  The expectations hold on macOS 26.7.3 (Mac
 * Catalyst).  No display needed. */
#import <UIKit/UIKit.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

typedef struct { int width, alpha; } Ink;

static Ink ink(UITextField *field)
{
	size_t width = 300, height = 40;
	unsigned char *pixels = calloc(width * height, 4);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(pixels, width, height, 8, width * 4, space,
						     kCGImageAlphaPremultipliedLast);
	CGContextTranslateCTM(context, 0, height);
	CGContextScaleCTM(context, 1, -1);
	[field layoutIfNeeded];
	[field.layer renderInContext:context];
	int left = width, right = -1;
	Ink found = { 0, 0 };
	for (size_t y = 0; y < height; y++)
		for (size_t x = 0; x < width; x++) {
			int alpha = pixels[(y * width + x) * 4 + 3];
			if (alpha <= 40)
				continue;
			left = MIN(left, (int)x);
			right = MAX(right, (int)x);
			found.alpha = MAX(found.alpha, alpha);
		}
	found.width = right - left;
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	free(pixels);
	return found;
}

static UITextField *field(void)
{
	UITextField *made = [[UITextField alloc] initWithFrame:CGRectMake(0, 0, 300, 20)];
	made.font = [UIFont systemFontOfSize:17];
	return made;
}

int main(void)
{
	@autoreleasepool {
		UITextField *plain = field(), *attributed = field(), *own = field();
		plain.placeholder = @"your phone number";
		attributed.attributedPlaceholder = [[NSAttributedString alloc] initWithString:plain.placeholder];
		own.attributedPlaceholder = [[NSAttributedString alloc] initWithString:plain.placeholder
			attributes:@{ NSFontAttributeName : [UIFont systemFontOfSize:11] }];
		Ink expected = ink(plain), drawn = ink(attributed), small = ink(own);
		CHECK(expected.width > 100);
		CHECK(abs(drawn.width - expected.width) <= 1);
		/* the placeholder colour, not opaque text */
		CHECK(expected.alpha < 128 && drawn.alpha < 128);
		CHECK(small.width < expected.width * 3 / 4);
	}
	puts("PASS");
	return 0;
}
