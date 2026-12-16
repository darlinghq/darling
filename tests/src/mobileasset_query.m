// CFLAGS: -fno-objc-arc -framework Foundation -F/System/Library/PrivateFrameworks -framework MobileAsset
// Regression test for MobileAsset MAAssetQuery lifecycle and async completion
// callbacks (part of darlinghq/darling#3450 / #1733).
#import <Foundation/Foundation.h>
#import <MobileAsset/MAAssetQuery.h>
#import <dispatch/dispatch.h>
#include <stdio.h>
#include <stdatomic.h>

static int failures = 0;

static void expect_cond(int cond, const char *desc) {
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", desc);
        failures++;
    }
}

@interface TrackedAssetQuery : MAAssetQuery {
    dispatch_semaphore_t _deallocSem;
    _Atomic int *_deallocCounter;
    BOOL *_resultsOut;
}
- (instancetype)initWithType:(NSString *)assetType
                  deallocSem:(dispatch_semaphore_t)sem
                     counter:(_Atomic int *)counter
                  resultsOut:(BOOL *)resultsOut;
@end

@implementation TrackedAssetQuery

- (instancetype)initWithType:(NSString *)assetType
                  deallocSem:(dispatch_semaphore_t)sem
                     counter:(_Atomic int *)counter
                  resultsOut:(BOOL *)resultsOut {
    self = [super initWithType:assetType];
    if (self) {
        if (sem) {
            dispatch_retain(sem);
            _deallocSem = sem;
        }
        _deallocCounter = counter;
        _resultsOut = resultsOut;
    }
    return self;
}

- (void)dealloc {
    if (_resultsOut) {
        *_resultsOut = (_results != nil && [_results isKindOfClass:[NSArray class]] && _results.count == 0);
    }
    if (_deallocCounter) {
        atomic_fetch_add(_deallocCounter, 1);
    }
    dispatch_semaphore_t sem = _deallocSem;
    _deallocSem = NULL;
    [super dealloc];
    if (sem) {
        dispatch_semaphore_signal(sem);
        dispatch_release(sem);
    }
}

@end

