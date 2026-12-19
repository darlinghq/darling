// CFLAGS: -framework CoreSpotlight -framework UniformTypeIdentifiers -framework Foundation
// Copyright (C) 2026 Darling developers
//
// CoreSpotlight.framework unit tests: constants, CSCustomAttributeKey,
// CSLocalizedString, CSSearchableItemAttributeSet, CSSearchableItem,
// CSSearchableIndex, and CSSearchQuery (MRC).
#import <CoreSpotlight/CoreSpotlight.h>
#import <Foundation/Foundation.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import <dispatch/dispatch.h>
#include <pthread.h>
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

static BOOL waitSem(dispatch_semaphore_t sem)
{
    return dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0;
}

static void test_constants(void)
{
    CHECK([CSSearchableItemActionType isEqualToString:@"com.apple.corespotlightitem"]);
    CHECK(CSSearchableItemActivityIdentifier != nil && [CSSearchableItemActivityIdentifier length] > 0);
    CHECK(CSQueryContinuationActionType != nil && [CSQueryContinuationActionType length] > 0);
    CHECK(CSSearchQueryString != nil && [CSSearchQueryString length] > 0);
    CHECK(CSIndexErrorDomain != nil && [CSIndexErrorDomain length] > 0);
    CHECK(CSSearchQueryErrorDomain != nil && [CSSearchQueryErrorDomain length] > 0);
    CHECK(CoreSpotlightVersionNumber > 0.0);
}

static void test_custom_attribute_key(void)
{
    CSCustomAttributeKey *k1 = [[CSCustomAttributeKey alloc] initWithKeyName:@"com_example_app_tag"];
    CHECK(k1 != nil);
    CHECK([k1.keyName isEqualToString:@"com_example_app_tag"]);
    CHECK(k1.isSearchable == YES && k1.isSearchableByDefault == NO && k1.isUnique == NO && k1.isMultiValued == NO);

    CSCustomAttributeKey *k2 = [[CSCustomAttributeKey alloc] initWithKeyName:@"com_example_app_tag"
                                                                  searchable:YES
                                                         searchableByDefault:NO
                                                                      unique:NO
                                                                 multiValued:NO];
    CHECK([k1 isEqual:k2] && [k1 hash] == [k2 hash]);

    CSCustomAttributeKey *k3 = [[CSCustomAttributeKey alloc] initWithKeyName:@"com_example_app_tag"
                                                                  searchable:YES
                                                         searchableByDefault:YES
                                                                      unique:YES
                                                                 multiValued:YES];
    CHECK(![k1 isEqual:k3]);

    id nilStr = nil;
    CHECK([[CSCustomAttributeKey alloc] initWithKeyName:nilStr] == nil);
    CHECK([[[CSCustomAttributeKey alloc] initWithKeyName:@""] autorelease] == nil);
    CHECK([[[CSCustomAttributeKey alloc] initWithKeyName:@"kMDItemTitle"] autorelease] == nil);
    CHECK([[[CSCustomAttributeKey alloc] initWithKeyName:@"kMD"] autorelease] == nil);
    CHECK([[[CSCustomAttributeKey alloc] initWithKeyName:@"bad-key"] autorelease] == nil);
    CHECK([[[CSCustomAttributeKey alloc] initWithKeyName:@"bad.key"] autorelease] == nil);
    CHECK([[[CSCustomAttributeKey alloc] initWithKeyName:@"bad key"] autorelease] == nil);
    CHECK([[[CSCustomAttributeKey alloc] initWithKeyName:@"nonascii_\u00e9"] autorelease] == nil);

    CSCustomAttributeKey *kmdLower = [[[CSCustomAttributeKey alloc] initWithKeyName:@"kmd_ok"] autorelease];
    CHECK(kmdLower != nil);

    BOOL raised = NO;
    @try {
        id bad = [(id)[CSCustomAttributeKey alloc] performSelector:@selector(init)];
        (void)bad;
    } @catch (NSException *ex) {
        raised = [[ex name] isEqualToString:NSInvalidArgumentException];
    }
    CHECK(raised);

    CSCustomAttributeKey *copied = [k3 copy];
    CHECK([copied isEqual:k3]);
    NSData *archived = [NSKeyedArchiver archivedDataWithRootObject:k3 requiringSecureCoding:YES error:NULL];
    CHECK(archived != nil);
    CSCustomAttributeKey *decoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[CSCustomAttributeKey class] fromData:archived error:NULL];
    CHECK([decoded isEqual:k3]);

    [copied release];
    [k1 release];
    [k2 release];
    [k3 release];
}

