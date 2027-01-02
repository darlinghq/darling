// CFLAGS: -framework Carbon -framework CoreFoundation
// Copyright (C) 2026 Lubos Dolezel
// The strings behind the TIS property keys. They are not documented; the values are what Mac OS X 10.14.4 and
// macOS 26.7.3 give when read through the public symbols.
#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures;

static void check_key(const char *name, CFStringRef key, CFStringRef expected)
{
    if (key != NULL && CFEqual(key, expected))
        return;
    char value[128] = "(null)";
    if (key != NULL)
        CFStringGetCString(key, value, sizeof(value), kCFStringEncodingUTF8);
    fprintf(stderr, "FAIL: %s is %s\n", name, value);
    failures++;
}

#define CHECK(key, expected) check_key(#key, key, CFSTR(expected))

int main(void)
{
    CHECK(kTISPropertyInputSourceCategory, "TISPropertyInputSourceCategory");
    CHECK(kTISPropertyInputSourceType, "TISPropertyInputSourceType");
    CHECK(kTISPropertyInputSourceIsASCIICapable, "TISPropertyInputSourceIsASCIICapable");
    CHECK(kTISPropertyInputSourceIsEnableCapable, "TISPropertyInputSourceIsEnableCapable");
    CHECK(kTISPropertyInputSourceIsSelectCapable, "TISPropertyInputSourceIsSelectCapable");
    CHECK(kTISPropertyInputSourceIsEnabled, "TSMInputSourcePropertyIsEnabled");
    CHECK(kTISPropertyInputSourceIsSelected, "TSMInputSourcePropertyIsSelected");
    CHECK(kTISPropertyInputSourceID, "TISPropertyInputSourceID");
    CHECK(kTISPropertyBundleID, "TSMInputSourcePropertyBundleID");
    CHECK(kTISPropertyInputModeID, "TSMInputSourcePropertyInputMode");
    CHECK(kTISPropertyLocalizedName, "TSMInputSourcePropertyLocalizedName");
    CHECK(kTISPropertyInputSourceLanguages, "TISPropertyInputSourceLanguages");
    CHECK(kTISPropertyUnicodeKeyLayoutData, "TISPropertyUnicodeKeyLayoutData");
    CHECK(kTISPropertyIconRef, "TISPropertyIconRef");
    CHECK(kTISPropertyIconImageURL, "TISPropertyIconImageURL");

    // every source still answers for its name under the key
    CFArrayRef all = TISCreateInputSourceList(NULL, true);
    CFIndex count = all ? CFArrayGetCount(all) : 0;
    for (CFIndex i = 0; i < count; i++) {
        TISInputSourceRef source = (TISInputSourceRef) CFArrayGetValueAtIndex(all, i);
        if (TISGetInputSourceProperty(source, kTISPropertyLocalizedName) == NULL) {
            fprintf(stderr, "FAIL: source %ld has no localized name\n", (long) i);
            failures++;
        }
    }
    if (all)
        CFRelease(all);

    printf("%ld input sources checked\n", (long) count);
    if (failures == 0)
        puts("PASS");
    return failures ? 1 : 0;
}
