/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include <ApplicationServices/ApplicationServices.h>
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum {
	kQDUseCGTextRenderingTest = 1u << 1,
	kQDUseCGTextMetricsTest = 1u << 2,
	kQDDontChangeFlagsTest = 0xffffffffu
};

typedef Boolean (*IsAAFn)(SInt16 *);
typedef OSStatus (*SetAAFn)(Boolean, SInt16);
typedef UInt32 (*SwapFlagsFn)(UInt32);
typedef UInt32 (*SwapPortFlagsFn)(CGrafPtr, UInt32);
typedef void (*TextBoundsFn)(short, const void *, Rect *);
typedef struct QDFontInfoTest {
	short ascent, descent, widMax, leading;
} QDFontInfoTest;
typedef OSErr (*FetchFontInfoFn)(SInt16, SInt16, SInt16, QDFontInfoTest *);
typedef CGrafPtr (*CreateNewPortFn)(void);
typedef void (*DisposePortFn)(CGrafPtr);
typedef void (*SetPortFn)(GrafPtr);
typedef void (*GetPortFn)(GrafPtr *);
typedef QDErr (*NewGWorldFn)(GWorldPtr *, short, const Rect *, CTabHandle, GDHandle, GWorldFlags);
typedef void (*DisposeGWorldFn)(GWorldPtr);
typedef PixMapHandle (*GetGWorldPixMapFn)(GWorldPtr);
typedef Boolean (*LockPixelsFn)(PixMapHandle);
typedef void (*UnlockPixelsFn)(PixMapHandle);
typedef Ptr (*GetPixBaseAddrFn)(PixMapHandle);
typedef long (*GetPixRowBytesFn)(PixMapHandle);
typedef void (*EraseRectFn)(const Rect *);
typedef void (*MoveToFn)(short, short);
typedef void (*DrawTextFn)(const void *, short, short);
typedef void (*TextSizeFn)(short);
typedef void (*TextFontFn)(short);
typedef void (*TextFaceFn)(StyleParameter);
typedef void (*RGBForeColorFn)(const RGBColor *);
typedef void (*RGBBackColorFn)(const RGBColor *);

static int failures;

#define CHECK(condition, ...) do { \
	if (!(condition)) { \
		failures++; \
		printf("FAIL: "); \
		printf(__VA_ARGS__); \
		printf("\n"); \
	} \
} while (0)

static void *required(void *image, const char *name)
{
	void *symbol = dlsym(image, name);
	CHECK(symbol != NULL, "%s does not resolve: %s", name, dlerror());
	return symbol;
}

static int same_rect(Rect a, Rect b)
{
	return a.top == b.top && a.left == b.left && a.bottom == b.bottom && a.right == b.right;
}

int main(void)
{
	static const char *names[] = {
		"IsAntiAliasedTextEnabled", "SetAntiAliasedTextEnabled",
		"QDSwapTextFlags", "SwapQDTextFlags", "QDSwapPortTextFlags",
		"QDTextBounds", "FetchFontInfo"
	};
	void *carbon = dlopen("/System/Library/Frameworks/Carbon.framework/Versions/A/Carbon", RTLD_NOW);
	void *applicationServices = dlopen("/System/Library/Frameworks/ApplicationServices.framework/Versions/A/ApplicationServices", RTLD_NOW);
	CHECK(carbon != NULL, "Carbon did not load: %s", dlerror());
	CHECK(applicationServices != NULL, "ApplicationServices did not load: %s", dlerror());
	if (!carbon || !applicationServices)
		return 1;
	for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
		required(carbon, names[i]);
		required(applicationServices, names[i]);
	}
	if (failures)
		return 1;

#if __LP64__
	printf("PASS: QD text compatibility symbols resolve through both umbrella frameworks (64-bit)\n");
	return 0;