int main(void) {
    @autoreleasepool {
        // 1. initWithType: copies assetType; results starts nil.
        NSMutableString *mutType = [NSMutableString stringWithString:@"com.example.TestAssetType"];
        MAAssetQuery *q = [[MAAssetQuery alloc] initWithType:mutType];
        [mutType appendString:@".mutated"];
        expect_cond(q != nil, "initWithType: returns non-nil instance");
        expect_cond([q isKindOfClass:[MAAssetQuery class]], "instance is MAAssetQuery");
        expect_cond([q respondsToSelector:@selector(assetType)], "responds to assetType");
        expect_cond([q.assetType isEqualToString:@"com.example.TestAssetType"], "assetType copied from input");
        expect_cond(q.results == nil, "results is nil before querying");

        // 2. Configuration & filter methods respond and match macOS 26.1 X46 return values.
        expect_cond([q respondsToSelector:@selector(returnTypes:)], "responds to returnTypes:");
        expect_cond([q respondsToSelector:@selector(augmentResultsWithState:)], "responds to augmentResultsWithState:");
        expect_cond([q respondsToSelector:@selector(addKeyValuePair:with:)], "responds to addKeyValuePair:with:");
        expect_cond([q respondsToSelector:@selector(addKeyValueArray:with:)], "responds to addKeyValueArray:with:");
        expect_cond([q respondsToSelector:@selector(addKeyValueNull:)], "responds to addKeyValueNull:");
        [q returnTypes:MAInstalledOnly];
        [q augmentResultsWithState:YES];
        expect_cond([q addKeyValuePair:@"k" with:@"v"] == MAQuerySuccessful,
                    "addKeyValuePair:with: returns MAQuerySuccessful");
        expect_cond([q addKeyValuePair:nil with:@"v"] != MAQuerySuccessful,
                    "addKeyValuePair:nil returns error");
        expect_cond([q addKeyValueArray:@"k2" with:(NSMutableArray *)@[@"a"]] == 1,
                    "addKeyValueArray:with: rejects immutable NSArray with 1 (X46)");
        expect_cond([q addKeyValueArray:@"k2" with:[NSMutableArray arrayWithObject:@"a"]] == MAQuerySuccessful,
                    "addKeyValueArray:with: accepts NSMutableArray");
        expect_cond([q addKeyValueNull:@"k3"] == MAQuerySuccessful,
                    "addKeyValueNull: returns MAQuerySuccessful");
        expect_cond([q addKeyValueNull:nil] != MAQuerySuccessful,
                    "addKeyValueNull:nil returns error");

        // 3. queryMetaDataSync succeeds and populates empty results array.
        MAQueryResult syncRes = [q queryMetaDataSync];
        expect_cond(syncRes == MAQuerySuccessful, "queryMetaDataSync returns MAQuerySuccessful");
        expect_cond(q.results != nil && [q.results isKindOfClass:[NSArray class]] && q.results.count == 0,
                    "results is empty NSArray after queryMetaDataSync");
        [q release];

        // 4. queryMetaData: invokes completion asynchronously and populates results.
        MAAssetQuery *qAsync = [[MAAssetQuery alloc] initWithType:@"com.example.AsyncAssetType"];
        expect_cond([qAsync respondsToSelector:@selector(queryMetaData:)], "responds to queryMetaData:");
        expect_cond(qAsync.results == nil, "async query results starts nil");
        dispatch_semaphore_t sem1 = dispatch_semaphore_create(0);
        __block MAQueryResult gotRes1 = -1;
        __block BOOL insideResultsEmpty1 = NO;
        __block BOOL onBackgroundThread1 = NO;
        [qAsync queryMetaData:^(MAQueryResult result) {
            gotRes1 = result;
            NSArray *r = qAsync.results;
            insideResultsEmpty1 = (r != nil && [r isKindOfClass:[NSArray class]] && r.count == 0);
            onBackgroundThread1 = ![NSThread isMainThread];
            dispatch_semaphore_signal(sem1);
        }];
        long timedOut1 = dispatch_semaphore_wait(sem1, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
        if (timedOut1 == 0) {
            dispatch_release(sem1);
        }
        expect_cond(timedOut1 == 0, "queryMetaData: completion fired within timeout");
        expect_cond(gotRes1 == MAQuerySuccessful, "queryMetaData: passed MAQuerySuccessful");
        expect_cond(insideResultsEmpty1, "queryMetaData: results is empty NSArray inside completion");
        expect_cond(onBackgroundThread1, "queryMetaData: completion runs asynchronously off main thread");
        expect_cond(qAsync.results != nil && qAsync.results.count == 0, "queryMetaData: results remains empty NSArray after");
        [qAsync release];

        // 5. queryMetaDataWithError: invokes completion asynchronously with nil error.
        MAAssetQuery *qErr = [[MAAssetQuery alloc] initWithType:@"com.example.MetalToolchain"];
        expect_cond([qErr respondsToSelector:@selector(queryMetaDataWithError:)], "responds to queryMetaDataWithError:");
        expect_cond(qErr.results == nil, "error query results starts nil");
        dispatch_semaphore_t sem2 = dispatch_semaphore_create(0);
        __block MAQueryResult gotRes2 = -1;
        __block BOOL gotNilErr2 = NO;
        __block BOOL insideResultsEmpty2 = NO;
        [qErr queryMetaDataWithError:^(MAQueryResult result, NSError *error) {
            gotRes2 = result;
            gotNilErr2 = (error == nil);
            NSArray *r = qErr.results;
            insideResultsEmpty2 = (r != nil && [r isKindOfClass:[NSArray class]] && r.count == 0);
            dispatch_semaphore_signal(sem2);
        }];
        long timedOut2 = dispatch_semaphore_wait(sem2, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
        if (timedOut2 == 0) {
            dispatch_release(sem2);
        }
        expect_cond(timedOut2 == 0, "queryMetaDataWithError: completion fired within timeout");
        expect_cond(gotRes2 == MAQuerySuccessful, "queryMetaDataWithError: passed MAQuerySuccessful");
        expect_cond(gotNilErr2, "queryMetaDataWithError: passed nil error");
        expect_cond(insideResultsEmpty2, "queryMetaDataWithError: results is empty NSArray inside completion");
        expect_cond(qErr.results != nil && qErr.results.count == 0, "queryMetaDataWithError: results remains empty NSArray after");
        [qErr release];

        // 6. nil completion blocks run safely, populate results, and release self cleanly.
        _Atomic int nilCbDeallocs = 0;
        BOOL nilCbResultsPopulated = NO;
        dispatch_semaphore_t semNil = dispatch_semaphore_create(0);
        @autoreleasepool {
            TrackedAssetQuery *qNilCb = [[TrackedAssetQuery alloc] initWithType:@"com.example.NilCb"
                                                                     deallocSem:semNil
                                                                        counter:&nilCbDeallocs
                                                                     resultsOut:&nilCbResultsPopulated];
            [qNilCb queryMetaData:nil];
            [qNilCb queryMetaDataWithError:nil];
            [qNilCb release];
        }
        long timedOutNil = dispatch_semaphore_wait(semNil, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
        if (timedOutNil == 0) {
            dispatch_release(semNil);
        }
        expect_cond(timedOutNil == 0, "nil-completion async queries drained and deallocated");
        expect_cond(atomic_load(&nilCbDeallocs) == 1, "nil-completion query deallocated once");
        expect_cond(nilCbResultsPopulated, "nil-completion query populated empty results before dealloc");

        // 7. initWithType:nil and default -init return valid instances and query cleanly.
        MAAssetQuery *qNilType = [[MAAssetQuery alloc] initWithType:nil];
        expect_cond(qNilType != nil, "initWithType:nil returns non-nil instance");
        expect_cond(qNilType.assetType == nil, "initWithType:nil leaves assetType nil");
        expect_cond(qNilType.results == nil, "initWithType:nil leaves results nil before query");
        expect_cond([qNilType queryMetaDataSync] == MAQuerySuccessful, "initWithType:nil queryMetaDataSync succeeds");
        expect_cond(qNilType.results != nil && qNilType.results.count == 0,
                    "initWithType:nil populates empty results on queryMetaDataSync");
        [qNilType release];

        MAAssetQuery *qDef = [[MAAssetQuery alloc] init];
        expect_cond(qDef != nil && qDef.assetType == nil && qDef.results == nil,
                    "default -init starts with nil assetType and nil results");
        [qDef release];

        // 8. Query released immediately after scheduling either async method stays alive
        //    through the callback and deallocates cleanly via dealloc semaphore.
        for (int mode = 0; mode < 2; mode++) {
            _Atomic int deallocCount = 0;
            _Atomic int *deallocPtr = &deallocCount;
            dispatch_semaphore_t cbSem = dispatch_semaphore_create(0);
            dispatch_semaphore_t deallocSem = dispatch_semaphore_create(0);
            __block BOOL aliveDuringCb = NO;
            @autoreleasepool {
                TrackedAssetQuery *qt = [[TrackedAssetQuery alloc] initWithType:@"com.example.Lifetime"
                                                                     deallocSem:deallocSem
                                                                        counter:deallocPtr
                                                                     resultsOut:NULL];
                if (mode == 0) {
                    [qt queryMetaData:^(MAQueryResult result) {
                        (void)result;
                        aliveDuringCb = (atomic_load(deallocPtr) == 0);
                        dispatch_semaphore_signal(cbSem);
                    }];
                } else {
                    [qt queryMetaDataWithError:^(MAQueryResult result, NSError *error) {
                        (void)result; (void)error;
                        aliveDuringCb = (atomic_load(deallocPtr) == 0);
                        dispatch_semaphore_signal(cbSem);
                    }];
                }
                [qt release];
            }
            long cbTimeout = dispatch_semaphore_wait(cbSem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
            long dTimeout = dispatch_semaphore_wait(deallocSem, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
            if (cbTimeout == 0) dispatch_release(cbSem);
            if (dTimeout == 0) dispatch_release(deallocSem);
            expect_cond(cbTimeout == 0, mode == 0 ? "released queryMetaData: fired" : "released queryMetaDataWithError: fired");
            expect_cond(aliveDuringCb, mode == 0 ? "query alive during queryMetaData: cb" : "query alive during queryMetaDataWithError: cb");
            expect_cond(dTimeout == 0 && atomic_load(&deallocCount) == 1,
                        mode == 0 ? "query deallocated after queryMetaData:" : "query deallocated after queryMetaDataWithError:");
        }

        // 9. Concurrent repeated queries and results reads do not race or crash.
        MAAssetQuery *qConc = [[MAAssetQuery alloc] initWithType:@"com.example.Concurrent"];
        dispatch_group_t grp = dispatch_group_create();
        _Atomic int concOk = 0;
        _Atomic int *concOkPtr = &concOk;
        for (int i = 0; i < 8; i++) {
            dispatch_group_enter(grp);
            [qConc queryMetaDataWithError:^(MAQueryResult result, NSError *error) {
                NSArray *r = qConc.results;
                if (result == MAQuerySuccessful && error == nil && r != nil && r.count == 0) {
                    atomic_fetch_add(concOkPtr, 1);
                }
                dispatch_group_leave(grp);
            }];
            (void)qConc.results;
        }
        long concTimeout = dispatch_group_wait(grp, dispatch_time(DISPATCH_TIME_NOW, 3 * NSEC_PER_SEC));
        if (concTimeout == 0) dispatch_release(grp);
        expect_cond(concTimeout == 0 && atomic_load(&concOk) == 8, "8 concurrent queryMetaDataWithError: calls all succeeded");
        [qConc release];
    }

    if (failures == 0) {
        printf("PASS: mobileasset-query\n");
        return 0;
    }
    fprintf(stderr, "FAILED: %d check(s)\n", failures);
    return 1;
}
