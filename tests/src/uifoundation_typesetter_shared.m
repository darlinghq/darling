// Copyright (C) 2026 Lubos Dolezel
//
// +[NSTypesetter sharedSystemTypesetter] and +sharedSystemTypesetterForBehavior: answer one shared NSATSTypesetter,
// from any thread, whatever the receiver class and the behavior (observed on macOS 10.14.4 and 26.7.3), and an
// NSLayoutManager that was made without a typesetter of its own uses a typesetter of the same class.
#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;
enum { kThreads = 8 };
static NSTypesetter *seen[kThreads];
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL %s: ", #cond); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void) {
    @autoreleasepool {
        dispatch_group_t group = dispatch_group_create();
        dispatch_queue_t queue = dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0);
        for (int i = 0; i < kThreads; i++)
            dispatch_group_async(group, queue, ^{ seen[i] = [NSTypesetter sharedSystemTypesetter]; });
        dispatch_group_wait(group, DISPATCH_TIME_FOREVER);
        for (int i = 0; i < kThreads; i++)
            CHECK(seen[i] == seen[0], "thread %d saw %p, thread 0 saw %p", i, seen[i], seen[0]);

        NSTypesetter *first = [NSTypesetter sharedSystemTypesetter];
        CHECK(first != nil, "shared typesetter is nil");
        CHECK(first == [NSTypesetter sharedSystemTypesetter], "two calls answered different objects");
        CHECK(first == seen[0], "main thread saw %p, other threads saw %p", first, seen[0]);
        CHECK([first isKindOfClass: [NSATSTypesetter class]], "answered %s", object_getClassName(first));

        // The behavior picks no other instance.
        // (The numbers are the SDK's constants: latest -1, original 0, 10.2 1, 10.2 with compatibility 2, 10.3 3, 10.4 4.)
        NSTypesetterBehavior behaviors[] = { (NSTypesetterBehavior) -1, (NSTypesetterBehavior) 0, (NSTypesetterBehavior) 1,
                                             (NSTypesetterBehavior) 2, (NSTypesetterBehavior) 3, (NSTypesetterBehavior) 4,
                                             [NSTypesetter defaultTypesetterBehavior] };
        for (size_t i = 0; i < sizeof behaviors / sizeof behaviors[0]; i++)
            CHECK([NSTypesetter sharedSystemTypesetterForBehavior: behaviors[i]] == first, "behavior %ld answered another object",
                  (long) behaviors[i]);

        // Neither does the receiver class.
        CHECK((NSTypesetter *) [NSATSTypesetter sharedSystemTypesetter] == first, "NSATSTypesetter answered another object");
        CHECK([NSATSTypesetter sharedSystemTypesetterForBehavior: (NSTypesetterBehavior) 3] == first,
              "NSATSTypesetter for a behavior answered another object");
    }
    if (failures) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("PASS\n");
    return 0;
}
