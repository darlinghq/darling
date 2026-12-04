// Copyright (C) 2026 Darling Developers
//
#include <Carbon/Carbon.h>
#include <stdio.h>

// HIMouseTrackingGetParameters: the header documents which output each selector fills (the distance is
// {0,0} for click-and-hold, the time 0 for drag initiation, either output may be NULL); the numbers are a QUIRK pinned
// here (black-box observation on macOS 26.7.3 and 10.14.4).
// GetMenuTrackingData outside menu tracking gives menuNotFoundErr and HIMenuGetContentView gives noErr and NULL for
// a menu and menuInvalidErr for a non-menu.
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

int main(void) {
    int failures = 0;
    EventTime time = -1;
    HISize distance = { -1, -1 };

    CHECK(HIMouseTrackingGetParameters(kMouseParamsSticky, &time, &distance) == noErr);
    CHECK(time > 0.3333 && time < 0.3334 && distance.width == 6 && distance.height == 6);
    CHECK(HIMouseTrackingGetParameters(kMouseParamsProxyIcon, &time, &distance) == noErr);
    CHECK(time == 0.125 && distance.width == 3 && distance.height == 3);
    CHECK(HIMouseTrackingGetParameters(kMouseParamsClickAndHold, &time, &distance) == noErr);
    CHECK(time == 0.25 && distance.width == 0 && distance.height == 0);
    CHECK(HIMouseTrackingGetParameters(kMouseParamsDragInitiation, &time, &distance) == noErr);
    CHECK(time == 0 && distance.width == 4 && distance.height == 4);
    CHECK(HIMouseTrackingGetParameters(kMouseParamsSticky, NULL, NULL) == noErr);
    CHECK(HIMouseTrackingGetParameters(kMouseParamsDragInitiation, NULL, &distance) == noErr);
    CHECK(HIMouseTrackingGetParameters(kMouseParamsClickAndHold, &time, NULL) == noErr);
    time = -7; distance.width = distance.height = -7;
    CHECK(HIMouseTrackingGetParameters('????', &time, &distance) == paramErr);
    CHECK(time == -7 && distance.width == -7);

    MenuRef menu = NULL;
    CHECK(CreateNewMenu(1, 0, &menu) == noErr && menu != NULL);
    MenuTrackingData data;
    CHECK(GetMenuTrackingData(NULL, &data) == menuNotFoundErr);
    CHECK(GetMenuTrackingData(NULL, NULL) == menuNotFoundErr);
    CHECK(GetMenuTrackingData(menu, NULL) == menuNotFoundErr);
    CHECK(GetMenuTrackingData(menu, &data) == menuNotFoundErr);
    HIViewRef view = (HIViewRef) 1;
    CHECK(HIMenuGetContentView(menu, kThemeMenuTypePullDown, &view) == noErr && view == NULL);
    CHECK(HIMenuGetContentView((MenuRef) NULL, kThemeMenuTypePullDown, &view) == menuInvalidErr);
    CFRelease(menu);
    if (failures == 0) printf("PASS: Carbon mouse tracking parameters and menu tracking data\n");
    return failures ? 1 : 0;
}
