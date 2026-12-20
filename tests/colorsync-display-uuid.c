// Copyright (C) 2026 Lubos Dolezel
// guest test: CGDisplayCreateUUIDFromDisplayID gives a UUID for the main display that is the same on every call, and NULL for an
// ID that is not a display (https://developer.apple.com/documentation/coregraphics/1456007-cgdisplaycreateuuidfromdisplayid).
// Needs a display. Build: clang -framework CoreFoundation -framework CoreGraphics -framework ColorSync colorsync-display-uuid.c
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <ColorSync/ColorSync.h>
#include <stdio.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

int main(void)
{
    CGDirectDisplayID main_display = CGMainDisplayID();
    CFUUIDRef a = CGDisplayCreateUUIDFromDisplayID(main_display);
    CFUUIDRef b = CGDisplayCreateUUIDFromDisplayID(main_display);
    CHECK(a != NULL);
    CHECK(b != NULL);
    if (a && b)
        CHECK(CFEqual(a, b));
    CFUUIDRef invalid = CGDisplayCreateUUIDFromDisplayID(0xdeadbeef);
    CHECK(invalid == NULL);
    if (a) CFRelease(a);
    if (b) CFRelease(b);
    if (invalid) CFRelease(invalid);
    if (failures == 0)
        printf("PASS\n");
    return failures != 0;
}
