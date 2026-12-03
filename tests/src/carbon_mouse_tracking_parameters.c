// Copyright (C) 2026 Darling Developers
//
#include <Carbon/Carbon.h>
#include <stdio.h>

// HIMouseTrackingGetParameters: the header documents which output each selector fills (the distance is
// {0,0} for click-and-hold, the time 0 for drag initiation, either output may be NULL) and the values are a QUIRK
// (inference tier, GUESS): the test pins the structure, not the numbers beyond "positive where applicable".
// GetMenuTrackingData outside menu tracking gives menuNotFoundErr and HIMenuGetContentView gives noErr and NULL for
// a menu and menuInvalidErr for a non-menu.
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

int main(void) {
    int failures = 0;
    EventTime time = -1;
    HISize distance = { -1, -1 };

    CHECK(HIMouseTrackingGetParameters(kMouseParamsSticky, &time, &distance) == noErr);
    CHECK(time > 0 && distance.width > 0 && distance.height > 0);
    CHECK(HIMouseTrackingGetParameters(kMouseParamsProxyIcon, &time, &distance) == noErr);
    CHECK(time > 0 && distance.width > 0);
    CHECK(HIMouseTrackingGetParameters(kMouseParamsClickAndHold, &time, &distance) == noErr);
    CHECK(time > 0 && distance.width == 0 && distance.height == 0);
    CHECK(HIMouseTrackingGetParameters(kMouseParamsDragInitiation, &time, &distance) == noErr);
    CHECK(time == 0 && distance.width > 0 && distance.height > 0);
    CHECK(HIMouseTrackingGetParameters(kMouseParamsSticky, NULL, NULL) == noErr);
    CHECK(HIMouseTrackingGetParameters(kMouseParamsDragInitiation, NULL, &distance) == noErr);
    CHECK(HIMouseTrackingGetParameters(kMouseParamsClickAndHold, &time, NULL) == noErr);
    CHECK(HIMouseTrackingGetParameters('????', &time, &distance) == paramErr);

    MenuRef menu = NULL;
    CHECK(CreateNewMenu(1, 0, &menu) == noErr && menu != NULL);
    MenuTrackingData data;
    CHECK(GetMenuTrackingData(NULL, &data) == menuNotFoundErr);
    CHECK(GetMenuTrackingData(menu, NULL) == paramErr);
    CHECK(GetMenuTrackingData(menu, &data) == menuNotFoundErr);
    HIViewRef view = (HIViewRef) 1;
    CHECK(HIMenuGetContentView(menu, kThemeMenuTypePullDown, &view) == noErr && view == NULL);
    CHECK(HIMenuGetContentView((MenuRef) NULL, kThemeMenuTypePullDown, &view) == menuInvalidErr);
    CFRelease(menu);
    if (failures == 0) printf("PASS: Carbon mouse tracking parameters and menu tracking data\n");
    return failures ? 1 : 0;
}
