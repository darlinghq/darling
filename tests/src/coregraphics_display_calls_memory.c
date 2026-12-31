/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The display calls of CoreGraphics (Quartz Display Services) are C functions that return plain values. A program that calls
 * them again and again without an autorelease pool of its own does not grow by it: the documentation names no memory for the
 * caller to release, except for the objects of the functions with Copy in their name.
 *
 * Exit status 0: the heap did not grow. 77: there is no display.
 */
#include <ApplicationServices/ApplicationServices.h>
#include <malloc/malloc.h>
#include <stdio.h>

enum { CALLS = 2000 };

static CGDirectDisplayID display;

static void mainDisplay(void) { (void) CGMainDisplayID(); }
static void bounds(void) { (void) CGDisplayBounds(display); }
static void pixels(void) { (void) CGDisplayPixelsWide(display); (void) CGDisplayPixelsHigh(display); }
static void screenSize(void) { (void) CGDisplayScreenSize(display); }
static void isMain(void) { (void) CGDisplayIsMain(display); (void) CGDisplayIsActive(display); }

static void activeList(void) {
    CGDirectDisplayID ids[8];
    uint32_t count;
    (void) CGGetActiveDisplayList(8, ids, &count);
}

static void withPoint(void) {
    CGDirectDisplayID ids[8];
    uint32_t count;
    (void) CGGetDisplaysWithPoint(CGPointMake(1, 1), 8, ids, &count);
}

static void displayMode(void) {
    CGDisplayModeRef mode = CGDisplayCopyDisplayMode(display);
    CGDisplayModeRelease(mode);
}

static void unflippedLocation(void) {
    static CGEventRef event;
    if (event == NULL)
        event = CGEventCreate(NULL);
    (void) CGEventGetUnflippedLocation(event);
}

static size_t inUse(void) {
    malloc_statistics_t statistics;
    malloc_zone_statistics(NULL, &statistics);
    return statistics.size_in_use;
}

static int check(const char *name, void (*call)(void)) {
    int i;
    for (i = 0; i < 50; i++)
        call();
    size_t before = inUse();
    for (i = 0; i < CALLS; i++)
        call();
    size_t after = inUse();
    long perCall = after > before ? (long) ((after - before) / CALLS) : 0;
    /* an object lost at every call is 16 bytes or more, its place in an autorelease pool 4 or 8 */
    printf("%s: %s, %ld bytes per call\n", perCall == 0 ? "ok" : "FAIL", name, perCall);
    return perCall == 0 ? 0 : 1;
}

int main(void) {
    int failures = 0;
    display = CGMainDisplayID();
    if (display == kCGNullDirectDisplay) {
        printf("skipped: no display\n");
        return 77;
    }
    failures += check("CGMainDisplayID", mainDisplay);
    failures += check("CGDisplayBounds", bounds);
    failures += check("CGDisplayPixelsWide and CGDisplayPixelsHigh", pixels);
    failures += check("CGDisplayScreenSize", screenSize);
    failures += check("CGDisplayIsMain and CGDisplayIsActive", isMain);
    failures += check("CGGetActiveDisplayList", activeList);
    failures += check("CGGetDisplaysWithPoint", withPoint);
    failures += check("CGDisplayCopyDisplayMode", displayMode);
    failures += check("CGEventGetUnflippedLocation", unflippedLocation);
    printf("%d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
