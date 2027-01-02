/* SPDX-License-Identifier: GPL-3.0-only */
/* The polling calls of classic_windows.c as they are without a wait, for the tests of the Event Manager's glue, which have no Window
   Manager to build it on. check_windows.c tests the wait. */
#include "classic_events.h"
#include "classic_windows.h"

/* how often the glue called one of these, not classic_events.h's call itself */
unsigned classic_test_asked;

uint8_t classic_Button(void) { classic_test_asked++; return ClassicButton(); }
uint8_t classic_StillDown(void) { classic_test_asked++; return ClassicStillDown(); }
uint8_t classic_WaitMouseUp(void) { classic_test_asked++; return ClassicWaitMouseUp(); }
void classic_GetMouse(void *where) { classic_test_asked++; ClassicGetMouse(where); }
void classic_GetKeys(void *keys) { classic_test_asked++; ClassicGetKeys(keys); }
uint8_t classic_GetOSEvent(int16_t mask, void *event) { classic_test_asked++; return ClassicGetOSEvent(mask, event); }
uint8_t classic_OSEventAvail(int16_t mask, void *event) { classic_test_asked++; return ClassicOSEventAvail(mask, event); }
