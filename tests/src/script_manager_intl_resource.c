// Guest test (i386): GetIntlResource (Inside Macintosh: Text, "International Resources"). ID 0 gives the numeric-format
// record ('itl0', at least 32 bytes) and ID 1 the long-date-format record ('itl1', at least 330 bytes), the ones DateString
// works with when it is given no record.
//
// Build: clang -arch i386 script_manager_intl_resource.c -framework CoreServices
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

static int failures;

static void report(const char *name, int ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    failures += !ok;
}

int main(void)
{
    Handle itl0 = GetIntlResource(0), itl1 = GetIntlResource(1);

    report("itl0", itl0 && GetHandleSize(itl0) >= 32);
    report("itl1", itl1 && GetHandleSize(itl1) >= 330);
    // the number formats, those of the U.S. system (macOS 10.14.4)
    report("number formats", itl0 && memcmp(*itl0, ".,;$\0\0\320", 7) == 0);
    report("the same resource again", GetIntlResource(0) == itl0);

    Str255 usual, given;
    DateString(0, shortDate, usual, NULL);
    DateString(0, shortDate, given, itl0);
    report("DateString with it", usual[0] && memcmp(usual, given, usual[0] + 1) == 0);
    DateString(0, longDate, usual, NULL);
    DateString(0, longDate, given, itl1);
    report("long DateString with it", usual[0] && memcmp(usual, given, usual[0] + 1) == 0);
    return failures != 0;
}
