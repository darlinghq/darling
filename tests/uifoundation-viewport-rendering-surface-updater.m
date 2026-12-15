// Copyright (C) 2026 Darling developers
//
// -[NSTextViewportLayoutController setRenderingSurfaceUpdater:] and -renderingSurfaceUpdater. Provenance: macOS 26.1.0
// (arm64) black-box probe P38 (p38-out.txt): the controller answers both, NSTextLayoutManager answers neither, the getter is
// nil before any set, returns the same object after a heap block was set, and nil after nil. macOS also calls the updater
// from -layoutViewport; what it passes is not probed (P39), so Darling only stores it and the test only checks that
// -layoutViewport with an updater set does not crash.
// No display needed. Built without ARC: clang -framework AppKit uifoundation-viewport-rendering-surface-updater.m
#import <AppKit/AppKit.h>
#import <UIFoundation/NSTextViewportLayoutController.h>
#include <stdio.h>

static int failures;
#define CHECK(c, name) do { \
        BOOL ok = (c); \
        printf("%s %s\n", ok ? "PASS" : "FAIL", name); \
        failures += !ok; \
    } while (0)

// Not in the public headers: the selectors are private, as in UIFoundation's own sources.
@interface NSTextViewportLayoutController (RenderingSurfaceUpdaterTest)
- (void) setRenderingSurfaceUpdater: (void (^)(void)) updater;
- (void (^)(void)) renderingSurfaceUpdater;
@end

@interface ViewportDelegate : NSObject <NSTextViewportLayoutControllerDelegate>
@end

@implementation ViewportDelegate
- (CGRect) viewportBoundsForTextViewportLayoutController: (NSTextViewportLayoutController *) controller {
    return CGRectMake(0, 0, 300, 200);
}
- (void) textViewportLayoutController: (NSTextViewportLayoutController *) controller
        configureRenderingSurfaceForTextLayoutFragment: (NSTextLayoutFragment *) fragment {
}
@end

// Darling's choice (P38 probed only a heap block): a stack block is copied, so it is still callable after its scope ended.
static void setStackBlock(NSTextViewportLayoutController *vc, int *calls, BOOL *differs) {
    void (^stack)(void) = ^{ (*calls)++; };
    vc.renderingSurfaceUpdater = stack;
    *differs = (void *) vc.renderingSurfaceUpdater != (void *) stack;
}

int main(void) {
    @autoreleasepool {
        NSTextContentStorage *cs = [[NSTextContentStorage alloc] init];
        NSTextLayoutManager *lm = [[NSTextLayoutManager alloc] init];
        [cs addTextLayoutManager: lm];
        NSTextContainer *c = [[NSTextContainer alloc] initWithSize: NSMakeSize(300, 1e7)];
        lm.textContainer = c;
        NSTextStorage *s = [[NSTextStorage alloc] initWithString: @"one\ntwo\nthree"];
        cs.textStorage = s;
        NSTextViewportLayoutController *vc = lm.textViewportLayoutController;
        ViewportDelegate *delegate = [[ViewportDelegate alloc] init];
        vc.delegate = delegate;

        SEL setter = @selector(setRenderingSurfaceUpdater:), getter = @selector(renderingSurfaceUpdater);
        CHECK([vc respondsToSelector: setter], "controller responds to setRenderingSurfaceUpdater:");
        CHECK([vc respondsToSelector: getter], "controller responds to renderingSurfaceUpdater");
        CHECK(![lm respondsToSelector: setter], "NSTextLayoutManager does not respond to setRenderingSurfaceUpdater:");
        CHECK(![lm respondsToSelector: getter], "NSTextLayoutManager does not respond to renderingSurfaceUpdater");
        CHECK(vc.renderingSurfaceUpdater == nil, "nil before any set");

        void (^heap)(void) = [^{ } copy];
        vc.renderingSurfaceUpdater = heap;
        CHECK(vc.renderingSurfaceUpdater == heap, "after setting a heap block the getter returns the same object");
        [vc layoutViewport];
        CHECK(vc.viewportRange != nil, "layoutViewport with an updater set lays out");
        vc.renderingSurfaceUpdater = nil;
        CHECK(vc.renderingSurfaceUpdater == nil, "nil after setting nil");
        [heap release];

        int calls = 0;
        BOOL differs = NO;
        setStackBlock(vc, &calls, &differs);
        CHECK(differs, "a stack block is copied: the getter returns another object (Darling's choice)");
        vc.renderingSurfaceUpdater();
        CHECK(calls == 1, "the stored copy is callable after the enclosing scope ended (Darling's choice)");
        vc.renderingSurfaceUpdater = nil;

        vc.delegate = nil;
        [delegate release];
        [s release];
        [c release];
        [lm release];
        [cs release];
    }
    if (failures == 0)
        printf("PASS uifoundation-viewport-rendering-surface-updater\n");
    return failures != 0;
}
