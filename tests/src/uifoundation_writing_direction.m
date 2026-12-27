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
    }
    printf(failures ? "FAILED\n" : "ALL PASSED\n");
    return failures != 0;
}
