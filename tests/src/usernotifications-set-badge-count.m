// CFLAGS: -framework Foundation -framework UserNotifications
// Copyright (C) 2026 Lubos Dolezel
//
// Guest test: -[UNUserNotificationCenter setBadgeCount:withCompletionHandler:] (macOS 13) accepts a count and calls
// its handler once, asynchronously, with no error; a nil handler is allowed.
#import <Foundation/Foundation.h>
#import <UserNotifications/UserNotifications.h>
#include <stdio.h>

int main(void)
{
    @autoreleasepool {
        UNUserNotificationCenter *center = [UNUserNotificationCenter currentNotificationCenter];
        __block int calls = 0;
        __block BOOL returned = NO;
        __block BOOL sawError = NO, synchronous = NO;
        [center setBadgeCount:3 withCompletionHandler:^(NSError *error) {
            synchronous = [NSThread isMainThread] && !returned;
            sawError = error != nil;
            calls++;
        }];
        returned = YES;
        [center setBadgeCount:0 withCompletionHandler:nil];
        NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:5];
        while (calls == 0 && [deadline timeIntervalSinceNow] > 0)
            [[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.1]];
        BOOL ok = !synchronous && calls == 1 && !sawError;
        printf("%s: setBadgeCount:withCompletionHandler:\n", ok ? "PASS" : "FAIL");
        return ok ? 0 : 1;
    }
}
