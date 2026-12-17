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

@interface PKTestDiscoveryResult : NSObject {
@public
    dispatch_semaphore_t _sem;
    BOOL _fired;
    BOOL _nonNilArray;
    NSUInteger _count;
    BOOL _nilError;
}

- (void)recordPlugIns:(NSArray *)plugIns error:(NSError *)error;

@end

@implementation PKTestDiscoveryResult

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _sem = dispatch_semaphore_create(0);
        _fired = NO;
        _nonNilArray = NO;
        _count = 999;
        _nilError = NO;
    }
    return self;
}

- (void)dealloc
{
    if (_sem != NULL) {
        dispatch_release(_sem);
        _sem = NULL;
    }
    [super dealloc];
}

- (void)recordPlugIns:(NSArray *)plugIns error:(NSError *)error
{
    _fired = YES;
    _nonNilArray = (plugIns != nil && [plugIns isKindOfClass:[NSArray class]]);
    _count = [plugIns count];
    _nilError = (error == nil);
    dispatch_semaphore_signal(_sem);
}

@end

static void checkEmptyDiscovery(PKTestDiscoveryResult *res)
{
    long wait = dispatch_semaphore_wait(res->_sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
    CHECK(wait == 0);
    if (wait == 0) {
        CHECK(res->_fired);
        CHECK(res->_nonNilArray);
        CHECK(res->_count == 0);
        CHECK(res->_nilError);
    }
}

static id startScopedDiscovery(PKHost *host,
                               NSDictionary *attributes,
                               PKTestDiscoveryResult *result)
{
    id token = nil;
    @autoreleasepool {
        NSString *marker = [NSString stringWithFormat:@"scoped-%d", 42];
        token = [[host continuouslyDiscoverPlugInsForAttributes:attributes
                                                        flags:0
                                                        found:^(NSArray *plugIns, NSError *error) {
            if ([marker length] > 0) {
                [result recordPlugIns:plugIns error:error];
            } else {
                dispatch_semaphore_signal(result->_sem);
            }
        }] retain];
    }
    return [token autorelease];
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
        PKTestDiscoveryResult *res1 = [[PKTestDiscoveryResult alloc] init];
        NSDictionary *attrs = [NSDictionary dictionaryWithObject:@"com.example.nonexistent"
                                                          forKey:@"NSExtensionPointName"];
        id token1 = [host continuouslyDiscoverPlugInsForAttributes:attrs
                                                             flags:0
                                                             found:^(NSArray *plugIns, NSError *error) {
            [res1 recordPlugIns:plugIns error:error];
        }];
        CHECK(token1 != nil);
        CHECK([token1 isKindOfClass:[PKDiscoveryDriver class]]);
        checkEmptyDiscovery(res1);

        [host cancelPlugInDiscovery:token1];
        CHECK([(PKDiscoveryDriver *)token1 isCancelled]);
        // Repeated cancel must be a safe no-op.
        [host cancelPlugInDiscovery:token1];
        CHECK([(PKDiscoveryDriver *)token1 isCancelled]);
        [res1 release];

        // 2. Stack-block copy outlives creating scope and inner autorelease pool.
        PKTestDiscoveryResult *scopedRes = [[PKTestDiscoveryResult alloc] init];
        id scopedToken = startScopedDiscovery(host, attrs, scopedRes);
        CHECK(scopedToken != nil);
        CHECK([scopedToken isKindOfClass:[PKDiscoveryDriver class]]);
        checkEmptyDiscovery(scopedRes);
        [host cancelPlugInDiscovery:scopedToken];
        [scopedRes release];

        // 3. Post-start cancel is safe/idempotent, and cancel-before-start suppresses callback deterministically.
        __block int32_t postStartFired = 0;
        id cancelToken = [host continuouslyDiscoverPlugInsForAttributes:attrs
                                                                   flags:0
                                                                   found:^(NSArray *plugIns, NSError *error) {
            (void)plugIns;
            (void)error;
            __sync_fetch_and_add(&postStartFired, 1);
        }];
        [host cancelPlugInDiscovery:cancelToken];
        [host cancelPlugInDiscovery:cancelToken];
        CHECK(cancelToken != nil);
        CHECK([cancelToken isKindOfClass:[PKDiscoveryDriver class]]);
        CHECK([(PKDiscoveryDriver *)cancelToken isCancelled]);
        usleep(50000);
        int32_t postStartCount = __sync_fetch_and_add(&postStartFired, 0);
        CHECK(postStartCount == 0 || postStartCount == 1);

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
        PKTestDiscoveryResult *nilAttrRes = [[PKTestDiscoveryResult alloc] init];
        id nilAttrToken = [host continuouslyDiscoverPlugInsForAttributes:nil
                                                                     flags:0
                                                                     found:^(NSArray *plugIns, NSError *error) {
            [nilAttrRes recordPlugIns:plugIns error:error];
        }];
        CHECK(nilAttrToken != nil);
        CHECK([nilAttrToken isKindOfClass:[PKDiscoveryDriver class]]);
        checkEmptyDiscovery(nilAttrRes);
        [host cancelPlugInDiscovery:nilAttrToken];
        [nilAttrRes release];

        // 5. Non-NSDictionary attributes are safely ignored without crashing.
        PKTestDiscoveryResult *badAttrRes = [[PKTestDiscoveryResult alloc] init];
        id badAttrToken = [host continuouslyDiscoverPlugInsForAttributes:(NSDictionary *)@"invalid-attributes"
                                                                     flags:0
                                                                     found:^(NSArray *plugIns, NSError *error) {
            [badAttrRes recordPlugIns:plugIns error:error];
        }];
        CHECK(badAttrToken != nil);
        CHECK([badAttrToken isKindOfClass:[PKDiscoveryDriver class]]);
        checkEmptyDiscovery(badAttrRes);
        [host cancelPlugInDiscovery:badAttrToken];
        [badAttrRes release];

        // 6. Dropping an autoreleased token immediately in an inner pool still lets async dispatch finish safely.
        PKTestDiscoveryResult *dropRes = [[PKTestDiscoveryResult alloc] init];
        @autoreleasepool {
            id droppedToken = [host continuouslyDiscoverPlugInsForAttributes:attrs
                                                                       flags:0
                                                                       found:^(NSArray *plugIns, NSError *error) {
                [dropRes recordPlugIns:plugIns error:error];
            }];
            CHECK(droppedToken != nil);
            CHECK([droppedToken isKindOfClass:[PKDiscoveryDriver class]]);
        }
        checkEmptyDiscovery(dropRes);
        [dropRes release];

        // 7. found:nil and both nil still return non-nil PKDiscoveryDriver.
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

        // 8. cancelPlugInDiscovery:nil and wrong-class object are safe no-ops.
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