#else
	IsAAFn isAA = (IsAAFn)required(carbon, "IsAntiAliasedTextEnabled");
	SetAAFn setAA = (SetAAFn)required(carbon, "SetAntiAliasedTextEnabled");
	SwapFlagsFn swap = (SwapFlagsFn)required(carbon, "QDSwapTextFlags");
	SwapFlagsFn oldSwap = (SwapFlagsFn)required(carbon, "SwapQDTextFlags");
	SwapPortFlagsFn swapPort = (SwapPortFlagsFn)required(carbon, "QDSwapPortTextFlags");
	TextBoundsFn textBounds = (TextBoundsFn)required(carbon, "QDTextBounds");
	FetchFontInfoFn fetch = (FetchFontInfoFn)required(carbon, "FetchFontInfo");
	CreateNewPortFn createPort = (CreateNewPortFn)required(carbon, "CreateNewPort");
	DisposePortFn disposePort = (DisposePortFn)required(carbon, "DisposePort");
	SetPortFn setPort = (SetPortFn)required(carbon, "SetPort");
	GetPortFn getPort = (GetPortFn)required(carbon, "GetPort");
	SInt16 minimum = -1;
	Boolean initialAA = isAA(&minimum);
	CHECK(initialAA == true && minimum == 12, "initial antialias state was %u/%d, expected enabled/12", initialAA, minimum);
	CHECK(setAA(false, 9) == noErr, "disabling antialiasing failed");
	CHECK(!isAA(&minimum) && minimum == 9, "disabled state did not round-trip");
	CHECK(setAA(true, 0) == noErr, "setting the observed lower-bound case failed");
	CHECK(isAA(&minimum) && minimum == 1, "minimum size 0 was not clamped to 1");
	CHECK(setAA(initialAA, 12) == noErr, "restoring antialiasing failed");

	UInt32 initialFlags = swap(kQDDontChangeFlagsTest);
	CHECK(initialFlags == 0, "initial text flags were %#x, expected default 0", (unsigned int)initialFlags);
	CHECK(swap(1u << 3) == initialFlags && swap(kQDDontChangeFlagsTest) == (1u << 3),
		"unsupported_text_flag_round_trips: an unknown bit was not retained");
	swap(initialFlags);
	CHECK(swap(kQDUseCGTextRenderingTest) == initialFlags, "swap did not return the previous global flags");
	CHECK(swap(kQDDontChangeFlagsTest) == kQDUseCGTextRenderingTest, "global rendering flag did not round-trip");
	CHECK(oldSwap(kQDUseCGTextMetricsTest) == kQDUseCGTextRenderingTest, "legacy alias did not share the global state");
	CHECK(swap(kQDDontChangeFlagsTest) == kQDUseCGTextMetricsTest, "legacy alias did not set the global state");
	swap(initialFlags);

	GrafPtr saved = NULL;
	getPort(&saved);
	CGrafPtr port = createPort();
	CHECK(port != NULL, "CreateNewPort failed");
	if (port) {
		setPort((GrafPtr)port);
		CHECK(swapPort(port, kQDDontChangeFlagsTest) == 0, "new port flags were not the default");
		CHECK(swap(kQDUseCGTextRenderingTest) == initialFlags, "could not set global flags for the port inheritance test");
		CHECK(swapPort(port, kQDDontChangeFlagsTest) == kQDUseCGTextRenderingTest,
			"an untouched port did not inherit changed global flags");
		CHECK(swap(kQDUseCGTextMetricsTest) == kQDUseCGTextRenderingTest, "could not change inherited global flags");
		CHECK(swapPort(port, kQDDontChangeFlagsTest) == kQDUseCGTextMetricsTest,
			"querying an untouched port incorrectly made its inherited flags local");
		CHECK(swapPort(port, kQDUseCGTextRenderingTest) == kQDUseCGTextMetricsTest,
			"the first port-specific swap did not return inherited flags");
		CHECK(swap(0) == kQDUseCGTextMetricsTest, "could not change global flags after making a port override");
		CHECK(swapPort(NULL, kQDDontChangeFlagsTest) == kQDUseCGTextRenderingTest,
			"NULL did not select the current port or the port override did not survive a global change");
		swap(initialFlags);
		swapPort(port, 0);

		TextFontFn textFont = (TextFontFn)required(carbon, "TextFont");
		TextSizeFn textSize = (TextSizeFn)required(carbon, "TextSize");
		TextFaceFn textFace = (TextFaceFn)required(carbon, "TextFace");
		MoveToFn moveTo = (MoveToFn)required(carbon, "MoveTo");
		textFont(0);
		textSize(12);
		textFace(0);
		Rect first = {111, 222, 333, 444};
		Rect moved = {111, 222, 333, 444};
		moveTo(0, 0);
		textBounds(3, "ABC", &first);
		moveTo(20, 40);
		textBounds(3, "ABC", &moved);
		CHECK(same_rect(first, moved), "QDTextBounds depended on the pen location");
		CHECK(first.left <= 0 && first.right > first.left && first.top < first.bottom,
			"QDTextBounds returned an invalid ink rectangle {%d,%d,%d,%d}", first.top, first.left, first.bottom, first.right);

		QDFontInfoTest info = {0, 0, 0, 0};
		CHECK(fetch(0, 12, 0, &info) == noErr, "FetchFontInfo failed for the system font");
		CHECK(info.ascent > 0 && info.descent >= 0 && info.widMax > 0,
			"FetchFontInfo returned invalid metrics {%d,%d,%d,%d}", info.ascent, info.descent, info.widMax, info.leading);
		setPort(saved);
		disposePort(port);
	}

	/* On a 32-bit direct-color GWorld, the enable switch and minimum size control partial-coverage pixels. */
	NewGWorldFn newWorld = (NewGWorldFn)required(carbon, "NewGWorld");
	DisposeGWorldFn disposeWorld = (DisposeGWorldFn)required(carbon, "DisposeGWorld");
	GetGWorldPixMapFn getPixMap = (GetGWorldPixMapFn)required(carbon, "GetGWorldPixMap");
	LockPixelsFn lockPixels = (LockPixelsFn)required(carbon, "LockPixels");
	UnlockPixelsFn unlockPixels = (UnlockPixelsFn)required(carbon, "UnlockPixels");
	GetPixBaseAddrFn baseAddr = (GetPixBaseAddrFn)required(carbon, "GetPixBaseAddr");
	GetPixRowBytesFn rowBytes = (GetPixRowBytesFn)required(carbon, "GetPixRowBytes");
	EraseRectFn eraseRect = (EraseRectFn)required(carbon, "EraseRect");
	MoveToFn moveTo = (MoveToFn)required(carbon, "MoveTo");
	DrawTextFn drawText = (DrawTextFn)required(carbon, "DrawText");
	TextSizeFn textSize = (TextSizeFn)required(carbon, "TextSize");
	RGBForeColorFn fore = (RGBForeColorFn)required(carbon, "RGBForeColor");
	RGBBackColorFn back = (RGBBackColorFn)required(carbon, "RGBBackColor");
	Rect worldBounds = {0, 0, 64, 128};
	GWorldPtr world = NULL;
	CHECK(newWorld(&world, 32, &worldBounds, NULL, NULL, 0) == noErr && world != NULL, "NewGWorld failed");
	if (world) {
		setPort((GrafPtr)world);
		RGBColor black = {0, 0, 0}, white = {0xffff, 0xffff, 0xffff};
		fore(&black);
		back(&white);
		textSize(24);
		PixMapHandle pm = getPixMap(world);
		CHECK(pm && lockPixels(pm), "could not lock the GWorld pixels");
		int partial[3] = {0, 0, 0};
		for (int mode = 0; mode < 3; mode++) {
			/* disabled, enabled below the threshold, enabled above the threshold */
			setAA(mode != 0, mode == 1 ? 100 : 1);
			eraseRect(&worldBounds);
			moveTo(16, 40);
			drawText("S", 0, 1);
			unsigned char *pixels = (unsigned char *)baseAddr(pm);
			long stride = rowBytes(pm) & 0x3fff;
			for (int y = 0; y < 64; y++)
				for (int x = 0; x < 128; x++) {
					unsigned char *pixel = pixels + y * stride + x * 4;
					if ((pixel[1] != 0 && pixel[1] != 255) ||
					    (pixel[2] != 0 && pixel[2] != 255) ||
					    (pixel[3] != 0 && pixel[3] != 255))
						partial[mode]++;
				}
		}
		CHECK(partial[0] == 0, "disabled antialiasing left %d partial-coverage pixels", partial[0]);
		CHECK(partial[1] == 0, "the minimum font size left %d partial-coverage pixels below its threshold", partial[1]);
		CHECK(partial[2] > 0, "enabled antialiasing produced no partial-coverage pixels above its threshold");
		unlockPixels(pm);
		setPort(saved);
		disposeWorld(world);
	}
	setAA(initialAA, 12);

	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("PASS: QD antialias state, flags, bounds, metrics, and drawing\n");
	return 0;
#endif
}