static void test_localized_string(void)
{
    CSLocalizedString *loc = [[CSLocalizedString alloc] initWithLocalizedStrings:@{
        @"en": @"Hello",
        @"fr": @"Bonjour",
        @123: @"InvalidKey",
        @"de": @456
    }];
    CHECK(loc != nil);
    NSString *resolved = [loc localizedString];
    CHECK(resolved != nil && [resolved length] > 0);
    CHECK([loc length] == [resolved length]);
    CHECK([loc characterAtIndex:0] == [resolved characterAtIndex:0]);
    CHECK([loc isEqualToString:resolved]);

    CSLocalizedString *copyLoc = [loc copy];
    CHECK([copyLoc isKindOfClass:[CSLocalizedString class]]);
    CHECK([copyLoc isEqualToString:resolved]);

    NSData *data = [NSKeyedArchiver archivedDataWithRootObject:loc requiringSecureCoding:YES error:NULL];
    CHECK(data != nil);
    CSLocalizedString *decoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[CSLocalizedString class] fromData:data error:NULL];
    CHECK(decoded != nil && [decoded isKindOfClass:[CSLocalizedString class]]);
    CHECK([decoded isEqualToString:resolved]);

    CSLocalizedString *emptyLoc = [[[CSLocalizedString alloc] initWithLocalizedStrings:@{}] autorelease];
    CHECK([emptyLoc length] == 0 && [[emptyLoc localizedString] isEqualToString:@""]);

    [copyLoc release];
    [loc release];
}

static void test_attribute_set(void)
{
    CSSearchableItemAttributeSet *set = [[CSSearchableItemAttributeSet alloc] initWithContentType:UTTypePlainText];
    CHECK(set != nil && [set.contentType isEqualToString:@"public.plain-text"]);
    id nilArg = nil;
    CHECK([[[CSSearchableItemAttributeSet alloc] initWithContentType:nilArg] autorelease] == nil);
    CHECK([[[CSSearchableItemAttributeSet alloc] initWithItemContentType:nilArg] autorelease] == nil);

    NSMutableArray *kw = [NSMutableArray arrayWithObjects:@"alpha", @"beta", nil];
    NSMutableData *thumb = [NSMutableData dataWithBytes:"PNG" length:3];
    NSDate *modDate = [NSDate dateWithTimeIntervalSince1970:1700000000];
    set.title = @"Doc Title";
    set.displayName = [[[CSLocalizedString alloc] initWithLocalizedStrings:@{ @"en": @"Display" }] autorelease];
    set.contentDescription = @"Summary";
    set.keywords = kw;
    set.identifier = @"id-1";
    set.contentURL = [NSURL fileURLWithPath:@"/tmp/doc.txt"];
    set.thumbnailData = thumb;
    set.contentModificationDate = modDate;
    set.relatedUniqueIdentifier = @"rel-1";
    set.domainIdentifier = @"acct.box";
    set.subject = @"Subj";
    set.textContent = @"Full body text";

    [kw addObject:@"mutated"];
    [thumb appendBytes:"!" length:1];
    CHECK([set.keywords count] == 2);
    CHECK([set.thumbnailData length] == 3);
    CHECK([set.displayName isEqualToString:@"Display"]);

    CSCustomAttributeKey *ck = [[[CSCustomAttributeKey alloc] initWithKeyName:@"com_example_score"] autorelease];
    [set setValue:@42 forCustomKey:ck];
    CHECK([(NSNumber *)[set valueForCustomKey:ck] integerValue] == 42);
    [set setValue:nil forCustomKey:ck];
    CHECK([set valueForCustomKey:ck] == nil);
    [set setValue:@"customVal" forCustomKey:ck];

    CSSearchableItemAttributeSet *copied = [set copy];
    copied.title = @"Changed";
    CHECK([set.title isEqualToString:@"Doc Title"]);
    CHECK([(NSString *)[copied valueForCustomKey:ck] isEqualToString:@"customVal"]);

    NSData *archived = [NSKeyedArchiver archivedDataWithRootObject:set requiringSecureCoding:YES error:NULL];
    CSSearchableItemAttributeSet *decoded = [NSKeyedUnarchiver unarchivedObjectOfClass:[CSSearchableItemAttributeSet class] fromData:archived error:NULL];
    CHECK(decoded != nil && [decoded.title isEqualToString:@"Doc Title"]);
    CHECK([decoded.textContent isEqualToString:@"Full body text"]);
    CHECK([(NSString *)[decoded valueForCustomKey:ck] isEqualToString:@"customVal"]);

#if __OBJC2__
    NSUserActivity *act = [[[NSUserActivity alloc] initWithActivityType:@"com.example.view"] autorelease];
    if (act != nil) {
        act.contentAttributeSet = set;
        CHECK([act.contentAttributeSet.title isEqualToString:@"Doc Title"]);
    }
#endif

    [copied release];
    [set release];
}

