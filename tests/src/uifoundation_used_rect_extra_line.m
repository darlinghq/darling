/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// The empty line after a final newline counts in usedRectForTextContainer: and so in the size of a string.

#import <AppKit/AppKit.h>
#include <math.h>
#include <stdio.h>

static int failures;

static void expectNear(const char *what, const char *which, CGFloat got, CGFloat expected) {
    if (fabs(got - expected) > 1) {
        failures++;
        printf("FAIL %s, %s: %.2f, expected %.2f\n", what, which, got, expected);
    }
}

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSFont *font = [NSFont fontWithName: @"Helvetica" size: 12];
        CGFloat a = [@"a" sizeWithAttributes: @{ NSFontAttributeName: font }].width;
        CGFloat h = [@"a" sizeWithAttributes: @{ NSFontAttributeName: font }].height;
        struct {
            const char *name;
            NSString *text;
            CGFloat head;
            NSTextAlignment alignment;
            CGFloat padding, x, width, lines;
        } cases[] = {
            {"newline at the end", @"a\n", 0, NSLeftTextAlignment, 5, 0, a + 10, 2},
            {"newline alone", @"\n", 0, NSLeftTextAlignment, 5, 0, 10, 2},
            {"two newlines", @"a\n\n", 0, NSLeftTextAlignment, 5, 0, a + 10, 3},
            {"newline alone, right aligned", @"\n", 0, NSRightTextAlignment, 5, 190, 10, 2},
            {"indented empty line", @"a\u2028", 100, NSLeftTextAlignment, 5, 0, 110, 2},
            {"no padding", @"a\n", 0, NSLeftTextAlignment, 0, 0, a, 2},
            {"no padding, right aligned", @"\n", 0, NSRightTextAlignment, 0, 200, 0, 2},
        };
        for (int i = 0; i < 7; i++) {
            NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
            [style setHeadIndent: cases[i].head];
            [style setAlignment: cases[i].alignment];
            NSTextStorage *storage = [[[NSTextStorage alloc] initWithString: cases[i].text
                    attributes: @{ NSFontAttributeName: font, NSParagraphStyleAttributeName: style }] autorelease];
            NSLayoutManager *manager = [[[NSLayoutManager alloc] init] autorelease];
            NSTextContainer *container =
                    [[[NSTextContainer alloc] initWithContainerSize: NSMakeSize(200, 1000)] autorelease];
            [container setLineFragmentPadding: cases[i].padding];
            [manager addTextContainer: container];
            [storage addLayoutManager: manager];
            [manager ensureLayoutForTextContainer: container];
            NSRect used = [manager usedRectForTextContainer: container];
            expectNear(cases[i].name, "x", used.origin.x, cases[i].x);
            expectNear(cases[i].name, "y", used.origin.y, 0);
            expectNear(cases[i].name, "width", used.size.width, cases[i].width);
            expectNear(cases[i].name, "height", used.size.height, cases[i].lines * h);
        }

        NSDictionary *attributes = @{ NSFontAttributeName: font };
        expectNear("string size", "height", [@"a\n" sizeWithAttributes: attributes].height, 2 * h);
        expectNear("string size", "width", [@"a\n" sizeWithAttributes: attributes].width, a);
        NSTextFieldCell *cell = [[[NSTextFieldCell alloc] initTextCell: @"a\n"] autorelease];
        [cell setFont: font];
        CGFloat two = [cell cellSize].height;
        [cell setStringValue: @"a"];
        expectNear("cell size", "height of the second line", two - [cell cellSize].height, h);

        printf("%s\n", failures ? "FAIL" : "PASS");
        return failures != 0;
    }
}
