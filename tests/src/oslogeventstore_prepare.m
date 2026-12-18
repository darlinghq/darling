// CFLAGS: -framework Foundation -fno-objc-arc
// Copyright (C) 2026 Darling Developers
//
// -[OSLogEventStore prepareWithCompletionHandler:] and -setUpgradeConfirmationHandler: on the local store.
// Behaviour from black-box macOS 26.1 probe X62. Marker: oslogeventstore-prepare-x62.
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>

static int g_fail = 0;
static void test_check(BOOL ok, const char *msg)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", msg);
    if (!ok) g_fail = 1;
}

@interface NSObject (OSLogPrepareTest)
+ (id)localStore;
- (void)setUpgradeConfirmationHandler:(BOOL (^)(void))handler;
- (void)prepareWithCompletionHandler:(void (^)(id source, NSError *error))handler;
@end

int main(void)
{
    printf("marker: oslogeventstore-prepare-x62\n");
    @autoreleasepool {
        void *h = dlopen("/System/Library/PrivateFrameworks/LoggingSupport.framework/LoggingSupport", RTLD_NOW);
        test_check(h != NULL, "LoggingSupport loads");
        Class storeCls = objc_getClass("OSLogEventStore");
        Class sourceCls = objc_getClass("OSLogEventSource");
        test_check(storeCls != Nil && sourceCls != Nil, "OSLogEventStore and OSLogEventSource exist");
        if (storeCls == Nil || sourceCls == Nil) return 1;

        id store = [storeCls localStore];
        test_check(store != nil && [store isKindOfClass:storeCls], "+localStore returns a store");
        test_check(strcmp(class_getName([store class]), "OSLogEventLocalStore") == 0, "+localStore returns an OSLogEventLocalStore");
        Method prepM = class_getInstanceMethod(storeCls, @selector(prepareWithCompletionHandler:));
        Method upM = class_getInstanceMethod(storeCls, @selector(setUpgradeConfirmationHandler:));
        test_check(prepM != NULL && strcmp(method_getTypeEncoding(prepM), "v24@0:8@?16") == 0,
                   "prepareWithCompletionHandler: exists with type encoding v24@0:8@?16");
        test_check(upM != NULL && strcmp(method_getTypeEncoding(upM), "v24@0:8@?16") == 0,
                   "setUpgradeConfirmationHandler: exists with type encoding v24@0:8@?16");
        if (prepM == NULL || upM == NULL) return 1;

        __block int upgradeCalls = 0;
        [store setUpgradeConfirmationHandler:^BOOL{ upgradeCalls++; return NO; }];

        __block BOOL called = NO, onCallingThread = NO, sourceOk = NO, errNil = NO;
        pthread_t caller = pthread_self();
        [store prepareWithCompletionHandler:^(id source, NSError *error) {
            called = YES;
            onCallingThread = pthread_equal(pthread_self(), caller) != 0;
            sourceOk = [source isKindOfClass:sourceCls];
            errNil = (error == nil);
        }];
        test_check(called, "prepare handler ran before prepare returned");
        test_check(onCallingThread, "prepare handler ran on the calling thread");
        test_check(sourceOk, "prepare handler got an OSLogEventSource");
        test_check(errNil, "prepare handler got a nil error");
        test_check(upgradeCalls == 0, "upgrade confirmation handler never called");
        [store setUpgradeConfirmationHandler:nil];
        [store prepareWithCompletionHandler:nil];
        test_check(YES, "nil handlers accepted");
    }
    return g_fail;
}