static void test_searchable_item(void)
{
    CSSearchableItemAttributeSet *a1 = [[[CSSearchableItemAttributeSet alloc] initWithItemContentType:@"public.text"] autorelease];
    a1.rankingHint = @10;
    CSSearchableItem *item = [[CSSearchableItem alloc] initWithUniqueIdentifier:nil domainIdentifier:@"acct.inbox" attributeSet:a1];
    CHECK(item != nil && [item.uniqueIdentifier length] > 0);
    CHECK([item.domainIdentifier isEqualToString:@"acct.inbox"]);
    NSTimeInterval ttl = [item.expirationDate timeIntervalSinceNow];
    CHECK(ttl > 29.0 * 86400.0 && ttl < 31.0 * 86400.0);

    item.expirationDate = [NSDate dateWithTimeIntervalSince1970:100];
    CHECK([item.expirationDate timeIntervalSince1970] < 200.0);
    item.expirationDate = nil;
    CHECK([item.expirationDate timeIntervalSinceNow] > 29.0 * 86400.0);

    item.isUpdate = YES;
    item.updateListenerOptions = CSSearchableItemUpdateListenerOptionPriority;
    CHECK(item.isUpdate && item.updateListenerOptions == CSSearchableItemUpdateListenerOptionPriority);

    CSSearchableItemAttributeSet *a2 = [[[CSSearchableItemAttributeSet alloc] initWithItemContentType:@"public.text"] autorelease];
    a2.rankingHint = @90;
    CSSearchableItem *higher = [[[CSSearchableItem alloc] initWithUniqueIdentifier:@"u2" domainIdentifier:@"acct.inbox" attributeSet:a2] autorelease];
    CHECK([higher compareByRank:item] == NSOrderedAscending);

    [item release];
}

