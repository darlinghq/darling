/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * A view inserted below the other subviews of a text field, as a background, doesn't cover the placeholder or the text.
 */
#import <UIKit/UIKit.h>
#include <stdio.h>
#include <stdlib.h>

/* The number of dark pixels in what the field shows. */
static long Dark(UITextField *field)
{
	CGSize size = field.bounds.size;
	UIGraphicsBeginImageContextWithOptions(size, YES, 1);
	[UIColor.whiteColor setFill];
	UIRectFill(CGRectMake(0, 0, size.width, size.height));
	[field layoutIfNeeded];
	[field.layer renderInContext:UIGraphicsGetCurrentContext()];
	NS_VALID_UNTIL_END_OF_SCOPE UIImage *picture = UIGraphicsGetImageFromCurrentImageContext();
	CGImageRef image = picture.CGImage;
	size_t width = CGImageGetWidth(image), height = CGImageGetHeight(image);
	unsigned char *pixels = calloc(width * height, 4);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(pixels, width, height, 8, width * 4, space, kCGImageAlphaPremultipliedLast);
	CGContextDrawImage(context, CGRectMake(0, 0, width, height), image);
	long dark = 0;
	for (size_t i = 0; i < width * height; ++i)
		dark += pixels[i * 4] < 235;
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	free(pixels);
	UIGraphicsEndImageContext();
	return dark;
}

static UITextField *Field(BOOL background)
{
	UITextField *field = [[UITextField alloc] initWithFrame:CGRectMake(0, 0, 200, 36)];
	field.textColor = UIColor.blackColor;
	if (background) {
		UIView *view = [[UIView alloc] initWithFrame:field.bounds];
		view.backgroundColor = UIColor.whiteColor;
		[field insertSubview:view atIndex:0];
	}
	return field;
}

int main(void)
{
	int failures = 0;
	@autoreleasepool {
		for (int text = 0; text < 2; ++text) {
			long dark[2];
			for (int background = 0; background < 2; ++background) {
				UITextField *field = Field(background);
				if (text)
					field.text = @"Written";
				else
					field.placeholder = @"Search";
				dark[background] = Dark(field);
			}
			printf("%s: %ld dark pixels, %ld with a background view\n", text ? "text" : "placeholder", dark[0], dark[1]);
			if (dark[0] == 0 || dark[1] != dark[0]) {
				printf("FAIL\n");
				++failures;
			}
		}
	}
	printf(failures ? "FAILED\n" : "PASS\n");
	return failures != 0;
}
