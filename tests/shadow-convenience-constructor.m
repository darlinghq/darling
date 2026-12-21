// Copyright (C) 2026 Lubos Dolezel
//
// QUIRK test: +[NSShadow shadow] answers a new shadow with the defaults of -init: no offset, no blur, and the same
// colour; each call gives a new object. Observed on macOS 26.7.3.
// Build: clang -fno-objc-arc -framework AppKit shadow-convenience-constructor.m
#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

@interface NSShadow (ConvenienceConstructor)
+ (NSShadow *) shadow;
@end

int main(void) {
    @autoreleasepool {
        CHECK([NSShadow respondsToSelector: @selector(shadow)]);
        NSShadow *made = [NSShadow shadow];
        NSShadow *plain = [[[NSShadow alloc] init] autorelease];
        CHECK(made != nil && [made isMemberOfClass: [NSShadow class]]);
        CHECK(made != [NSShadow shadow]);
        CHECK(NSEqualSizes([made shadowOffset], NSMakeSize(0, 0)) && [made shadowBlurRadius] == 0);
        CHECK([[made shadowColor] isEqual: [plain shadowColor]]);
    }
    puts(failures ? "FAIL" : "PASS");
    return failures != 0;
}
