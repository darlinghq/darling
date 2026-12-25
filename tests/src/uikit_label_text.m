/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * UILabel: the documented defaults, attributed text (kept until the plain
 * text is set; setting the font applies to the whole string), shrinking a
 * single line (QUIRK: with no limit when minimumScaleFactor is 0), and drawing with a shadow.
 */
#import <UIKit/UIKit.h>
#include <math.h>
#include <stdio.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); return 1; } } while (0)

int main(void)
{
    @autoreleasepool {
        UILabel *label = [[UILabel alloc] initWithFrame:CGRectMake(0, 0, 100, 30)];
        CHECK(CGSizeEqualToSize(label.shadowOffset, CGSizeMake(0, -1)));
        CHECK(label.shadowColor == nil);
        CHECK(label.minimumScaleFactor == 0);
        CHECK(!label.adjustsFontSizeToFitWidth);

        UIFont *big = [UIFont systemFontOfSize:20];
        label.attributedText = [[NSAttributedString alloc] initWithString:@"attributed"
            attributes:@{ NSFontAttributeName : big, NSForegroundColorAttributeName : [UIColor redColor] }];
        CHECK([label.text isEqualToString:@"attributed"]);
        CHECK([[label.attributedText attribute:NSForegroundColorAttributeName atIndex:0 effectiveRange:NULL]
            isEqual:[UIColor redColor]]);
        label.font = [UIFont systemFontOfSize:12];
        CHECK([[label.attributedText attribute:NSFontAttributeName atIndex:0 effectiveRange:NULL]
            isEqual:[UIFont systemFontOfSize:12]]);
        label.text = @"plain";
        CHECK([label.attributedText.string isEqualToString:@"plain"]);
        CHECK([[label.attributedText attribute:NSForegroundColorAttributeName atIndex:0 effectiveRange:NULL] isEqual:label.textColor]);

        label.font = big;
        label.text = @"a line that is much wider than the label";
        CGRect bounds = CGRectMake(0, 0, 100, 40);
        CGFloat full = [label textRectForBounds:bounds limitedToNumberOfLines:1].size.height;
        label.adjustsFontSizeToFitWidth = YES;
        /* QUIRK: a factor of 0 shrinks without limit; a factor limits it. */
        CGFloat unlimited = [label textRectForBounds:bounds limitedToNumberOfLines:1].size.height;
        CHECK(unlimited < full);
        label.minimumScaleFactor = 0.9;
        CGFloat limited = [label textRectForBounds:bounds limitedToNumberOfLines:1].size.height;
        CHECK(limited > unlimited && limited < full);
        CHECK([UIFont systemFontSize] == 14);

        label.shadowColor = [UIColor blueColor];
        label.shadowOffset = CGSizeMake(0, 6);
        label.textColor = [UIColor redColor];
        label.text = @"MMMM";
        UIGraphicsImageRendererFormat *format = [UIGraphicsImageRendererFormat new];
        format.scale = 1;
        UIImage *image = [[[UIGraphicsImageRenderer alloc] initWithSize:bounds.size format:format]
            imageWithActions:^(UIGraphicsImageRendererContext *context) { [label drawTextInRect:bounds]; }];
        CGImageRef cg = image.CGImage;
        CHECK(cg != NULL);
        size_t width = CGImageGetWidth(cg), height = CGImageGetHeight(cg);
        uint8_t *pixels = calloc(width * height, 4);
        CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
        CGContextRef target = CGBitmapContextCreate(pixels, width, height, 8, width * 4, space,
            kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
        CGContextDrawImage(target, CGRectMake(0, 0, width, height), cg);
        int red = 0, blue = 0;
        for (size_t i = 0; i < width * height; i++) {
            const uint8_t *p = pixels + 4 * i;
            red += p[0] > 128 && p[2] < 80;
            blue += p[2] > 128 && p[0] < 80;
        }
        CHECK(red > 10);
        CHECK(blue > 10);
        CGContextRelease(target);
        CGColorSpaceRelease(space);
        free(pixels);
        printf("PASS\n");
        return 0;
    }
}