static void test_index_and_query(void)
{
    CHECK([CSSearchableIndex isIndexingAvailable] == YES);
    CSSearchableIndex *def = [CSSearchableIndex defaultSearchableIndex];
    CHECK(def != nil && def == [CSSearchableIndex defaultSearchableIndex]);

    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    pthread_t caller = pthread_self();

    CSSearchableItemAttributeSet *s1 = [[[CSSearchableItemAttributeSet alloc] initWithItemContentType:@"public.text"] autorelease];
    s1.title = @"Alpha Note";
    CSSearchableItemAttributeSet *s2 = [[[CSSearchableItemAttributeSet alloc] initWithItemContentType:@"public.text"] autorelease];
    s2.title = @"Beta Note";
    CSSearchableItemAttributeSet *s3 = [[[CSSearchableItemAttributeSet alloc] initWithItemContentType:@"public.text"] autorelease];
    s3.title = @"Gamma Note";

    CSSearchableItem *i1 = [[[CSSearchableItem alloc] initWithUniqueIdentifier:@"i1" domainIdentifier:@"foo" attributeSet:s1] autorelease];
    CSSearchableItem *i2 = [[[CSSearchableItem alloc] initWithUniqueIdentifier:@"i2" domainIdentifier:@"foo.bar" attributeSet:s2] autorelease];
    CSSearchableItem *i3 = [[[CSSearchableItem alloc] initWithUniqueIdentifier:@"i3" domainIdentifier:@"foobar" attributeSet:s3] autorelease];

    __block BOOL asyncOk = NO;
    __block NSError *opErr = nil;
    [def indexSearchableItems:@[ i1, i2, i3 ] completionHandler:^(NSError *error) {
        asyncOk = !pthread_equal(pthread_self(), caller);
        opErr = [error retain];
        dispatch_semaphore_signal(sem);
    }];
    CHECK(waitSem(sem) && asyncOk && opErr == nil);
    [opErr release];

    // Domain delete "foo" removes "foo" and "foo.bar", keeps "foobar".
    [def deleteSearchableItemsWithDomainIdentifiers:@[ @"foo" ] completionHandler:^(NSError *error) {
        opErr = [error retain];
        dispatch_semaphore_signal(sem);
    }];
    CHECK(waitSem(sem) && opErr == nil);
    [opErr release];

    CSSearchQueryContext *ctx = [[[CSSearchQueryContext alloc] init] autorelease];
    ctx.fetchAttributes = @[ @"title" ];
    CSSearchQuery *q = [[CSSearchQuery alloc] initWithQueryString:@"*" queryContext:ctx];
    CHECK(q != nil && !q.isCancelled && [q.protectionClasses count] > 0);
    __block NSMutableArray *found = [[NSMutableArray alloc] init];
    q.foundItemsHandler = ^(NSArray<CSSearchableItem *> *items) {
        [found addObjectsFromArray:items];
    };
    q.completionHandler = ^(NSError *error) {
        opErr = [error retain];
        dispatch_semaphore_signal(sem);
    };
    [q start];
    CHECK(waitSem(sem) && opErr == nil && q.foundItemCount == 1 && [found count] == 1);
    CHECK([[(CSSearchableItem *)[found objectAtIndex:0] uniqueIdentifier] isEqualToString:@"i3"]);
    [opErr release];
    [found release];
    [q release];

    // Cancel before start.
    CSSearchQuery *cq = [[CSSearchQuery alloc] initWithQueryString:@"*" attributes:@[ @"title" ]];
    [cq cancel];
    CHECK(cq.isCancelled);
    cq.completionHandler = ^(NSError *error) {
        opErr = [error retain];
        dispatch_semaphore_signal(sem);
    };
    [cq start];
    CHECK(waitSem(sem) && opErr != nil && [opErr.domain isEqualToString:CSSearchQueryErrorDomain]);
    CHECK(opErr.code == CSSearchQueryErrorCodeCancelled);
    [opErr release];
    [cq release];

    [def deleteSearchableItemsWithIdentifiers:@[ @"i3" ] completionHandler:^(NSError *error) {
        opErr = [error retain];
        dispatch_semaphore_signal(sem);
    }];
    CHECK(waitSem(sem) && opErr == nil);
    [opErr release];

    [def deleteAllSearchableItemsWithCompletionHandler:^(NSError *error) {
        opErr = [error retain];
        dispatch_semaphore_signal(sem);
    }];
    CHECK(waitSem(sem) && opErr == nil);
    [opErr release];

    // Invalid input reports CSIndexErrorDomain error.
    id nilItems = nil;
    [def indexSearchableItems:nilItems completionHandler:^(NSError *error) {
        opErr = [error retain];
        dispatch_semaphore_signal(sem);
    }];
    CHECK(waitSem(sem) && opErr != nil && [opErr.domain isEqualToString:CSIndexErrorDomain]);
    [opErr release];

    dispatch_release(sem);
}

