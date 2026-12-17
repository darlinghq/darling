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

int main(void)
{
    @autoreleasepool {
        test_constants();
        test_custom_attribute_key();
        test_localized_string();
        test_attribute_set();
        test_searchable_item();
        test_index_and_query();
    }
    if (g_failures > 0) {
        printf("%d failure(s)\n", g_failures);
        return 1;
    }
    printf("PASS\n");
    return 0;
}
#pragma clang diagnostic pop
