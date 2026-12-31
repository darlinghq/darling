/* Copyright (C) 2026 Lubos Dolezel
 *
 * NSString drawing reaches the current UIKit context. */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

/* Red pixels in the upper and lower halves of a 100x60 bitmap. */
static void countInk(const unsigned char *pixels, int *upper, int *lower)
{
	*upper = *lower = 0;
	for (int y = 0; y < 60; y++)
		for (int x = 0; x < 100; x++) {
			const unsigned char *p = pixels + 4 * (100 * y + x);
			if (p[0] > 128 && p[1] < 100)
				(*(y < 30 ? upper : lower))++;
		}
}

int main(void)
{
	@autoreleasepool {
		CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
		static unsigned char pixels[100 * 60 * 4];
		CGContextRef context = CGBitmapContextCreate(pixels, 100, 60, 8, 400, space,
							     kCGImageAlphaPremultipliedLast);
		/* A UIKit context has its origin at the top left. */
		CGContextTranslateCTM(context, 0, 60);
		CGContextScaleCTM(context, 1, -1);
		NSDictionary *attributes = @{ NSFontAttributeName : [UIFont systemFontOfSize:17],
					      NSForegroundColorAttributeName : [UIColor redColor] };
		CGSize size = [@"Hello" sizeWithAttributes:attributes];
		CHECK(size.width > 20 && size.width < 60 && size.height > 14 && size.height < 30);
		UIGraphicsPushContext(context);
		[@"Hello" drawInRect:CGRectMake(0, 0, 100, 25) withAttributes:attributes];
		UIGraphicsPopContext();
		int upper, lower;
		countInk(pixels, &upper, &lower);
		CHECK(upper > 20 && lower == 0);

		CGContextClearRect(context, CGRectMake(0, 0, 100, 60));
		UITextField *field = [[UITextField alloc] initWithFrame:CGRectMake(0, 0, 100, 25)];
		field.text = @"Hello";
		field.textColor = [UIColor redColor];
		UIGraphicsPushContext(context);
		[field layoutIfNeeded];
		[field.layer renderInContext:context];
		UIGraphicsPopContext();
		countInk(pixels, &upper, &lower);
		CHECK(upper > 20 && lower == 0);
		CGContextRelease(context);
		CGColorSpaceRelease(space);
	}
	puts("PASS");
	return 0;
}