static NSError *syncIndex(CSSearchableIndex *idx, NSArray *items)
{
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    __block NSError *err = nil;
    [idx indexSearchableItems:items completionHandler:^(NSError *error) {
        err = [error retain];
        dispatch_semaphore_signal(sem);
    }];
    CHECK(waitSem(sem));
    dispatch_release(sem);
    return [err autorelease];
}

static NSUInteger syncQuery(NSString *queryString, NSError **outError)
{
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    __block NSError *err = nil;
    CSSearchQuery *q = [[CSSearchQuery alloc] initWithQueryString:queryString attributes:@[ @"title" ]];
    q.completionHandler = ^(NSError *error) {
        err = [error retain];
        dispatch_semaphore_signal(sem);
    };
    [q start];
    CHECK(waitSem(sem));
    NSUInteger count = q.foundItemCount;
    [q release];
    dispatch_release(sem);
    if (outError != NULL) {
        *outError = [err autorelease];
    } else {
        [err release];
    }
    return count;
}

static NSKeyedUnarchiver *unarchiverFor(NSDictionary *objects)
{
    NSKeyedArchiver *arch = [[NSKeyedArchiver alloc] initRequiringSecureCoding:YES];
    for (NSString *key in objects) {
        [arch encodeObject:[objects objectForKey:key] forKey:key];
    }
    [arch finishEncoding];
    NSData *data = [[[arch encodedData] retain] autorelease];
    [arch release];
    NSKeyedUnarchiver *un = [[[NSKeyedUnarchiver alloc] initForReadingFromData:data error:NULL] autorelease];
    [un setRequiresSecureCoding:YES];
    return un;
}

static BOOL decodeSet(NSDictionary *attrs, NSDictionary *custom)
{
    CSSearchableItemAttributeSet *s = [[CSSearchableItemAttributeSet alloc] initWithCoder:
        unarchiverFor(@{ @"attributes": attrs, @"customAttributes": custom })];
    BOOL ok = s != nil;
    [s release];
    return ok;
}

static BOOL decodeContext(id fetch, id filters)
{
    CSSearchQueryContext *c = [[CSSearchQueryContext alloc] initWithCoder:
        unarchiverFor(@{ @"fetchAttributes": fetch, @"filterQueries": filters })];
    BOOL ok = c != nil;
    [c release];
    return ok;
}

