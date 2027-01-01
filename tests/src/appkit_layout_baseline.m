/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The baseline of a line of the system font is at its ascender rounded to the nearest point, both as
 * -[NSLayoutManager defaultBaselineOffsetForFont:] reports it and where the layout manager puts the glyphs.
 * Measured on macOS 10.14.4 and 26.7.3, sizes 6 to 36.
 */
#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        int failures = 0;
        for (int size = 6; size <= 36; size++) {
            NSFont *font = [NSFont systemFontOfSize: size];
            NSTextStorage *storage = [[NSTextStorage alloc] initWithString: @"H"
                                                                attributes: @{ NSFontAttributeName : font }];
            NSLayoutManager *manager = [[NSLayoutManager alloc] init];
            NSTextContainer *container = [[NSTextContainer alloc] initWithContainerSize: NSMakeSize(1000, 1000)];
            [manager addTextContainer: container];
            [storage addLayoutManager: manager];
            [manager ensureLayoutForTextContainer: container];

            CGFloat expected = floor([font ascender] + 0.5);
            CGFloat offset = [manager defaultBaselineOffsetForFont: font];
            CGFloat placed = [manager locationForGlyphAtIndex: 0].y;
            if (offset != expected || placed != expected) {
                fprintf(stderr, "FAIL %d pt: default %g, placed %g, expected %g\n", size, offset, placed, expected);
                failures++;
            }
            [container release];
            [manager release];
            [storage release];
        }
        printf("%s\n", failures ? "FAIL" : "PASS");
        return failures != 0;
    }
}
