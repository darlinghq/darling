// Copyright (C) 2026 Lubos Dolezel
//
// The deprecated -authenticateWithCompletionHandler: of GKLocalPlayer, for a player who is not signed in: the handler is
// called once, later, on the main thread, with an error, and the player stays unauthenticated.

#import <GameKit/GameKit.h>
#include <stdio.h>

static int calls, failures;

int main(void) {
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    GKLocalPlayer *player = [GKLocalPlayer localPlayer];

    [player authenticateWithCompletionHandler: nil];
    [player authenticateWithCompletionHandler: ^(NSError *error) {
        calls++;
        if (![NSThread isMainThread] || error == nil || ![[error domain] isEqual: GKErrorDomain])
            failures++;
    }];
    if (calls != 0)
        failures++; // not from within the call

    NSDate *limit = [NSDate dateWithTimeIntervalSinceNow: 10];
    while (calls == 0 && [limit timeIntervalSinceNow] > 0)
        [[NSRunLoop currentRunLoop] runMode: NSDefaultRunLoopMode beforeDate: [NSDate dateWithTimeIntervalSinceNow: 0.05]];
    [[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.2]];

    BOOL passed = calls == 1 && failures == 0 && ![player isAuthenticated];
    printf("%s: gamekit_authenticate (%d calls, %d failures)\n", passed ? "PASS" : "FAIL", calls, failures);
    [pool drain];
    return passed ? 0 : 1;
}
