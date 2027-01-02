// OpenDefaultComponent (CarbonCore, Component Manager): opens the first registered component whose
// type and subtype match (a subtype of 0 matches any) and returns the instance, or NULL when no
// component matches or the open request fails.
#include <CoreServices/CoreServices.h>
#include <stdio.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL: %s\n", #cond); failures++; } else printf("PASS: %s\n", #cond); } while (0)

enum { kTestType = 'dctT', kTestSubType = 'dctS', kOtherType = 'dctX' };

static int opens, closes;

static ComponentResult testEntry(ComponentParameters *params, Handle storage) {
    switch (params->what) {
    case kComponentOpenSelect: opens++; return noErr;
    case kComponentCloseSelect: closes++; return noErr;
    case kComponentCanDoSelect: return 1;
    default: return badComponentSelector;
    }
}

int main(void) {
    ComponentDescription desc = { kTestType, kTestSubType, 'Test', 0, 0 };
    Component comp = RegisterComponent(&desc, NewComponentRoutineUPP(testEntry), 0, NULL, NULL, NULL);
    CHECK(comp != NULL);

    ComponentInstance exact = OpenDefaultComponent(kTestType, kTestSubType);
    CHECK(exact != NULL);
    CHECK(opens == 1);
    ComponentInstance anySub = OpenDefaultComponent(kTestType, 0);
    CHECK(anySub != NULL);
    CHECK(opens == 2);
    CHECK(OpenDefaultComponent(kOtherType, kTestSubType) == NULL);
    CHECK(OpenDefaultComponent(kTestType, 'nope') == NULL);
    CHECK(opens == 2);

    if (exact) CHECK(CloseComponent(exact) == noErr);
    if (anySub) CHECK(CloseComponent(anySub) == noErr);
    CHECK(closes == 2);
    CHECK(UnregisterComponent(comp) == noErr);
    CHECK(OpenDefaultComponent(kTestType, kTestSubType) == NULL);

    printf("%s\n", failures ? "FAILED" : "ALL PASSED");
    return failures != 0;
}
