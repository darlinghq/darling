/*
 * Copyright (C) 2026 Darling Developers
 *
 * Runtime checks for PKHost continuous plug-in discovery and cancellation.
 *
 * Clean-room sources: Darling PlugInKit source and macOS 26.1 black-box
 * probe X55. No Apple binary or private source was read.
 */

#import <Foundation/Foundation.h>
#import <PlugInKit/PlugInKit.h>
#import <objc/runtime.h>
#include <dispatch/dispatch.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int gFailures = 0;

#define CHECK(condition) do { \
    if (!(condition)) { \
        printf("FAIL line %d: %s\n", __LINE__, #condition); \
        gFailures++; \
    } \
} while (0)

static id startScopedDiscovery(PKHost *host,
                               NSDictionary *attributes,
                               dispatch_semaphore_t sem,
                               int *outCount,
                               BOOL *outNonNilArray,
                               BOOL *outNilError)
{
    NSString *marker = [NSString stringWithFormat:@"scoped-%d", 42];
    return [host continuouslyDiscoverPlugInsForAttributes:attributes
                                                    flags:0
                                                    found:^(NSArray *plugIns, NSError *error) {
        if (marker.length > 0) {
            *outNonNilArray = (plugIns != nil && [plugIns isKindOfClass:[NSArray class]]);
            *outCount = (int)[plugIns count];
            *outNilError = (error == nil);
        }
        dispatch_semaphore_signal(sem);
    }];
}

