// CFLAGS: -framework Carbon -framework CoreFoundation
// kTISPropertyInputModeID links, and no keyboard layout source has it. Darling has no input methods, so the
// property is absent everywhere. Without a display there may be no source at all; the output says which.
#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures;
#define CHECK(x) do { if (!(x)) { failures++; fprintf(stderr, "FAIL: line %d: %s\n", __LINE__, #x); } } while (0)

int main(void)
{
    CHECK(kTISPropertyInputModeID != NULL);
    if (kTISPropertyInputModeID == NULL)
        return 1;
    CHECK(CFGetTypeID(kTISPropertyInputModeID) == CFStringGetTypeID());
    CHECK(CFEqual(kTISPropertyInputModeID, CFSTR("TSMInputSourcePropertyInputMode")));

    const void *key = kTISPropertyInputModeID;
    const void *value = CFSTR("com.apple.inputmethod.Japanese.Katakana");
    CFDictionaryRef filter = CFDictionaryCreate(NULL, &key, &value, 1,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFArrayRef matching = TISCreateInputSourceList(filter, false);
    CHECK(matching != NULL && CFArrayGetCount(matching) == 0);
    if (matching)
        CFRelease(matching);
    CFRelease(filter);

    CFArrayRef all = TISCreateInputSourceList(NULL, false);
    CHECK(all != NULL);
    CFIndex count = all ? CFArrayGetCount(all) : 0;
    for (CFIndex i = 0; i < count; i++) {
        TISInputSourceRef source = (TISInputSourceRef) CFArrayGetValueAtIndex(all, i);
        CHECK(TISGetInputSourceProperty(source, kTISPropertyInputModeID) == NULL);
        CHECK(TISGetInputSourceProperty(source, kTISPropertyInputSourceID) != NULL);
    }
    if (all)
        CFRelease(all);

    printf("%ld input sources checked\n", (long) count);
    if (failures == 0)
        puts("PASS");
    return failures ? 1 : 0;
}
