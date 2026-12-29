// Guest test (i386, needs a display): GetAvailableWindowPositioningBounds. The rectangle lies in the main display,
// starts below the menu bar, spans its width, and a NULL device answers as the main one (observed on Mojave
// 10.14.4 i386, where the Dock also takes the bottom of the screen).
//
// Build: clang -arch i386 window_manager_positioning_bounds.c -framework Carbon
#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures;

static void report(const char *name, int ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    failures += !ok;
}

int main(void)
{
    CGRect screen = CGDisplayBounds(CGMainDisplayID());
    Rect main_, none;
    OSStatus a = GetAvailableWindowPositioningBounds(GetMainDevice(), &main_);
    OSStatus b = GetAvailableWindowPositioningBounds(NULL, &none);

    report("main device", a == noErr && main_.left == 0 && main_.right == (short) screen.size.width
        && main_.top >= GetMBarHeight() && main_.top <= GetMBarHeight() + 1
        && main_.bottom <= (short) screen.size.height && main_.bottom > main_.top);
    report("NULL device", b == noErr && EqualRect(&main_, &none));
    return failures != 0;
}
