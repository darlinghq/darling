// CFLAGS: -framework AppKit
// Copyright (C) 2026 Lubos Dolezel
//
// -[NSLayoutManager locationForGlyphAtIndex:] and -setLocation:forStartOfGlyphRange: are relative to the line fragment
// rect of the glyph (public documentation; black-box, macOS 10.14.4 and 26.7.3).
#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

static int failures;
static void expect(BOOL ok, const char *what) {
    printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok)
        failures++;
}

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSTextStorage *storage = [[NSTextStorage alloc] initWithString: @"ab\ncd\nef\n"
                attributes: @{NSFontAttributeName: [NSFont fontWithName: @"Helvetica" size: 20]}];
        NSLayoutManager *manager = [[NSLayoutManager alloc] init];
        NSTextContainer *container = [[NSTextContainer alloc] initWithContainerSize: NSMakeSize(200, 1000)];
        [manager addTextContainer: container];
        [storage addLayoutManager: manager];
        [manager ensureLayoutForTextContainer: container];

        NSPoint first = [manager locationForGlyphAtIndex: 0];
        NSRect top = [manager lineFragmentRectForGlyphAtIndex: 0 effectiveRange: NULL];
        expect(first.y > 0 && first.y < NSHeight(top), "the location is on the baseline, within the line");
        expect(fabs([manager locationForGlyphAtIndex: 3].y - first.y) < 0.01 &&
               fabs([manager locationForGlyphAtIndex: 6].y - first.y) < 0.01, "and the same in every line");

        [storage replaceCharactersInRange: NSMakeRange(0, 0) withString: @"xy\n"];
        [manager ensureLayoutForTextContainer: container];
        expect(fabs([manager locationForGlyphAtIndex: 6].y - first.y) < 0.01, "a line moved by an edit keeps it");

        NSRect line = [manager lineFragmentRectForGlyphAtIndex: 6 effectiveRange: NULL];
        [manager setLocation: NSMakePoint(50, 10) forStartOfGlyphRange: NSMakeRange(6, 3)];
        NSPoint set = [manager locationForGlyphAtIndex: 6];
        expect(fabs(set.x - 50) < 0.01 && fabs(set.y - 10) < 0.01, "a location set is the location");
        expect(NSEqualRects(line, [manager lineFragmentRectForGlyphAtIndex: 6 effectiveRange: NULL]) &&
               fabs(NSMinX([manager boundingRectForGlyphRange: NSMakeRange(6, 1) inTextContainer: container]) - 50) < 0.01 &&
               fabs(NSMinY([manager boundingRectForGlyphRange: NSMakeRange(6, 1) inTextContainer: container]) - NSMinY(line)) < 0.01,
               "and the glyph is there, in its line");

        // A line that does not start at the left of the container: the location is still relative to the line.
        [container setExclusionPaths: @[[NSBezierPath bezierPathWithRect: NSMakeRect(0, 0, 40, 1000)]]];
        [manager ensureLayoutForTextContainer: container];
        NSRect right = [manager lineFragmentRectForGlyphAtIndex: 0 effectiveRange: NULL];
        expect(fabs(NSMinX(right) - 40) < 0.01 && fabs([manager locationForGlyphAtIndex: 0].x - first.x) < 0.01,
               "in a line beside an excluded area too");
    }
    printf("%s\n", failures == 0 ? "ALL PASSED" : "FAILED");
    return failures ? 1 : 0;
}
