// Copyright (C) 2026 Lubos Dolezel
// CFLAGS: -framework AppKit
//
// Where the text after a tab goes, as NSTextTab documents it: a right tab stop has the end of the text, a center one its middle,
// a decimal one the end of what is before the first column terminator. The text is what is up to the next tab or line end.
#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

static int failures;

static NSTextTab *tab(NSTextTabType type, CGFloat location) {
    return [[[NSTextTab alloc] initWithType: type location: location] autorelease];
}

// Courier 10 has glyphs 6 points wide, Courier 20 12 points. `big` gets the second.
static void expect(const char *what, NSString *text, NSArray *tabs, CGFloat padding, NSRange big, NSUInteger index, CGFloat x) {
    NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
    [style setTabStops: tabs];
    NSDictionary *attributes = [NSDictionary dictionaryWithObjectsAndKeys: [NSFont fontWithName: @"Courier" size: 10],
            NSFontAttributeName, style, NSParagraphStyleAttributeName, nil];
    NSTextStorage *storage = [[[NSTextStorage alloc] initWithString: text attributes: attributes] autorelease];
    if (big.length)
        [storage addAttribute: NSFontAttributeName value: [NSFont fontWithName: @"Courier" size: 20] range: big];
    NSLayoutManager *manager = [[[NSLayoutManager alloc] init] autorelease];
    NSTextContainer *container = [[[NSTextContainer alloc] initWithContainerSize: NSMakeSize(300, 1000)] autorelease];
    [container setLineFragmentPadding: padding];
    [manager addTextContainer: container];
    [storage addLayoutManager: manager];
    [manager glyphRangeForTextContainer: container];
    NSRect line = [manager lineFragmentRectForGlyphAtIndex: index effectiveRange: NULL];
    CGFloat found = line.origin.x + [manager locationForGlyphAtIndex: index].x;
    if (fabs(found - x) > 0.5 || line.origin.y > 1) {
        failures++;
        printf("FAIL %s: character %lu at %.2f in the line at %.0f, expected %.2f in the first line\n", what,
               (unsigned long) index, found, line.origin.y, x);
    }
}

int main(void) {
    @autoreleasepool {
        NSRange none = NSMakeRange(0, 0);
        NSArray *left = [NSArray arrayWithObject: tab(NSLeftTabStopType, 200)];
        NSArray *right = [NSArray arrayWithObject: tab(NSRightTabStopType, 200)];
        NSArray *center = [NSArray arrayWithObject: tab(NSCenterTabStopType, 200)];
        NSCharacterSet *point = [NSCharacterSet characterSetWithCharactersInString: @"."];
        NSDictionary *options = [NSDictionary dictionaryWithObject: point forKey: NSTabColumnTerminatorsAttributeName];
        NSArray *decimal = [NSArray arrayWithObject: [[[NSTextTab alloc] initWithTextAlignment: NSTextAlignmentNatural
                                                                                      location: 200
                                                                                       options: options] autorelease]];

        expect("left", @"ab\tcdef", left, 0, none, 3, 200);
        expect("right", @"ab\tcdef", right, 0, none, 3, 176);
        expect("center", @"ab\tcdef", center, 0, none, 3, 188);
        expect("decimal", @"ab\t12.345", decimal, 0, none, 3, 188);
        expect("decimal without a point", @"ab\t12", decimal, 0, none, 3, 188);
        expect("right, with padding", @"ab\tcdef", right, 5, none, 3, 181);
        expect("right, two fonts", @"ab\tcdef", right, 0, NSMakeRange(5, 2), 3, 164);
        expect("right, up to the end of the line", @"ab\tcd\nefgh", right, 0, none, 3, 188);
        expect("right at the edge of the container", @"ab\tcdef",
               [NSArray arrayWithObject: tab(NSRightTabStopType, 300)], 0, none, 3, 276);

        NSArray *two = [NSArray arrayWithObjects: tab(NSCenterTabStopType, 100), tab(NSRightTabStopType, 200), nil];
        expect("the first of two", @"ab\tcd\tef", two, 0, none, 3, 94);
        expect("the second of two", @"ab\tcd\tef", two, 0, none, 6, 188);
    }
    printf("%s\n", failures ? "FAILED" : "PASS");
    return failures != 0;
}
