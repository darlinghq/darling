/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#import <Accessibility/Accessibility.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL line %d: %s\n", __LINE__, #cond); \
        failures++; \
    } \
} while (0)

// AXRequest has no public initialiser, so build one from an archive with Darling's key.
static AXRequest *decodeRequest(id technology, BOOL secure)
{
    NSKeyedArchiver *archiver = [[[NSKeyedArchiver alloc] initRequiringSecureCoding:NO] autorelease];
    if (technology != nil) {
        [archiver encodeObject:technology forKey:@"technology"];
    }
    [archiver finishEncoding];

    NSKeyedUnarchiver *unarchiver =
        [[[NSKeyedUnarchiver alloc] initForReadingFromData:archiver.encodedData error:NULL] autorelease];
    unarchiver.requiresSecureCoding = secure;
    AXRequest *request = nil;
    @try {
        request = [[[AXRequest alloc] initWithCoder:unarchiver] autorelease];
    } @catch (NSException *exception) {
        // Only a secure unarchiver may refuse a wrong class by raising.
        CHECK(secure);
    }
    [unarchiver finishDecoding];
    return request;
}

static void test_coding_and_copy(void)
{
    AXRequest *request = decodeRequest(@"example", YES);
    CHECK([request.technology isEqualToString:@"example"]);

    AXRequest *copy = [[request copy] autorelease];
    CHECK(copy != nil && copy != request);
    CHECK([copy.technology isEqualToString:@"example"]);

    NSData *data = [NSKeyedArchiver archivedDataWithRootObject:request requiringSecureCoding:YES error:NULL];
    AXRequest *decoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[AXRequest class] fromData:data error:NULL];
    CHECK([decoded.technology isEqualToString:@"example"]);

    CHECK(decodeRequest(nil, YES) == nil);
    CHECK(decodeRequest(nil, NO) == nil);
    CHECK(decodeRequest(@42, YES) == nil);
    CHECK(decodeRequest(@42, NO) == nil);
}

int main(void)
{
    @autoreleasepool {
        // No assistive technology is asking for anything, and the property is nullable.
        if ([AXRequest currentRequest] != nil) {
            printf("FAIL: currentRequest is not nil\n");
            return 1;
        }
        if (![AXRequest supportsSecureCoding]) {
            printf("FAIL: AXRequest does not support secure coding\n");
            return 1;
        }
        test_coding_and_copy();
    }

    if (failures == 0) {
        printf("PASS: accessibility_request\n");
    }
    return failures == 0 ? 0 : 1;
}
