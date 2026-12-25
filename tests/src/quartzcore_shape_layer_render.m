// CFLAGS: -framework Foundation -framework QuartzCore -framework CoreGraphics
//
// -[CALayer renderInContext:] of a CAShapeLayer whose path is smaller than the layer's bounds draws the path at its
// own place and size, not stretched over the bounds.
// Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <QuartzCore/QuartzCore.h>
#include <stdio.h>

static int failures;

#define CHECK(condition) do { \
	if (!(condition)) { \
		printf("FAIL: line %d: %s\n", __LINE__, #condition); \
		failures++; \
	} \
} while (0)

int main(void)
{
	@autoreleasepool {
		static uint8_t pixels[100 * 100 * 4];
		CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
		CGContextRef context = CGBitmapContextCreate(pixels, 100, 100, 8, 400, space, kCGImageAlphaPremultipliedLast);
		CGColorRef red = CGColorCreateGenericRGB(1, 0, 0, 1);

		CAShapeLayer *layer = [CAShapeLayer layer];
		layer.bounds = CGRectMake(0, 0, 100, 100);
		CGMutablePathRef path = CGPathCreateMutable();
		CGPathAddRect(path, NULL, CGRectMake(40, 40, 20, 20));
		layer.path = path;
		layer.fillColor = red;
		[layer renderInContext: context];

		// The square is in the middle whichever way up the rows are.
#define ALPHA(x, y) pixels[(y) * 400 + (x) * 4 + 3]
		CHECK(ALPHA(50, 50) > 200);
		CHECK(ALPHA(42, 42) > 200);
		CHECK(ALPHA(57, 57) > 200);
		CHECK(ALPHA(30, 50) == 0);
		CHECK(ALPHA(70, 50) == 0);
		CHECK(ALPHA(50, 30) == 0);
		CHECK(ALPHA(50, 70) == 0);
		CHECK(ALPHA(5, 5) == 0);

		CGPathRelease(path);
		CGColorRelease(red);
		CGContextRelease(context);
		CGColorSpaceRelease(space);
	}
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
