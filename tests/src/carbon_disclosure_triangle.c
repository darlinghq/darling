// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Control Manager (32-bit): the disclosure triangle, made by CreateDisclosureTriangleControl, by NewControl with the definition IDs
// kControlTriangleProc (64) to kControlTriangleLeftFacingAutoToggleProc (67), and by GetNewControl from a 'CNTL' resource. Contract: the
// Control Manager Reference (CreateDisclosureTriangleControl, "Triangle Control Definition ID Constants"): the value 0 is the closed state
// and 1 the open one; the control kind is 'dist'. Needs a window system.
// Build: guest-cc.sh -a i386 -t 10.9 -o t carbon_disclosure_triangle.c -framework Carbon -Wl,-sdk_version,10.5
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef __LP64__
int main(void) { printf("PASS carbon_disclosure_triangle (no 64-bit API)\n"); return 0; }
#else

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %d: %s\n", __LINE__, #c); failures++; } } while (0)

// a 'CNTL' resource: bounds (10,185)-(27,202), value 0, visible, max 1, min 0, procID 64, refCon 0, empty title
static const UInt8 cntlData[] = { 0x00, 0x0a, 0x00, 0xb9, 0x00, 0x1b, 0x00, 0xca, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0x40, 0, 0, 0, 0, 0 };

int main(void)
{
	Rect bounds = { 100, 100, 300, 400 }, r = { 10, 10, 26, 26 };
	WindowRef window = NewWindow(NULL, &bounds, (ConstStr255Param) "\1t", true, documentProc, (WindowRef) -1, true, 0);
	ControlRef c = NULL;
	ControlKind kind;
	CFStringRef title = CFSTR("More");

	CHECK(window != NULL);
	SetPortWindowPort(window);
	ControlRef root = NULL;

	CHECK(CreateRootControl(window, &root) == noErr);

	CHECK(CreateDisclosureTriangleControl(window, &r, kControlDisclosureTrianglePointRight, title, 0, true, true, &c) == noErr && c != NULL);
	CHECK(GetControlValue(c) == 0 && GetControlMinimum(c) == 0 && GetControlMaximum(c) == 1);
	CHECK(GetControlKind(c, &kind) == noErr && kind.signature == 'appl' && kind.kind == 'dist');
	SetControlValue(c, 1);
	CHECK(GetControlValue(c) == 1);
	CHECK(CreateDisclosureTriangleControl(window, &r, kControlDisclosureTrianglePointLeft, NULL, 1, false, false, &c) == noErr && GetControlValue(c) == 1);
	CHECK(CreateDisclosureTriangleControl(window, &r, kControlDisclosureTrianglePointRight, NULL, 0, false, false, NULL) == paramErr);

	for (SInt16 proc = kControlTriangleProc; proc <= kControlTriangleLeftFacingAutoToggleProc; proc++) {
		ControlRef t = NewControl(window, &r, (ConstStr255Param) "\0", true, 0, 0, 1, proc, 0);

		CHECK(t != NULL);
		CHECK(t && GetControlKind(t, &kind) == noErr && kind.kind == 'dist');
	}

	// GetNewControl reads a 'CNTL' of that definition ID
	char dir[] = "/tmp/carbon_disclosure_XXXXXX";
	FSRef fileRef;
	FSSpec spec;
	SInt16 refNum = -1;
	char path[256];

	CHECK(mkdtemp(dir) != NULL);
	snprintf(path, sizeof path, "%s/c.rsrc", dir);
	fclose(fopen(path, "w"));
	CHECK(FSPathMakeRef((const UInt8 *) path, &fileRef, NULL) == noErr);
	CHECK(FSGetCatalogInfo(&fileRef, 0, NULL, NULL, &spec, NULL) == noErr);
	FSpCreateResFile(&spec, 'TEST', 'rsrc', 0);
	CHECK(ResError() == noErr);
	refNum = FSpOpenResFile(&spec, fsRdWrPerm);
	CHECK(refNum != -1);
	UseResFile(refNum);
	Handle resource = NewHandle(sizeof cntlData);
	memcpy(*resource, cntlData, sizeof cntlData);
	AddResource(resource, 'CNTL', 206, (ConstStr255Param) "\0");
	CHECK(ResError() == noErr);
	ControlRef fromResource = GetNewControl(206, window);
	CHECK(fromResource != NULL && GetControlKind(fromResource, &kind) == noErr && kind.kind == 'dist');
	CloseResFile(refNum);
	unlink(path);
	rmdir(dir);

	DisposeWindow(window);
	if (failures)
		return 1;
	printf("PASS carbon_disclosure_triangle\n");
	return 0;
}

#endif
