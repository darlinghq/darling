// Darling has no input methods, so TISCopyInputMethodKeyboardLayoutOverride has no override to
// return: it must link, and return NULL (nothing to release).
#include <Carbon/Carbon.h>
#include <stdio.h>

int main(void)
{
    TISInputSourceRef source = TISCopyInputMethodKeyboardLayoutOverride();

    if (source != NULL) {
        CFRelease(source);
        fprintf(stderr, "FAIL: expected NULL, got an input source\n");
        return 1;
    }
    puts("PASS");
    return 0;
}
