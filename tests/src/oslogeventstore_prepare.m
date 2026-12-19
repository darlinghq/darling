// CFLAGS: -framework Foundation -fno-objc-arc
// Copyright (C) 2026 Darling Developers
//
// -[OSLogEventStore prepareWithCompletionHandler:] and -setUpgradeConfirmationHandler: on the local store.
// Behaviour from black-box macOS 26.1 probe X62. Marker: oslogeventstore-prepare-x62.
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <pthread.h>
#include <unistd.h>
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
- (id)source;
- (void)setEventHandler:(void (^)(id event))handler;
- (void)setInvalidationHandler:(void (^)(unsigned long long reason, id arg))handler;
- (unsigned long long)flags;
- (void)activateStreamFromDate:(NSDate *)date;
- (void)activateStreamFromDate:(NSDate *)date toDate:(NSDate *)toDate;
- (void)activateStreamFromLastBoot;
- (void)setFilterPredicate:(NSPredicate *)predicate;
- (void)setFlags:(unsigned long long)flags;
- (void)invalidate;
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
// The type encodings carry the frame offsets of a 64-bit process, which is what the macOS probe observed;
// a 32-bit slice lays the arguments out differently, so only 64-bit processes compare the strings.
#ifdef __LP64__
#define ENCODING_MATCHES(method, text) (strcmp(method_getTypeEncoding(method), (text)) == 0)
#else
#define ENCODING_MATCHES(method, text) 1
#endif
        test_check(prepM != NULL && ENCODING_MATCHES(prepM, "v24@0:8@?16"),
                   "prepareWithCompletionHandler: exists with type encoding v24@0:8@?16");
        test_check(upM != NULL && ENCODING_MATCHES(upM, "v24@0:8@?16"),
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

        // OSLogEventStream, behaviour from black-box probe X95. Marker: oslogeventstream-x95.
        printf("marker: oslogeventstream-x95\nmarker: oslogeventstream-x97\n");
        __block id src = nil;
        [store prepareWithCompletionHandler:^(id source, NSError *error) { src = [source retain]; }];
        Class streamCls = objc_getClass("OSLogEventStream");
        test_check(streamCls != Nil && class_getSuperclass(streamCls) == objc_getClass("OSLogEventStreamBase"),
                   "OSLogEventStream superclass is OSLogEventStreamBase");
        char skipEnc[32];
        snprintf(skipEnc, sizeof skipEnc, "@28@0:8@16%s24", @encode(BOOL));
        struct { SEL sel; const char *enc; } sels[] = {
            { @selector(initWithSource:), "@24@0:8@16" },
            { @selector(initWithSource:skipNonSignpostFiles:), skipEnc },
            { @selector(setEventHandler:), "v24@0:8@?16" },
            { @selector(setInvalidationHandler:), "v24@0:8@?16" },
            { @selector(setFilterPredicate:), "v24@0:8@16" },
            { @selector(setFlags:), "v24@0:8Q16" },
            { @selector(flags), "Q16@0:8" },
            { sel_registerName("activateStreamFromDate:"), "v24@0:8@16" },
            { sel_registerName("activateStreamFromDate:toDate:"), "v32@0:8@16@24" },
            { sel_registerName("activateStreamFromLastBoot"), "v16@0:8" },
            { @selector(invalidate), "v16@0:8" },
            { @selector(source), "@16@0:8" },
        };
        BOOL encOk = streamCls != Nil;
        for (size_t i = 0; encOk && i < sizeof(sels) / sizeof(sels[0]); i++) {
            Method m = class_getInstanceMethod(streamCls, sels[i].sel);
            BOOL ok = m != NULL && ENCODING_MATCHES(m, sels[i].enc);
            if (!ok) printf("  bad encoding for %s\n", sel_getName(sels[i].sel));
            encOk = encOk && ok;
        }
        test_check(encOk, "OSLogEventStream selectors have the X95 type encodings");
        test_check(streamCls != Nil && class_getInstanceMethod(streamCls, sel_registerName("activate")) == NULL,
                   "OSLogEventStream has no activate method");
        Class baseCls = objc_getClass("OSLogEventStreamBase");
        if (streamCls != Nil && baseCls != Nil) {
            SEL own[] = { @selector(flags), @selector(setFlags:) };
            BOOL declOk = YES;
            for (int i = 0; i < 2; i++) {
                Method mb = class_getInstanceMethod(baseCls, own[i]);
                declOk = declOk && mb != NULL && mb == class_getInstanceMethod(streamCls, own[i]);
            }
            test_check(declOk, "flags and setFlags: are declared on OSLogEventStreamBase and inherited");
            SEL act[] = { sel_registerName("activateStreamFromDate:"), sel_registerName("activateStreamFromDate:toDate:"),
                          sel_registerName("activateStreamFromLastBoot") };
            BOOL actOk = YES;
            for (int i = 0; i < 3; i++)
                actOk = actOk && class_getInstanceMethod(baseCls, act[i]) == NULL && class_getInstanceMethod(streamCls, act[i]) != NULL;
            test_check(actOk, "activateStream* are declared on OSLogEventStream only");
        } else {
            test_check(NO, "OSLogEventStream and OSLogEventStreamBase exist");
        }
        if (streamCls != Nil && src != nil) {
            for (int skip = 0; skip <= 1; skip++) {
                id st = [[streamCls alloc] initWithSource:src skipNonSignpostFiles:skip];
                test_check(st != nil && [st isKindOfClass:streamCls], "initWithSource:skipNonSignpostFiles: returns an OSLogEventStream");
                test_check(st != nil && [st source] == src, "-source returns the same source object");
                __block int inval = 0;
                [st setEventHandler:^(id e) {}];
                [st setFilterPredicate:[NSPredicate predicateWithValue:YES]];
                test_check([st flags] == 0, "flags default to 0");
                [st setFlags:5];
                test_check([st flags] == 5, "flags round-trip");
                [st setInvalidationHandler:^(unsigned long long r, id a) { inval++; }];
                [st invalidate];
                [st invalidate];
                test_check(inval == 1, "invalidate ran without crashing and called the invalidation handler once");
                [st release];

                // X97: activation returns at once, delivers nothing, then invalidates with reason 5 within 2 s.
                id st2 = [[streamCls alloc] initWithSource:src skipNonSignpostFiles:skip];
                __block volatile int fired = 0;
                __block volatile unsigned long long reason = 0;
                __block volatile int events = 0;
                [st2 setEventHandler:^(id e) { events++; }];
                [st2 setInvalidationHandler:^(unsigned long long r, id a) { reason = r; fired++; }];
                [st2 activateStreamFromDate:[NSDate dateWithTimeIntervalSinceNow:1]];
                [st2 activateStreamFromLastBoot];
                NSDate *end = [NSDate dateWithTimeIntervalSinceNow:2];
                while (fired == 0 && [end timeIntervalSinceNow] > 0) usleep(20000);
                usleep(100000);
                test_check(fired == 1 && reason == 5, "invalidation handler fired once with reason 5 within 2 s");
                [st2 invalidate];
                test_check(fired == 1 && events == 0, "invalidate after self-invalidation does not fire again; no events");
                [st2 release];
            }
        } else {
            test_check(NO, "OSLogEventStream and a prepared source are available");
        }
        [src release];
    }
    return g_fail;
}
