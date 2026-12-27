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

// The base writing direction of paragraph styles: natural by default, and archived under the key
// and with the values macOS uses.

#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;

static void expect(int ok, const char *what) {
    printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
    failures += !ok;
}

static NSDictionary *archivedStyle(NSData *data) {
    NSDictionary *plist = [NSPropertyListSerialization propertyListWithData: data options: 0 format: NULL error: NULL];
    for (id object in [plist objectForKey: @"$objects"])
        if ([object isKindOfClass: [NSDictionary class]] && [object objectForKey: @"HeadIndent"] != nil)
            return object;
    return nil;
}

// Whether a string with natural alignment and this direction is drawn in the left half of a 300 points wide rectangle.
static int drawnAtTheLeft(NSString *text, NSWritingDirection direction) {
    NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
    [style setBaseWritingDirection: direction];
    NSBitmapImageRep *rep = [[[NSBitmapImageRep alloc] initWithBitmapDataPlanes: NULL pixelsWide: 300 pixelsHigh: 30
            bitsPerSample: 8 samplesPerPixel: 4 hasAlpha: YES isPlanar: NO colorSpaceName: NSDeviceRGBColorSpace
            bytesPerRow: 0 bitsPerPixel: 0] autorelease];
    [NSGraphicsContext saveGraphicsState];
    [NSGraphicsContext setCurrentContext: [NSGraphicsContext graphicsContextWithBitmapImageRep: rep]];
    [text drawInRect: NSMakeRect(0, 0, 300, 30) withAttributes: @{ NSParagraphStyleAttributeName: style,
            NSFontAttributeName: [NSFont systemFontOfSize: 13] }];
    [NSGraphicsContext restoreGraphicsState];
    int left = 0, right = 0;
    for (int y = 0; y < 30; y++)
        for (int x = 0; x < 300; x++)
            if ([[rep colorAtX: x y: y] alphaComponent] > 0.5)
                *(x < 150 ? &left : &right) += 1;
    return left > 0 && right == 0;
}

int main(void) {
    @autoreleasepool {
        expect([[NSParagraphStyle defaultParagraphStyle] baseWritingDirection] == NSWritingDirectionNatural, "the default style is natural");

        NSMutableParagraphStyle *style = [[[NSMutableParagraphStyle alloc] init] autorelease];
        expect([style baseWritingDirection] == NSWritingDirectionNatural, "a new style is natural");
        [style setHeadIndent: 3];

        for (NSInteger direction = -1; direction <= 1; direction++) {
            [style setBaseWritingDirection: direction];
            NSData *data = [NSKeyedArchiver archivedDataWithRootObject: style];
            NSParagraphStyle *copy = [NSKeyedUnarchiver unarchiveObjectWithData: data];
            expect([copy baseWritingDirection] == direction, "the direction survives archiving");

            NSDictionary *fields = archivedStyle(data);
            // Darling writes more keys than macOS; only the direction's is checked
            NSNumber *value = [fields objectForKey: @"NSWritingDirection"];
            expect(fields != nil, "the archived style is found");
            expect(direction < 0 ? value == nil : [value integerValue] == direction + 1, "the archived value is macOS's");
        }

        // as on macOS 26.7.3: drawn strings are not aligned by the writing direction
        expect(drawnAtTheLeft(@"abc.", NSWritingDirectionRightToLeft), "a right to left string is drawn at the left");
        expect(drawnAtTheLeft(@"\u05D0\u05D1.", NSWritingDirectionNatural), "a Hebrew string is drawn at the left");
    }
    printf(failures ? "FAILED\n" : "ALL PASSED\n");
    return failures != 0;
}
