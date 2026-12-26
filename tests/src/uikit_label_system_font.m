/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * UILabel with the system font: the height of its lines (QUIRK, see -[NSFont _systemStringLineHeight]: black box on
 * macOS 26.7.3 and 27.3), and nothing cut off or left behind where the face that stands in for the system font
 * reaches further below the baseline than the reported descent.
 */
#import <UIKit/UIKit.h>
#include <math.h>
#include <stdio.h>

#define CHECK(condition, ...) do { if (!(condition)) { fprintf(stderr, "FAIL line %d: ", __LINE__); \
    fprintf(stderr, __VA_ARGS__); fprintf(stderr, "\n"); failures++; } } while (0)

enum { W = 96, H = 160, TOP = 40 };
static uint8_t pixels[W * H * 4];
static int failures;

/* The last row with ink of the white box as its layers composite, counted from row TOP of it; -1000 for none. */
static int lastInk(UIView *box)
{
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef c = CGBitmapContextCreate(pixels, W, H, 8, W * 4, space,
        kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    CGColorSpaceRelease(space);
    CGContextSetRGBFillColor(c, 1, 1, 1, 1);
    CGContextFillRect(c, CGRectMake(0, 0, W, H));
    CGContextTranslateCTM(c, 0, H);
    CGContextScaleCTM(c, 1, -1);
    [box.layer renderInContext:c];
    CGContextRelease(c);
    for (int row = H - 1; row >= 0; row--)
        for (int x = 0; x < W; x++)
            if (pixels[(row * W + x) * 4] <= 191)
                return row - TOP;
    return -1000;
}

static int show(UIView *box, UILabel *label, NSString *text, CGRect frame)
{
    label.text = text;
    label.frame = frame;
    [label setNeedsDisplay];
    [box layoutIfNeeded];
    [label.layer displayIfNeeded];
    return lastInk(box);
}

int main(void)
{
    @autoreleasepool {
        UILabel *label = [[UILabel alloc] initWithFrame:CGRectZero];
        label.textColor = [UIColor blackColor];
        CGFloat sizes[] = { 11, 14, 15, 17, 36 };
        CGFloat heights[] = { 14, 17, 19, 20, 43 };
        for (int i = 0; i < 5; i++) {
            label.font = [UIFont systemFontOfSize:sizes[i]];
            label.numberOfLines = 0;
            label.text = @"Hpg";
            CGFloat one = [label sizeThatFits:CGSizeMake(1000, 1000)].height;
            label.text = @"Hpg\nHpg\nHpg\nHpg\nHpg";
            CGFloat five = [label sizeThatFits:CGSizeMake(1000, 1000)].height;
            CHECK(one == heights[i] && five == 5 * heights[i], "%g: one line %g, five %g, expected %g", sizes[i],
                  (double)one, (double)five, (double)heights[i]);
        }

        UIView *box = [[UIView alloc] initWithFrame:CGRectMake(0, 0, W, H)];
        [box addSubview:label];
        label.numberOfLines = 1;
        for (int size = 9; size <= 36; size++) {
            label.font = [UIFont systemFontOfSize:size];
            label.text = @"gpy";
            CGFloat h = [label sizeThatFits:CGSizeMake(1000, 1000)].height;
            int natural = show(box, label, @"gpy", CGRectMake(0, TOP, W, h));
            /* A taller label centres the text 8 points lower: the whole ink. */
            int whole = show(box, label, @"gpy", CGRectMake(0, TOP, W, h + 16)) - 8;
            CHECK(natural == whole, "%d pt: last row %d, whole text %d", size, natural, whole);

            /* Nothing below the bounds is left when the descenders go. */
            show(box, label, @"gpy", CGRectMake(0, TOP, W, h));
            int after = show(box, label, @"a", CGRectMake(0, TOP, W, h));
            CHECK(after < h, "%d pt: ink on row %d below a label %g high after the text changed", size, after, (double)h);

            /* A label told to clip, or too small for its text, clips as before. */
            label.clipsToBounds = YES;
            int clipped = show(box, label, @"gpy", CGRectMake(0, TOP, W, h));
            CHECK(clipped < h, "%d pt: a clipping label inked row %d of %g", size, clipped, (double)h);
            label.clipsToBounds = NO;
            CGFloat small = floor(h / 2);
            int squeezed = show(box, label, @"gpy", CGRectMake(0, TOP, W, small));
            CHECK(squeezed < small, "%d pt: a small label inked row %d of %g", size, squeezed, (double)small);
        }
    }
    if (failures != 0) {
        fprintf(stderr, "FAIL: %d checks\n", failures);
        return 1;
    }
    printf("PASS\n");
    return 0;
}
