// Copyright (C) 2026 Lubos Dolezel
//
// Guest test: an image made with -[UIImage init] (UIImage() in Swift) is empty: it has no CGImage, a size of zero,
// scale 1 and the up orientation. The images derived from it (rendering mode, tint, resizable, orientation) are
// empty too, and drawing it or encoding it does nothing. initWithCGImage: with NULL still gives nil.
#import <UIKit/UIKit.h>
#include <stdio.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main(void)
{
	@autoreleasepool {
		UIImage *empty = [[UIImage alloc] init];
		CHECK(empty != nil);
		CHECK([empty CGImage] == NULL);
		CHECK(CGSizeEqualToSize([empty size], CGSizeZero));
		CHECK([empty scale] == 1);
		CHECK([empty imageOrientation] == UIImageOrientationUp);
		CHECK([UIImage new] != nil);

		UIImage *template = [empty imageWithRenderingMode:UIImageRenderingModeAlwaysTemplate];
		CHECK(template != nil && [template CGImage] == NULL);
		CHECK([template renderingMode] == UIImageRenderingModeAlwaysTemplate);
		UIImage *tinted = [empty imageWithTintColor:[UIColor redColor]];
		CHECK(tinted != nil && CGSizeEqualToSize([tinted size], CGSizeZero));
		UIImage *resizable = [empty resizableImageWithCapInsets:UIEdgeInsetsMake(1, 1, 1, 1)];
		CHECK(resizable != nil && [resizable CGImage] == NULL);
		UIImage *mirrored = [empty imageWithHorizontallyFlippedOrientation];
		CHECK(mirrored != nil && [mirrored CGImage] == NULL);

		CHECK(UIImagePNGRepresentation(empty) == nil);
		UIGraphicsBeginImageContextWithOptions(CGSizeMake(4, 4), NO, 1);
		[empty drawInRect:CGRectMake(0, 0, 4, 4)];
		UIGraphicsEndImageContext();

		UIImageView *view = [[UIImageView alloc] initWithImage:empty];
		CHECK([view image] == empty);
		CHECK(CGSizeEqualToSize([view intrinsicContentSize], CGSizeZero));

		CHECK([[UIImage alloc] initWithCGImage:NULL] == nil);
	}
	printf("OK: empty image\n");
	return 0;
}
