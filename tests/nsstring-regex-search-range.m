// Copyright (C) 2026 Lubos Dolezel
//
// -[NSString rangeOfString:options:range:] with NSRegularExpressionSearch searches only the given range (the match is
// reported in the coordinates of the whole string) and honours the case-insensitive and anchored options that the
// documentation allows to be combined with it.
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { fprintf(stderr, "FAIL line %d: ", __LINE__); fprintf(stderr, __VA_ARGS__); fprintf(stderr, "\n"); failures++; } } while (0)

int main(void)
{
    @autoreleasepool {
        NSString *s = @"platform=iOS";
        NSRange r;

        r = [s rangeOfString:@"[^,]+,?" options:NSRegularExpressionSearch range:NSMakeRange(9, 3)];
        CHECK(r.location == 9 && r.length == 3, "tail range gave {%lu,%lu}", (unsigned long)r.location, (unsigned long)r.length);

        r = [s rangeOfString:@"[a-zA-Z]+" options:NSRegularExpressionSearch range:NSMakeRange(8, 4)];
        CHECK(r.location == 9 && r.length == 3, "search from inside a word gave {%lu,%lu}", (unsigned long)r.location, (unsigned long)r.length);

        r = [s rangeOfString:@"platform" options:NSRegularExpressionSearch range:NSMakeRange(9, 3)];
        CHECK(r.location == NSNotFound, "a match outside the range was reported: {%lu,%lu}", (unsigned long)r.location, (unsigned long)r.length);

        r = [s rangeOfString:@"[a-z]+" options:NSRegularExpressionSearch range:NSMakeRange(0, 4)];
        CHECK(r.location == 0 && r.length == 4, "range end ignored: {%lu,%lu}", (unsigned long)r.location, (unsigned long)r.length);

        r = [s rangeOfString:@"IOS" options:NSRegularExpressionSearch | NSCaseInsensitiveSearch];
        CHECK(r.location == 9 && r.length == 3, "case-insensitive gave {%lu,%lu}", (unsigned long)r.location, (unsigned long)r.length);
        r = [s rangeOfString:@"IOS" options:NSRegularExpressionSearch];
        CHECK(r.location == NSNotFound, "case-sensitive matched");

        r = [s rangeOfString:@"[a-z]+" options:NSRegularExpressionSearch | NSAnchoredSearch range:NSMakeRange(8, 4)];
        CHECK(r.location == NSNotFound, "anchored search matched away from the range start: {%lu,%lu}", (unsigned long)r.location, (unsigned long)r.length);
        r = [s rangeOfString:@"[a-z]+" options:NSRegularExpressionSearch | NSAnchoredSearch range:NSMakeRange(0, 12)];
        CHECK(r.location == 0 && r.length == 8, "anchored at start gave {%lu,%lu}", (unsigned long)r.location, (unsigned long)r.length);

        r = [s rangeOfString:@"(" options:NSRegularExpressionSearch];
        CHECK(r.location == NSNotFound, "invalid pattern did not fail");
    }
    if (failures) return 1;
    printf("PASS: nsstring-regex-search-range\n");
    return 0;
}
