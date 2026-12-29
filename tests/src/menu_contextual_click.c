// Guest test (i386): IsShowContextualMenuClick() is true for a mouse down with the Control key and no other modifier
// (observed on Mojave 10.14.4).
//
// Build: clang -arch i386 menu_contextual_click.c -framework Carbon
#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures;

static void expect_click(const char *name, EventKind what, EventModifiers modifiers, int expected)
{
    EventRecord event = { what, 0, 0, { 10, 10 }, modifiers };
    int ok = IsShowContextualMenuClick(&event) == expected;

    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    failures += !ok;
}

int main(void)
{
    expect_click("control", mouseDown, controlKey, 1);
    expect_click("control with button state", mouseDown, controlKey | btnState, 1);
    expect_click("no modifier", mouseDown, 0, 0);
    expect_click("control and shift", mouseDown, controlKey | shiftKey, 0);
    expect_click("command", mouseDown, cmdKey, 0);
    expect_click("key down", keyDown, controlKey, 0);
    return failures != 0;
}
