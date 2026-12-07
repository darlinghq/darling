// Copyright (C) 2026 Lubos Dolezel
//
// +[NSGlyphGenerator sharedGlyphGenerator] answers one shared instance: every call, from any thread, and the
// generator every new NSLayoutManager starts with, are the same object.
#import <AppKit/AppKit.h>
#include <stdio.h>

static int failures;
enum { kThreads = 8 };
static NSGlyphGenerator *seen[kThreads];
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL %s: ", #cond); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void) {
    @autoreleasepool {
        dispatch_group_t group = dispatch_group_create();
        dispatch_queue_t queue = dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0);
        for (int i = 0; i < kThreads; i++)
            dispatch_group_async(group, queue, ^{ seen[i] = [NSGlyphGenerator sharedGlyphGenerator]; });
        dispatch_group_wait(group, DISPATCH_TIME_FOREVER);
        for (int i = 0; i < kThreads; i++)
            CHECK(seen[i] == seen[0], "thread %d saw %p, thread 0 saw %p", i, seen[i], seen[0]);
        NSGlyphGenerator *first = [NSGlyphGenerator sharedGlyphGenerator];
        NSGlyphGenerator *second = [NSGlyphGenerator sharedGlyphGenerator];
        CHECK(first != nil, "shared generator is nil");
        CHECK(first == second, "two calls answered %p and %p", first, second);

        NSLayoutManager *a = [[[NSLayoutManager alloc] init] autorelease];
        NSLayoutManager *b = [[[NSLayoutManager alloc] init] autorelease];
        CHECK([a glyphGenerator] == first, "layout manager A holds %p, shared is %p", [a glyphGenerator], first);
        CHECK([a glyphGenerator] == [b glyphGenerator], "layout managers hold %p and %p", [a glyphGenerator],
              [b glyphGenerator]);
        for (int i = 0; i < kThreads; i++)
            CHECK(seen[i] == first, "thread %d saw %p, shared is %p", i, seen[i], first);
    }
    if (failures) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("PASS\n");
    return 0;
}
