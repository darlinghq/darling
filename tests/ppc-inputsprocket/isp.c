// Copyright (C) 2026 Lubos Dolezel
// A program for 32-bit PowerPC (Mac OS X 10.5) that uses InputSprocket through InputSprocket.framework, the way a game of the classic Mac OS
// does: it checks the version, declares its needs, gets virtual elements, builds an element list and reads the state of the elements.
//
// Run it in the guest (DARLING_EMU_GUESTS has ppc): `darling shell <program>` prints a line for each check and "PASS".
#include "InputSprocket.h"

#include <stdio.h>
#include <string.h>

static int failures;

// cond is evaluated once
#define CHECK(cond, ...) do { \
		int passed_ = (cond); \
		printf("%s: ", passed_ ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
		if (!passed_) failures++; \
	} while (0)

enum { kNeeds = 4 };

int main(void)
{
	ISpNeed needs[kNeeds];
	ISpElementReference elements[kNeeds];
	ISpElementListReference list = NULL;
	ISpElementEvent event;
	ISpDeviceReference devices[4];
	ISpNumVersion v = ISpGetVersion();
	unsigned long count = 99, state = 77;
	unsigned char was = 1;
	int i;

	CHECK(v.majorRev == 1 && v.minorAndBugRev >= 0x30 && v.stage == 0x80, "ISpGetVersion is 1.3 or later (%u.%02x)", v.majorRev, v.minorAndBugRev);
	CHECK(ISpInit(0, NULL, NULL, 0, 0, 0, 0, 0) == -3, "ISpInit before ISpStartup is notInitErr");
	CHECK(ISpStartup() == 0, "ISpStartup");

	memset(needs, 0, sizeof needs);
	needs[0].theKind = kISpElementKind_Button;
	needs[1].theKind = kISpElementKind_Axis;
	needs[2].theKind = kISpElementKind_DPad;
	needs[3].theKind = kISpElementKind_Button;
	CHECK(ISpElement_NewVirtualFromNeeds(kNeeds, NULL, elements, 0) == -50, "no needs is paramErr");
	CHECK(ISpElement_NewVirtualFromNeeds(kNeeds, needs, elements, 0) == 0, "virtual elements from the needs");
	for (i = 0; i < kNeeds; i++)
		CHECK(elements[i] != NULL, "element %d exists", i);
	CHECK(ISpElementList_New(0, NULL, &list, 0) == 0 && list != NULL, "ISpElementList_New");
	CHECK(ISpElementList_AddElements(list, 1000, kNeeds, elements) == 0, "ISpElementList_AddElements");
	CHECK(ISpInit(kNeeds, needs, elements, 'test', 'unit', 0, 128, 0) == 0, "ISpInit");

	CHECK(ISpDevices_ExtractByClass(kISpDeviceClass_Keyboard, 4, &count, devices) == 0 && count == 1, "there is one keyboard device (%lu)", count);
	CHECK(ISpDevices_Activate(count, devices) == 0, "the keyboard can be activated");
	CHECK(ISpDevices_ExtractByClass(kISpDeviceClass_Mouse, 4, NULL, devices) == -50, "a NULL count is paramErr");
	CHECK(ISpDevices_Activate(0, devices) == 0 && ISpDevices_Deactivate(0, devices) == 0, "activating no devices succeeds");
	count = 99;
	CHECK(ISpDevices_ExtractByClass(0x6A6F7973, 4, &count, devices) == 0 && count == 0, "there is no joystick device");
	CHECK(ISpSuspend() == 0 && ISpResume() == 0 && ISpConfigure(NULL) == 0, "suspend, resume and configure succeed");

	CHECK(ISpElement_GetSimpleState(elements[0], &state) == 0 && state == kISpButtonUp, "a button is up");
	CHECK(ISpElement_GetSimpleState(elements[1], &state) == 0 && state == (unsigned long) kISpAxisMiddle, "an axis is in the middle");
	CHECK(ISpElement_GetSimpleState(elements[2], &state) == 0 && state == kISpPadIdle, "a direction pad is idle");
	CHECK(kISpPadLeft == 1 && kISpPadDownLeft == 8, "the direction pad data counts clockwise from the left");
	CHECK(ISpElement_GetSimpleState(NULL, &state) == -50, "no element is paramErr");
	CHECK(ISpElement_Flush(elements[0]) == 0, "ISpElement_Flush");

	CHECK(ISpElementList_GetNextEvent(list, sizeof event, &event, &was) == 0 && was == 0, "the list has no event");
	CHECK(ISpElementList_GetNextEvent(NULL, sizeof event, &event, &was) == -50, "no list is paramErr");

	CHECK(ISpStop() == 0, "ISpStop");
	CHECK(ISpElement_DisposeVirtual(kNeeds, elements) == 0 && elements[0] == NULL, "ISpElement_DisposeVirtual");
	CHECK(ISpElementList_Dispose(list) == 0, "ISpElementList_Dispose");
	CHECK(ISpShutdown() == 0, "ISpShutdown");

	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
