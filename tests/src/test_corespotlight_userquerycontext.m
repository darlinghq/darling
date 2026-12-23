// CFLAGS: -DDARLING=1 -framework CoreSpotlight -framework Foundation
// Copyright (C) 2026 Darling developers
//
// CoreSpotlight.framework CSUserQueryContext: defaults, copying and secure coding (MRC).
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
// Darling's copies and archives keep every setting; its archive keys are its own.
static BOOL sameSettings(CSUserQueryContext *a, CSUserQueryContext *b)
{
    return [a isKindOfClass:[CSUserQueryContext class]] &&
           a.maxResultCount == b.maxResultCount && a.maxSuggestionCount == b.maxSuggestionCount &&
           a.maxRankedResultCount == b.maxRankedResultCount &&
           a.enableRankedResults == b.enableRankedResults &&
           a.disableSemanticSearch == b.disableSemanticSearch &&
           [a.fetchAttributes isEqual:b.fetchAttributes];
}

static NSKeyedUnarchiver *readerFor(NSKeyedArchiver *archiver)
{
    [archiver finishEncoding];
    NSData *data = [[archiver.encodedData retain] autorelease];
    return [[[NSKeyedUnarchiver alloc] initForReadingFromData:data error:NULL] autorelease];
}

// The current suggestion has no accessor, so read it from what the context encodes.
static NSString *suggestionText(CSUserQueryContext *context)
{
    NSKeyedArchiver *archiver = [[[NSKeyedArchiver alloc] initRequiringSecureCoding:YES] autorelease];
    [context encodeWithCoder:archiver];
    CSSuggestion *suggestion = [readerFor(archiver) decodeObjectOfClass:[CSSuggestion class] forKey:@"currentSuggestion"];
    return [suggestion.localizedAttributedSuggestion string];
}
#endif

int main(void)
{
    @autoreleasepool {
        CSUserQueryContext *context = [CSUserQueryContext userQueryContext];
        CHECK(context.enableRankedResults == NO && context.disableSemanticSearch == NO);
        CHECK(context.maxResultCount == 0 && context.maxSuggestionCount == 0);
        CHECK(context.maxRankedResultCount == 100);
        CSUserQueryContext *plain = [[[CSUserQueryContext alloc] init] autorelease];
        CHECK(plain.enableRankedResults == NO && plain.disableSemanticSearch == NO);
        CHECK(plain.maxResultCount == 0 && plain.maxSuggestionCount == 0 && plain.maxRankedResultCount == 0);
        context.fetchAttributes = @[ @"title" ];
        context.maxResultCount = 3;
        context.maxSuggestionCount = 4;
        context.maxRankedResultCount = 5;
        context.enableRankedResults = YES;
        context.disableSemanticSearch = YES;

        // macOS copies do not keep maxResultCount and enableRankedResults.
        CSUserQueryContext *copy = [[context copy] autorelease];
        CHECK([copy isKindOfClass:[CSUserQueryContext class]] && copy.maxSuggestionCount == 4 &&
              copy.maxRankedResultCount == 5 && copy.disableSemanticSearch == YES &&
              [copy.fetchAttributes isEqual:context.fetchAttributes]);
#ifdef DARLING
        CHECK(sameSettings(copy, context));
#endif
        NSData *data = [NSKeyedArchiver archivedDataWithRootObject:context requiringSecureCoding:YES error:NULL];
        CHECK(data != nil);
#ifdef DARLING
        CHECK(sameSettings([NSKeyedUnarchiver unarchivedObjectOfClass:[CSUserQueryContext class] fromData:data error:NULL], context));
#endif

        CHECK([CSUserQueryContext userQueryContextWithCurrentSuggestion:nil] != nil);

#ifdef DARLING
        NSKeyedArchiver *archiver = [[[NSKeyedArchiver alloc] initRequiringSecureCoding:YES] autorelease];
        [archiver encodeObject:@"moon" forKey:@"suggestion"];
        [archiver encodeInteger:CSSuggestionKindDefault forKey:@"suggestionKind"];
        CSSuggestion *suggestion = [[[CSSuggestion alloc] initWithCoder:readerFor(archiver)] autorelease];
        CHECK(suggestion != nil);
        CSUserQueryContext *current = [CSUserQueryContext userQueryContextWithCurrentSuggestion:suggestion];
        CHECK([suggestionText(current) isEqualToString:@"moon"]);
        CHECK([suggestionText([[current copy] autorelease]) isEqualToString:@"moon"]);
        data = [NSKeyedArchiver archivedDataWithRootObject:current requiringSecureCoding:YES error:NULL];
        CHECK([suggestionText([NSKeyedUnarchiver unarchivedObjectOfClass:[CSUserQueryContext class] fromData:data error:NULL])
            isEqualToString:@"moon"]);

        // An archive without the key keeps the +userQueryContext value.
        archiver = [[[NSKeyedArchiver alloc] initRequiringSecureCoding:YES] autorelease];
        CHECK([[[[CSUserQueryContext alloc] initWithCoder:readerFor(archiver)] autorelease] maxRankedResultCount] == 100);

        // A malformed value rejects the archive, it does not become 0.
        archiver = [[[NSKeyedArchiver alloc] initRequiringSecureCoding:YES] autorelease];
        [archiver encodeObject:@"many" forKey:@"maxResultCount"];
        CHECK([[[CSUserQueryContext alloc] initWithCoder:readerFor(archiver)] autorelease] == nil);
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
