/* Copyright (C) 2026 Lubos Dolezel
 *
 * -[CALayer renderInContext:] of views that are in no window draws them upright.
 * The expectations hold on macOS 26.7.3 (Mac Catalyst).  No display needed. */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

/* Draws a bar at the top left of itself. */
@interface Corner : UIView
@end

@implementation Corner
- (void)drawRect:(CGRect)rect
{
	[UIColor.blackColor setFill];
	UIRectFill(CGRectMake(0, 0, 10, 5));
}
@end

typedef struct { int top, bottom, widest; } Ink;

/* The rows of a 40 by 40 rendering of the view that have ink. */
static Ink render(UIView *view)
{
	UIGraphicsBeginImageContextWithOptions(CGSizeMake(40, 40), NO, 1);
	[view.layer renderInContext:UIGraphicsGetCurrentContext()];
	UIImage *image = UIGraphicsGetImageFromCurrentImageContext();
	UIGraphicsEndImageContext();

	unsigned char pixels[40 * 40 * 4] = { 0 };
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(pixels, 40, 40, 8, 160, space, kCGImageAlphaPremultipliedLast);
	CGContextDrawImage(context, CGRectMake(0, 0, 40, 40), image.CGImage);
	Ink ink = { 40, -1, -1 };
	int most = 0;
	for (int y = 0; y < 40; y++) {
		int count = 0;
		for (int x = 0; x < 40; x++)
			count += pixels[(y * 40 + x) * 4 + 3] > 60;
		if (count == 0)
			continue;
		ink.top = MIN(ink.top, y);
		ink.bottom = y;
		if (count > most) {
			most = count;
			ink.widest = y;
		}
	}
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	return ink;
}

static Corner *corner(CGRect frame)
{
	Corner *view = [[Corner alloc] initWithFrame:frame];
	view.opaque = NO;
	return view;
}

int main(void)
{
	@autoreleasepool {
		Ink ink = render(corner(CGRectMake(0, 0, 40, 40)));
		CHECK(ink.top == 0 && ink.bottom == 4);

		UIView *box = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 40, 40)];
		[box addSubview:corner(CGRectMake(5, 20, 20, 10))];
		ink = render(box);
		CHECK(ink.top == 20 && ink.bottom == 24);

		/* the foot of the L is at the bottom */
		UILabel *label = [[UILabel alloc] initWithFrame:CGRectMake(0, 0, 40, 40)];
		label.font = [UIFont systemFontOfSize:30];
		label.text = @"L";
		label.textColor = UIColor.blackColor;
		ink = render(label);
		CHECK(ink.widest > (ink.top + ink.bottom) / 2);

		UIGraphicsBeginImageContextWithOptions(CGSizeMake(40, 40), NO, 1);
		[UIColor.blackColor setFill];
		UIRectFill(CGRectMake(0, 0, 30, 10));
		UIImageView *picture = [[UIImageView alloc] initWithImage:UIGraphicsGetImageFromCurrentImageContext()];
		UIGraphicsEndImageContext();
		picture.frame = CGRectMake(0, 0, 40, 40);
		ink = render(picture);
		CHECK(ink.top == 0 && ink.bottom == 9);
	}
	puts("PASS");
	return 0;
}
