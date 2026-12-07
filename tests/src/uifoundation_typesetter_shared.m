// Copyright (C) 2026 Lubos Dolezel
//
// +[NSTypesetter sharedSystemTypesetter] and +sharedSystemTypesetterForBehavior: answer one shared instance
// (per behavior, and per receiving class), from any thread; the subclass that overrides the method keeps its own.
#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;
enum { kThreads = 8 };
static NSTypesetter *seen[kThreads];
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL %s: ", #cond); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void) {
    @autoreleasepool {
        NSTypesetterBehavior latest = NSTypesetterLatestBehavior;
        NSTypesetterBehavior other = (NSTypesetterBehavior) 2;

        dispatch_group_t group = dispatch_group_create();
        dispatch_queue_t queue = dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0);
        for (int i = 0; i < kThreads; i++)
            dispatch_group_async(group, queue, ^{ seen[i] = [NSTypesetter sharedSystemTypesetter]; });
        dispatch_group_wait(group, DISPATCH_TIME_FOREVER);
        for (int i = 0; i < kThreads; i++)
            CHECK(seen[i] == seen[0], "thread %d saw %p, thread 0 saw %p", i, seen[i], seen[0]);

        NSTypesetter *first = [NSTypesetter sharedSystemTypesetter];
        NSTypesetter *second = [NSTypesetter sharedSystemTypesetter];
        CHECK(first != nil, "shared typesetter is nil");
        CHECK(first == second, "two calls answered %p and %p", first, second);
        CHECK(first == seen[0], "main thread saw %p, other threads saw %p", first, seen[0]);

        NSTypesetter *forDefault = [NSTypesetter sharedSystemTypesetterForBehavior: [NSTypesetter defaultTypesetterBehavior]];
        CHECK(forDefault == first, "sharedSystemTypesetter is %p, for the default behavior %p", first, forDefault);

        NSTypesetter *forLatest = [NSTypesetter sharedSystemTypesetterForBehavior: latest];
        CHECK(forLatest == [NSTypesetter sharedSystemTypesetterForBehavior: latest], "same behavior answered two objects");
        NSTypesetter *forOther = [NSTypesetter sharedSystemTypesetterForBehavior: other];
        CHECK(forOther != nil, "no typesetter for behavior %ld", (long) other);
        CHECK(forOther == [NSTypesetter sharedSystemTypesetterForBehavior: other], "same behavior answered two objects");
        CHECK([forOther typesetterBehavior] == other, "behavior %ld instance reports %ld", (long) other,
              (long) [forOther typesetterBehavior]);
        CHECK([forLatest typesetterBehavior] == latest, "behavior %ld instance reports %ld", (long) latest,
              (long) [forLatest typesetterBehavior]);
        CHECK(forOther != forLatest, "behaviors %ld and %ld share %p", (long) other, (long) latest, forOther);

        // The subclass that overrides +sharedSystemTypesetter has its own shared instance, not the base class's.
        NSATSTypesetter *ats = [NSATSTypesetter sharedSystemTypesetter];
        CHECK([ats isKindOfClass: [NSATSTypesetter class]], "answered %s", object_getClassName(ats));
        CHECK(ats == [NSATSTypesetter sharedSystemTypesetter], "two calls answered different NSATSTypesetters");
        CHECK((NSTypesetter *) ats != first, "NSATSTypesetter shares the base class's instance %p", first);

        // The subclass that inherits +sharedSystemTypesetterForBehavior: gets an instance of itself, shared per class.
        NSTypesetter *atsForLatest = [NSATSTypesetter sharedSystemTypesetterForBehavior: latest];
        CHECK([atsForLatest isKindOfClass: [NSATSTypesetter class]], "answered %s", object_getClassName(atsForLatest));
        CHECK(atsForLatest == [NSATSTypesetter sharedSystemTypesetterForBehavior: latest],
              "two calls answered different NSATSTypesetters");
        CHECK(atsForLatest != forLatest, "NSATSTypesetter shares the base class's instance %p", forLatest);
        CHECK(forLatest == [NSTypesetter sharedSystemTypesetterForBehavior: latest],
              "the subclass call replaced the base class's instance");
    }
    if (failures) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("PASS\n");
    return 0;
}
