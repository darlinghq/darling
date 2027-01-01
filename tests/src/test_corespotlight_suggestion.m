// CFLAGS: -DDARLING=1 -framework CoreSpotlight -framework Foundation
// Copyright (C) 2026 Darling developers
//
// CoreSpotlight.framework CSSuggestion: copying and secure coding (MRC).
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

#ifdef DARLING
// Not in the public API; Mail sends it.
@interface CSSuggestion (Private)
+ (instancetype)emptySuggestion;
@end

// A suggestion as an archive holds it; there is no public way to build one.
static CSSuggestion *decodeSuggestion(NSString *text, NSInteger kind)
{
    NSKeyedArchiver *archiver = [[[NSKeyedArchiver alloc] initRequiringSecureCoding:YES] autorelease];
    [archiver encodeObject:text forKey:@"suggestion"];
    [archiver encodeInteger:kind forKey:@"suggestionKind"];
    [archiver finishEncoding];
    NSData *data = [[archiver.encodedData retain] autorelease];
    NSKeyedUnarchiver *unarchiver = [[[NSKeyedUnarchiver alloc] initForReadingFromData:data error:NULL] autorelease];
    return [[[CSSuggestion alloc] initWithCoder:unarchiver] autorelease];
}
#endif

int main(void)
{
    @autoreleasepool {
        CSSuggestion *suggestion = [[[CSSuggestion alloc] init] autorelease];
        CHECK(suggestion.localizedAttributedSuggestion != nil);
        CHECK(suggestion.suggestionKind == CSSuggestionKindNone);
#ifdef DARLING
        CSSuggestion *none = [CSSuggestion emptySuggestion];
        CHECK([none isKindOfClass:[CSSuggestion class]] && none.suggestionKind == CSSuggestionKindNone);
        CHECK(none.localizedAttributedSuggestion != nil && none.localizedAttributedSuggestion.length == 0);
        // macOS does not answer NSOrderedSame here.
        CHECK([suggestion compare:suggestion] == NSOrderedSame);
#endif
        CHECK([suggestion compareByRank:suggestion] == NSOrderedSame);
        CHECK([[[suggestion copy] autorelease] suggestionKind] == suggestion.suggestionKind);

        NSData *data = [NSKeyedArchiver archivedDataWithRootObject:suggestion requiringSecureCoding:YES error:NULL];
        CHECK(data != nil);
#ifdef DARLING
        // The rest rests on Darling's ordering and archive keys.
        CSSuggestion *decoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[CSSuggestion class] fromData:data error:NULL];
        CHECK(decoded != nil && [decoded compare:suggestion] == NSOrderedSame);

        CSSuggestion *custom = decodeSuggestion(@"beta", CSSuggestionKindCustom);
        CSSuggestion *alpha = decodeSuggestion(@"alpha", CSSuggestionKindDefault);
        CSSuggestion *gamma = decodeSuggestion(@"gamma", CSSuggestionKindDefault);
        CHECK([[custom.localizedAttributedSuggestion string] isEqualToString:@"beta"]);
        CHECK([[alpha.localizedAttributedSuggestion string] isEqualToString:@"alpha"]);
        CHECK(custom.suggestionKind == CSSuggestionKindCustom && alpha.suggestionKind == CSSuggestionKindDefault);
        CHECK([alpha compare:gamma] == NSOrderedAscending && [gamma compare:alpha] == NSOrderedDescending);
        CHECK([custom compare:alpha] == NSOrderedAscending && [alpha compare:custom] == NSOrderedDescending);
        CHECK(decodeSuggestion(@"alpha", 1000) == nil);

        // An archive without a suggestion text decodes to nil, not an exception.
        NSKeyedArchiver *archiver = [[[NSKeyedArchiver alloc] initRequiringSecureCoding:YES] autorelease];
        [archiver finishEncoding];
        NSData *nothing = [[archiver.encodedData retain] autorelease];
        NSKeyedUnarchiver *empty = [[[NSKeyedUnarchiver alloc] initForReadingFromData:nothing error:NULL] autorelease];
        CHECK([[[CSSuggestion alloc] initWithCoder:empty] autorelease] == nil);
#endif
    }
    if (g_failures > 0) {
        printf("%d failure(s)\n", g_failures);
        return 1;
    }
    printf("PASS\n");
    return 0;
}
#pragma clang diagnostic pop