int main(void)
{
    int stderrPipe[2] = {-1, -1};
    int savedStderr = -1;
    if (pipe(stderrPipe) == 0) {
        fflush(stderr);
        savedStderr = dup(STDERR_FILENO);
        if (savedStderr >= 0) {
            dup2(stderrPipe[1], STDERR_FILENO);
        }
        close(stderrPipe[1]);
        stderrPipe[1] = -1;
    }

    @autoreleasepool {
        PKHost *host = [PKHost defaultHost];
        CHECK(host != nil);
        CHECK([host isKindOfClass:[PKHost class]]);
        CHECK(host == [PKHost defaultHost]);

        SEL discoverSel = @selector(continuouslyDiscoverPlugInsForAttributes:flags:found:);
        SEL cancelSel = @selector(cancelPlugInDiscovery:);
        CHECK([PKHost instancesRespondToSelector:discoverSel]);
        CHECK([PKHost instancesRespondToSelector:cancelSel]);

        Method discoverMethod = class_getInstanceMethod([PKHost class], discoverSel);
        Method cancelMethod = class_getInstanceMethod([PKHost class], cancelSel);
        CHECK(discoverMethod != NULL);
        CHECK(cancelMethod != NULL);
        if (discoverMethod != NULL) {
            const char *enc = method_getTypeEncoding(discoverMethod);
            CHECK(enc != NULL && enc[0] == '@');
        }
        if (cancelMethod != NULL) {
            const char *enc = method_getTypeEncoding(cancelMethod);
            CHECK(enc != NULL && enc[0] == 'v');
        }

        // 1. Valid attributes dict fires empty discovery (@[], nil) asynchronously, then cancel.
        dispatch_semaphore_t sem1 = dispatch_semaphore_create(0);
        __block BOOL fired1 = NO;
        __block BOOL nonNilArray1 = NO;
        __block NSUInteger count1 = 999;
        __block BOOL nilError1 = NO;

        NSDictionary *attrs = [NSDictionary dictionaryWithObject:@"com.example.nonexistent"
                                                          forKey:@"NSExtensionPointName"];
        id token1 = [host continuouslyDiscoverPlugInsForAttributes:attrs
                                                             flags:0
                                                             found:^(NSArray *plugIns, NSError *error) {
            fired1 = YES;
            nonNilArray1 = (plugIns != nil && [plugIns isKindOfClass:[NSArray class]]);
            count1 = [plugIns count];
            nilError1 = (error == nil);
            dispatch_semaphore_signal(sem1);
        }];
        CHECK(token1 != nil);
        CHECK([token1 isKindOfClass:[PKDiscoveryDriver class]]);

        long wait1 = dispatch_semaphore_wait(sem1, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
        CHECK(wait1 == 0);
        CHECK(fired1);
        CHECK(nonNilArray1);
        CHECK(count1 == 0);
        CHECK(nilError1);

        [host cancelPlugInDiscovery:token1];
        CHECK([(PKDiscoveryDriver *)token1 isCancelled]);
        // Repeated cancel must be a safe no-op.
        [host cancelPlugInDiscovery:token1];
        CHECK([(PKDiscoveryDriver *)token1 isCancelled]);
        dispatch_release(sem1);

        // 2. Stack-block copy outlives creating scope.
        dispatch_semaphore_t semScoped = dispatch_semaphore_create(0);
        int scopedCount = -1;
        BOOL scopedArray = NO;
        BOOL scopedNilErr = NO;
        id scopedToken = startScopedDiscovery(host, attrs, semScoped, &scopedCount, &scopedArray, &scopedNilErr);
        CHECK(scopedToken != nil);
        CHECK([scopedToken isKindOfClass:[PKDiscoveryDriver class]]);
        CHECK(dispatch_semaphore_wait(semScoped, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0);
        CHECK(scopedArray);
        CHECK(scopedCount == 0);
        CHECK(scopedNilErr);
        [host cancelPlugInDiscovery:scopedToken];
        dispatch_release(semScoped);

        // 3. Immediate cancel before async firing and deterministic cancel-before-start.
        __block volatile int32_t cancelFired = 0;
        id cancelToken = [host continuouslyDiscoverPlugInsForAttributes:attrs
                                                                   flags:0
                                                                   found:^(NSArray *plugIns, NSError *error) {
            (void)plugIns;
            (void)error;
            __sync_fetch_and_add(&cancelFired, 1);
        }];
        [host cancelPlugInDiscovery:cancelToken];
        CHECK(cancelToken != nil);
        CHECK([cancelToken isKindOfClass:[PKDiscoveryDriver class]]);
        CHECK([(PKDiscoveryDriver *)cancelToken isCancelled]);
        usleep(50000);
        CHECK(__sync_fetch_and_add(&cancelFired, 0) == 0);

        __block int32_t deterministicFired = 0;
        PKDiscoveryDriver *driver = [[PKDiscoveryDriver alloc] initWithAttributes:attrs
                                                                            flags:0
                                                                            found:^(NSArray *plugIns, NSError *error) {
            (void)plugIns;
            (void)error;
            __sync_fetch_and_add(&deterministicFired, 1);
        }];
        [driver cancel];
        [driver start];
        usleep(50000);
        CHECK([driver isCancelled]);
        CHECK(__sync_fetch_and_add(&deterministicFired, 0) == 0);
        [driver release];

        // 4. attributes:nil still returns non-nil PKDiscoveryDriver and fires empty discovery.
        dispatch_semaphore_t semNilAttr = dispatch_semaphore_create(0);
        __block BOOL firedNilAttr = NO;
        __block BOOL arrayNilAttr = NO;
        __block NSUInteger countNilAttr = 999;
        __block BOOL errNilAttr = NO;
        id nilAttrToken = [host continuouslyDiscoverPlugInsForAttributes:nil
                                                                     flags:0
                                                                     found:^(NSArray *plugIns, NSError *error) {
            firedNilAttr = YES;
            arrayNilAttr = (plugIns != nil && [plugIns isKindOfClass:[NSArray class]]);
            countNilAttr = [plugIns count];
            errNilAttr = (error == nil);
            dispatch_semaphore_signal(semNilAttr);
        }];
        CHECK(nilAttrToken != nil);
        CHECK([nilAttrToken isKindOfClass:[PKDiscoveryDriver class]]);
        CHECK(dispatch_semaphore_wait(semNilAttr, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0);
        CHECK(firedNilAttr);
        CHECK(arrayNilAttr);
        CHECK(countNilAttr == 0);
        CHECK(errNilAttr);
        [host cancelPlugInDiscovery:nilAttrToken];
        dispatch_release(semNilAttr);

        // 5. found:nil and both nil still return non-nil PKDiscoveryDriver.
        id nilFoundToken = [host continuouslyDiscoverPlugInsForAttributes:attrs flags:0 found:nil];
        CHECK(nilFoundToken != nil);
        CHECK([nilFoundToken isKindOfClass:[PKDiscoveryDriver class]]);
        [host cancelPlugInDiscovery:nilFoundToken];
        CHECK([(PKDiscoveryDriver *)nilFoundToken isCancelled]);

        id bothNilToken = [host continuouslyDiscoverPlugInsForAttributes:nil flags:0 found:nil];
        CHECK(bothNilToken != nil);
        CHECK([bothNilToken isKindOfClass:[PKDiscoveryDriver class]]);
        [host cancelPlugInDiscovery:bothNilToken];
        CHECK([(PKDiscoveryDriver *)bothNilToken isCancelled]);

        // 6. cancelPlugInDiscovery:nil and wrong-class object are safe no-ops.
        [host cancelPlugInDiscovery:nil];
        [host cancelPlugInDiscovery:@"not-a-discovery-driver"];
    }

    if (savedStderr >= 0) {
        fflush(stderr);
        dup2(savedStderr, STDERR_FILENO);
        close(savedStderr);

        char buf[4096];
        size_t total = 0;
        ssize_t n;
        while (total + 1 < sizeof(buf) && (n = read(stderrPipe[0], buf + total, sizeof(buf) - 1 - total)) > 0) {
            total += (size_t)n;
        }
        buf[total] = '\0';
        close(stderrPipe[0]);
        if (total > 0) {
            fwrite(buf, 1, total, stderr);
        }
        CHECK(strstr(buf, "Stub called:") == NULL);
    } else if (stderrPipe[0] >= 0) {
        close(stderrPipe[0]);
    }

    if (gFailures == 0) {
        printf("PASS: pluginkit_continuous_discovery\n");
    } else {
        printf("FAIL: %d check(s) failed\n", gFailures);
    }
    return gFailures == 0 ? 0 : 1;
}