static void test_review_fixes(void)
{
    printf("  review named-index\n");
    // Items in a named index are found by a query.
    CSSearchableIndex *named = [[[CSSearchableIndex alloc] initWithName:@"review-named"] autorelease];
    CSSearchableItemAttributeSet *set = [[[CSSearchableItemAttributeSet alloc] initWithItemContentType:@"public.text"] autorelease];
    set.title = @"NamedIndexOnlyTitle";
    CSSearchableItem *item = [[[CSSearchableItem alloc] initWithUniqueIdentifier:@"n1" domainIdentifier:nil attributeSet:set] autorelease];
    CHECK(syncIndex(named, @[ item ]) == nil);
    NSError *qerr = nil;
    CHECK(syncQuery(@"NamedIndexOnlyTitle", &qerr) == 1 && qerr == nil);

    printf("  review update-ghost\n");
    // isUpdate on a nonexistent item is skipped.
    CSSearchableItemAttributeSet *set2 = [[[CSSearchableItemAttributeSet alloc] initWithItemContentType:@"public.text"] autorelease];
    set2.title = @"UpdateGhostTitle";
    CSSearchableItem *ghost = [[[CSSearchableItem alloc] initWithUniqueIdentifier:@"ghost" domainIdentifier:nil attributeSet:set2] autorelease];
    ghost.isUpdate = YES;
    CHECK(syncIndex(named, @[ ghost ]) == nil);
    CHECK(syncQuery(@"UpdateGhostTitle", NULL) == 0);

    printf("  review empty-query\n");
    // Empty query reports an invalid-query error.
    CHECK(syncQuery(@"", &qerr) == 0 && qerr != nil);
    CHECK([qerr.domain isEqualToString:CSSearchQueryErrorDomain] && qerr.code == CSSearchQueryErrorCodeInvalidQuery);

    printf("  review client-state\n");
    // Expected client state: nil vs non-nil mismatches, nil == nil matches.
    CSSearchableIndex *stateIdx = [[[CSSearchableIndex alloc] initWithName:@"review-state"] autorelease];
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    __block NSError *opErr = nil;
    NSData *state = [@"s1" dataUsingEncoding:NSUTF8StringEncoding];
    NSData *state2 = [@"s2" dataUsingEncoding:NSUTF8StringEncoding];
    void (^done)(NSError *) = ^(NSError *error) {
        opErr = [error retain];
        dispatch_semaphore_signal(sem);
    };
    [stateIdx endIndexBatchWithExpectedClientState:nil newClientState:state completionHandler:done];
    CHECK(waitSem(sem) && opErr == nil);
    [stateIdx endIndexBatchWithExpectedClientState:nil newClientState:state2 completionHandler:done];
    CHECK(waitSem(sem) && opErr != nil && opErr.code == CSIndexErrorCodeMismatchedClientState);
    [opErr release];
    opErr = nil;
    [stateIdx deleteAllSearchableItemsWithCompletionHandler:done];
    CHECK(waitSem(sem) && opErr == nil);
    [stateIdx endIndexBatchWithExpectedClientState:state newClientState:state2 completionHandler:done];
    CHECK(waitSem(sem) && opErr != nil && opErr.code == CSIndexErrorCodeMismatchedClientState);
    [opErr release];
    dispatch_release(sem);

    printf("  review decode-wrong-type\n");
    // Decoding rejects a wrong-typed value and accepts a correct one.
    NSDictionary *bad = @{ @"title": @5 };
    NSDictionary *good = @{ @"title": @"ok" };
    NSDictionary *cases[2] = { bad, good };
    NSUInteger i;
    for (i = 0; i < 2; i++) {
        printf("  review decode-loop %lu\n", (unsigned long)i);
        NSKeyedArchiver *arch = [[NSKeyedArchiver alloc] initRequiringSecureCoding:YES];
        [arch encodeObject:cases[i] forKey:@"attributes"];
        [arch encodeObject:@{} forKey:@"customAttributes"];
        [arch finishEncoding];
        NSData *data = [[[arch encodedData] retain] autorelease];
        [arch release];
        NSKeyedUnarchiver *unarch = [[NSKeyedUnarchiver alloc] initForReadingFromData:data error:NULL];
        [unarch setRequiresSecureCoding:YES];
        CSSearchableItemAttributeSet *decoded = [[CSSearchableItemAttributeSet alloc] initWithCoder:unarch];
        CHECK((decoded == nil) == (i == 0));
        [decoded release];
        [unarch release];
    }

    printf("  review context-copy\n");
    // Copying a query context keeps its values and defaults are empty arrays.
    CSSearchQueryContext *ctx = [[[CSSearchQueryContext alloc] init] autorelease];
    CHECK(ctx.fetchAttributes != nil && [ctx.fetchAttributes count] == 0 && [ctx.filterQueries count] == 0);
    ctx.fetchAttributes = @[ @"title" ];
    ctx.filterQueries = @[ @"a" ];
    ctx.keyboardLanguage = @"en";
    ctx.sourceOptions = CSSearchQuerySourceOptionAllowMail;
    CSSearchQueryContext *dup = [[ctx copy] autorelease];
    CHECK(dup != ctx && [dup.fetchAttributes isEqual:@[ @"title" ]] && [dup.filterQueries isEqual:@[ @"a" ]]);
    CHECK([dup.keyboardLanguage isEqualToString:@"en"] && dup.sourceOptions == ctx.sourceOptions);
    NSArray *noAttrs = nil;
    ctx.fetchAttributes = noAttrs;
    CHECK([ctx.fetchAttributes count] == 0 && [dup.fetchAttributes count] == 1);

    printf("  review cleanup-named\n");
    // Clean up so earlier assumptions about the shared stores hold.
    [named deleteAllSearchableItemsWithCompletionHandler:nil];

    printf("  review decode-set-keys\n");
    // Non-NSString dictionary keys are rejected in attribute-set decode.
    printf("  review decodeSet 1\n");
    CHECK(decodeSet(@{ @5: @"x" }, @{}) == NO);
    printf("  review decodeSet 2\n");
    CHECK(decodeSet(@{}, @{ @5: @"x" }) == NO);
    printf("  review decodeSet 3\n");
    CHECK(decodeSet(@{ @"title": @"ok" }, @{ @"custom": @1 }) == YES);

    printf("  review decode-context\n");
    // Query context decode requires an NSArray of NSString.
    printf("  review decodeContext 1\n");
    CHECK(decodeContext(@"notAnArray", @[ @"a" ]) == NO);
    CHECK(decodeContext(@[ @"a" ], @"notAnArray") == NO);
    printf("  review decodeContext 3\n");
    CHECK(decodeContext(@[ @"a", @5 ], @[ @"b" ]) == NO);
    CHECK(decodeContext(@[ @"a" ], @[ @"b", @5 ]) == NO);
    printf("  review decodeContext 5\n");
    CHECK(decodeContext(@[ @"a" ], @[ @"b" ]) == YES);

    printf("  review copy-properties\n");
    // securityMethod and keyboardLanguage copy their input.
    NSMutableString *method = [NSMutableString stringWithString:@"AES"];
    set.securityMethod = method;
    [method appendString:@"-changed"];
    CHECK([set.securityMethod isEqualToString:@"AES"]);
    NSMutableString *lang = [NSMutableString stringWithString:@"en"];
    ctx.keyboardLanguage = lang;
    [lang appendString:@"-changed"];
    CHECK([ctx.keyboardLanguage isEqualToString:@"en"]);

    printf("  review decode-item\n");
    // Item decode fails without an attribute set.
    NSKeyedArchiver *iarch = [[NSKeyedArchiver alloc] initRequiringSecureCoding:YES];
    [iarch encodeObject:@"noattrs" forKey:@"uniqueIdentifier"];
    [iarch finishEncoding];
    NSData *idata = [[[iarch encodedData] retain] autorelease];
    [iarch release];
    NSKeyedUnarchiver *iun = [[NSKeyedUnarchiver alloc] initForReadingFromData:idata error:NULL];
    [iun setRequiresSecureCoding:YES];
    CSSearchableItem *noAttrItem = [[CSSearchableItem alloc] initWithCoder:iun];
    CHECK(noAttrItem == nil);
    [noAttrItem release];
    [iun release];
}

#define RUN(fn) do { printf("step %s\n", #fn); fn(); } while (0)

int main(void)
{
    // Unbuffered so a crash still shows the last step that started.
    setvbuf(stdout, NULL, _IONBF, 0);
    @autoreleasepool {
        RUN(test_constants);
        RUN(test_custom_attribute_key);
        RUN(test_localized_string);
        RUN(test_attribute_set);
        RUN(test_searchable_item);
        RUN(test_index_and_query);
        RUN(test_review_fixes);
        printf("step drain\n");
    }
    if (g_failures > 0) {
        printf("%d failure(s)\n", g_failures);
        return 1;
    }
    printf("PASS\n");
    return 0;
}
#pragma clang diagnostic pop
