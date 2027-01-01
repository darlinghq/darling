// CFLAGS: -DDARLING=1 -framework CoreSpotlight -framework UniformTypeIdentifiers -framework Foundation
// Copyright (C) 2026 Darling developers
//
// CoreSpotlight.framework CSUserQuery against the in-process index (MRC).
#import <CoreSpotlight/CoreSpotlight.h>
#import <Foundation/Foundation.h>
#import <dispatch/dispatch.h>
#include <stdio.h>
#include <unistd.h>

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

static int g_failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL line %d: %s\n", __LINE__, #cond); \
        g_failures++; \
    } \
} while (0)

// What a search finds is Darling's own matching over its in-process index, so
// apart from the second start the queries are checked for Darling only.
#ifdef DARLING
static BOOL waitSem(dispatch_semaphore_t sem)
{
    return dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0;
}

static CSSearchableItem *makeItem(NSString *identifier, NSString *title, NSString *text, double rank)
{
    CSSearchableItemAttributeSet *attrs = [[[CSSearchableItemAttributeSet alloc] init] autorelease];
    attrs.title = title;
    attrs.textContent = text;
    attrs.rankingHint = @(rank);
    return [[[CSSearchableItem alloc] initWithUniqueIdentifier:identifier domainIdentifier:nil attributeSet:attrs] autorelease];
}

// Runs a new query and returns the identifiers it delivered.
static NSArray *run(NSString *string, CSUserQueryContext *context, BOOL cancelFirst, NSError **outError)
{
    CSUserQuery *query = [[[CSUserQuery alloc] initWithUserQueryString:string userQueryContext:context] autorelease];
    NSMutableArray *found = [NSMutableArray array];
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    __block int completions = 0;
    __block NSError *error = nil;
    query.foundItemsHandler = ^(NSArray<CSSearchableItem *> *items) {
        for (CSSearchableItem *item in items) {
            [found addObject:item.uniqueIdentifier];
        }
    };
    query.completionHandler = ^(NSError *e) {
        completions++;
        error = [e retain];
        dispatch_semaphore_signal(sem);
    };
    if (cancelFirst) {
        [query cancel];
    }
    [query start];
    CHECK(waitSem(sem));
    usleep(100000);
    CHECK(completions == 1);
    CHECK(query.isCancelled == cancelFirst);
    CHECK(query.foundItemCount == [found count]);
    CHECK(query.foundSuggestionCount == 0);
    dispatch_release(sem);
    *outError = [error autorelease];
    return found;
}

static void testSearches(void)
{
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    CSSearchableIndex *index = [[[CSSearchableIndex alloc] initWithName:@"userquery"] autorelease];
    [index indexSearchableItems:@[ makeItem(@"sun", @"Sun and Moon", @"sky", 1),
                                   makeItem(@"moon", @"Moon", @"night", 2) ]
              completionHandler:^(NSError *e) { dispatch_semaphore_signal(sem); }];
    CHECK(waitSem(sem));
    dispatch_release(sem);

    CSUserQueryContext *context = [CSUserQueryContext userQueryContext];
    NSError *error = nil;
    CHECK([run(@"moon sun", context, NO, &error) isEqual:@[ @"sun" ]] && error == nil);
    CHECK([run(@"moon", context, NO, &error) isEqual:(@[ @"moon", @"sun" ])] && error == nil);
    // A typed string is not a predicate.
    CHECK([run(@"title == \"Moon\"", context, NO, &error) count] == 0 && error == nil);
    CHECK([run(@"", context, NO, &error) count] == 2 && error == nil);
    CHECK([run(@"(moon), sun!", context, NO, &error) isEqual:@[ @"sun" ]] && error == nil);
    CHECK([run(@"?", context, NO, &error) count] == 0 && error == nil);
    // Both arguments may be nil.
    CHECK([run(nil, nil, NO, &error) count] == 2 && error == nil);

    context.maxResultCount = -1;
    CHECK([run(@"moon", context, NO, &error) count] == 2 && error == nil);

    context.maxResultCount = 1;
    CHECK([run(@"moon", context, NO, &error) isEqual:@[ @"moon" ]] && error == nil);

    CHECK([run(@"moon", context, YES, &error) count] == 0);
    CHECK([error.domain isEqualToString:CSSearchQueryErrorDomain] && error.code == CSSearchQueryErrorCodeCancelled);

    [CSUserQuery prepare];
    [CSUserQuery prepare];
    [CSUserQuery prepareProtectionClasses:@[ NSFileProtectionComplete ]];
    CSUserQuery *engaged = [[[CSUserQuery alloc] initWithUserQueryString:@"moon" userQueryContext:context] autorelease];
    CSSearchableItem *item = makeItem(@"moon", @"Moon", @"night", 2);
    CSSuggestion *suggestion = [[[CSSuggestion alloc] init] autorelease];
    [engaged userEngagedWithItem:item visibleItems:@[ item ] userInteractionType:CSUserInteractionSelect];
    [engaged userEngagedWithSuggestion:suggestion visibleSuggestions:@[ suggestion ] userInteractionType:CSUserInteractionFocus];

    // The last reference of the caller goes away while the query runs.
    dispatch_semaphore_t gone = dispatch_semaphore_create(0);
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    CSUserQuery *released = [[CSUserQuery alloc] initWithUserQueryString:@"moon" userQueryContext:context];
    released.foundItemsHandler = ^(NSArray<CSSearchableItem *> *found) { CHECK(waitSem(gone)); };
    released.completionHandler = ^(NSError *e) { dispatch_semaphore_signal(done); };
    [released start];
    [released release];
    dispatch_semaphore_signal(gone);
    CHECK(waitSem(done));
    dispatch_release(gone);
    dispatch_release(done);

    context.filterQueries = @[ @"title == \"Moon\"" ];
    CHECK([run(@"moon", context, NO, &error) count] == 0);
    CHECK([error.domain isEqualToString:CSSearchQueryErrorDomain] && error.code == CSSearchQueryErrorCodeUnknown);
}
#endif

static void testSecondStart(void)
{
    CSUserQuery *query = [[[CSUserQuery alloc] initWithUserQueryString:@"moon"
        userQueryContext:[CSUserQueryContext userQueryContext]] autorelease];
#ifdef DARLING
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    query.completionHandler = ^(NSError *e) { dispatch_semaphore_signal(sem); };
#endif
    [query start];
    BOOL raised = NO;
    @try {
        [query start];
    } @catch (NSException *e) {
        raised = [e.name isEqualToString:NSGenericException] &&
                 [e.reason isEqualToString:@"The query was already started"];
    }
    CHECK(raised);
#ifdef DARLING
    CHECK(waitSem(sem));
    dispatch_release(sem);
#endif
}

int main(void)
{
    @autoreleasepool {
        // The numbers a program built with the macOS SDK passes.
        CHECK(CSUserInteractionSelect == 0 && CSUserInteractionDefault == 0 && CSUserInteractionFocus == 1);
        CHECK(CSSuggestionKindNone == 0 && CSSuggestionKindCustom == 1 && CSSuggestionKindDefault == 2);

        testSecondStart();
#ifdef DARLING
        testSearches();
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
