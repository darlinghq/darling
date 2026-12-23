// CFLAGS: -framework CoreSpotlight -framework Foundation
// Copyright (C) 2026 Darling developers
//
// CoreSpotlight.framework CSPerson: values, copying and secure coding (MRC).
#import <CoreSpotlight/CoreSpotlight.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

static int g_failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL line %d: %s\n", __LINE__, #cond); \
        g_failures++; \
    } \
} while (0)

int main(void)
{
    @autoreleasepool {
        NSMutableString *handle = [NSMutableString stringWithString:@"a@example.com"];
        NSMutableArray *handles = [NSMutableArray arrayWithObject:handle];
        CSPerson *person = [[[CSPerson alloc] initWithDisplayName:@"Ada"
                                                          handles:handles
                                                 handleIdentifier:@"emailAddresses"] autorelease];
        [handle appendString:@".invalid"];
        [handles addObject:@"other"];
        CHECK([person.displayName isEqualToString:@"Ada"]);
        CHECK([person.handles isEqual:@[ @"a@example.com" ]]);
        CHECK([person.handleIdentifier isEqualToString:@"emailAddresses"]);
        CHECK(person.contactIdentifier == nil);
        person.contactIdentifier = @"contact-1";

        CSPerson *copy = [[person copy] autorelease];
        CHECK(copy != person);
        CHECK([copy.handles isEqual:person.handles] && [copy.contactIdentifier isEqualToString:@"contact-1"]);

        NSData *data = [NSKeyedArchiver archivedDataWithRootObject:person requiringSecureCoding:YES error:NULL];
        CHECK(data != nil);
        CSPerson *decoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[CSPerson class] fromData:data error:NULL];
        CHECK([decoded.displayName isEqualToString:@"Ada"]);
        CHECK([decoded.handles isEqual:person.handles]);
        CHECK([decoded.handleIdentifier isEqualToString:@"emailAddresses"]);
        CHECK([decoded.contactIdentifier isEqualToString:@"contact-1"]);

        // An archive without the required values decodes to nil, not an exception.
        NSKeyedArchiver *archiver = [[[NSKeyedArchiver alloc] initRequiringSecureCoding:YES] autorelease];
        [archiver finishEncoding];
        NSKeyedUnarchiver *empty = [[[NSKeyedUnarchiver alloc] initForReadingFromData:[[archiver.encodedData retain] autorelease] error:NULL] autorelease];
        CHECK([[[CSPerson alloc] initWithCoder:empty] autorelease] == nil);

        // Neither does an object of a class that is not allowed.
        archiver = [[[NSKeyedArchiver alloc] initRequiringSecureCoding:YES] autorelease];
        [archiver encodeObject:[NSURL URLWithString:@"https://example.org/"] forKey:@"handles"];
        [archiver finishEncoding];
        NSKeyedUnarchiver *refused = [[[NSKeyedUnarchiver alloc] initForReadingFromData:[[archiver.encodedData retain] autorelease] error:NULL] autorelease];
        CHECK([[[CSPerson alloc] initWithCoder:refused] autorelease] == nil && refused.error != nil);
    }
    if (g_failures > 0) {
        printf("%d failure(s)\n", g_failures);
        return 1;
    }
    printf("PASS\n");
    return 0;
}
#pragma clang diagnostic pop
