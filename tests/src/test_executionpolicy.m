// CFLAGS: -framework ExecutionPolicy -framework Foundation
// Copyright (C) 2026 Darling developers
//
// ExecutionPolicy.framework contract tests: EPErrorDomain, EPExecutionPolicy
// URL validation and local file exception handling, and EPDeveloperTool
// authorization status and async completion handler behavior.
#import <ExecutionPolicy/ExecutionPolicy.h>
#import <Foundation/Foundation.h>
#import <dispatch/dispatch.h>
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

static int g_failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL %d: %s\n", __LINE__, #cond); \
        g_failures++; \
    } \
} while (0)

static void checkError(NSError *error)
{
    CHECK(error != nil);
    CHECK([[error domain] isEqualToString:EPErrorDomain]);
    CHECK([error code] == EPErrorGeneric);
}

__attribute__((noinline))
static void invokeAsyncAccess(EPDeveloperTool *tool, dispatch_semaphore_t sem, pthread_t callerThread,
                              BOOL *calledOut, BOOL *grantedOut, BOOL *asyncOut)
{
    int stackSentinel = 0x5A5A;
    [tool requestDeveloperToolAccessWithCompletionHandler:^(BOOL granted) {
        *calledOut = (stackSentinel == 0x5A5A);
        *grantedOut = granted;
        *asyncOut = !pthread_equal(pthread_self(), callerThread);
        dispatch_semaphore_signal(sem);
    }];
}

int main(void)
{
    @autoreleasepool {
        CHECK(EPErrorDomain != nil);
        CHECK([EPErrorDomain isEqualToString:@"EPErrorDomain"]);
        CHECK(EPErrorGeneric == 1);
        CHECK(EPErrorNotADeveloperTool == 2);
        CHECK(EPDeveloperToolStatusNotDetermined == 0);
        CHECK(EPDeveloperToolStatusRestricted == 1);
        CHECK(EPDeveloperToolStatusDenied == 2);
        CHECK(EPDeveloperToolStatusAuthorized == 3);

        NSString *tempPath = [NSString stringWithFormat:@"/tmp/darling_ep_test_%d.tmp", (int)getpid()];
        NSData *emptyData = [NSData data];
        BOOL created = [[NSFileManager defaultManager] createFileAtPath:tempPath contents:emptyData attributes:nil];
        CHECK(created);

        NSURL *existingURL = [NSURL fileURLWithPath:tempPath];
        EPExecutionPolicy *policy = [[EPExecutionPolicy alloc] init];
        CHECK(policy != nil);

        CHECK([policy addPolicyExceptionForURL:existingURL error:NULL] == YES);

        NSError *err = nil;
        CHECK([policy addPolicyExceptionForURL:existingURL error:&err] == YES);
        CHECK(err == nil);

        NSError *sentinel = [NSError errorWithDomain:@"TestSentinel" code:99 userInfo:nil];
        NSError *preserved = sentinel;
        CHECK([policy addPolicyExceptionForURL:existingURL error:&preserved] == YES);
        CHECK(preserved == sentinel);

        NSURL *nilURL = nil;
        err = nil;
        CHECK([policy addPolicyExceptionForURL:nilURL error:&err] == NO);
        checkError(err);
        CHECK([policy addPolicyExceptionForURL:nilURL error:NULL] == NO);

        NSURL *webURL = [NSURL URLWithString:@"https://example.com"];
        err = nil;
        CHECK([policy addPolicyExceptionForURL:webURL error:&err] == NO);
        checkError(err);

        NSURL *missingURL = [NSURL fileURLWithPath:@"/nonexistent/darling/ep/path"];
        err = nil;
        CHECK([policy addPolicyExceptionForURL:missingURL error:&err] == NO);
        checkError(err);

        err = nil;
        CHECK([policy addPolicyExceptionForURL:(NSURL *)@"not-a-url" error:&err] == NO);
        checkError(err);

        NSString *tempDir = [NSString stringWithFormat:@"/tmp/darling_ep_dir_%d", (int)getpid()];
        CHECK([[NSFileManager defaultManager] createDirectoryAtPath:tempDir withIntermediateDirectories:NO attributes:nil error:NULL]);
        err = nil;
        CHECK([policy addPolicyExceptionForURL:[NSURL fileURLWithPath:tempDir] error:&err] == YES && err == nil);
        [[NSFileManager defaultManager] removeItemAtPath:tempDir error:NULL];

        [[NSFileManager defaultManager] removeItemAtPath:tempPath error:NULL];
        [policy release];

        EPDeveloperTool *tool = [[EPDeveloperTool alloc] init];
        CHECK(tool != nil);
        CHECK(tool.authorizationStatus == EPDeveloperToolStatusAuthorized);
        CHECK([tool authorizationStatus] == EPDeveloperToolStatusAuthorized);

        void (^nilHandler)(BOOL) = nil;
        [tool requestDeveloperToolAccessWithCompletionHandler:nilHandler];

        dispatch_semaphore_t sem = dispatch_semaphore_create(0);
        pthread_t callerThread = pthread_self();
        BOOL callbackCalled = NO;
        BOOL callbackGranted = NO;
        BOOL callbackAsync = NO;

        invokeAsyncAccess(tool, sem, callerThread, &callbackCalled, &callbackGranted, &callbackAsync);

        long waitResult = dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
        CHECK(waitResult == 0);
        CHECK(callbackCalled == YES);
        CHECK(callbackGranted == YES);
        CHECK(callbackAsync == YES);

        dispatch_release(sem);
        [tool release];
    }

    if (g_failures == 0) {
        printf("PASS\n");
    }
    return g_failures ? 1 : 0;
}
