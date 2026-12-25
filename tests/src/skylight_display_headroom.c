// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

// SLSDisplayGetCurrentHeadroom, which Digital Color Meter imports from SkyLight. It has no public declaration.
// Expected values: a program that called it on macOS 26.7.3 (25G342, arm64) with one standard dynamic range display.
//   clang tests/src/skylight_display_headroom.c -framework CoreGraphics -o skylight-display-headroom
// Run it with `darling shell`, with a display. Exits non-zero on failure.

#include <CoreGraphics/CoreGraphics.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
	void *lib = dlopen("/System/Library/PrivateFrameworks/SkyLight.framework/SkyLight", RTLD_NOW);
	float (*headroom)(uint32_t) = lib ? (float (*)(uint32_t))dlsym(lib, "SLSDisplayGetCurrentHeadroom") : NULL;
	if (!headroom) {
		printf("FAIL lookup: %s\n", dlerror());
		return 1;
	}

	CGDirectDisplayID displays[32], unknown = 0x7ffffff1;
	uint32_t count = 0;
	if (CGGetOnlineDisplayList(32, displays, &count) != kCGErrorSuccess || count == 0) {
		puts("FAIL no display to ask about");
		return 1;
	}

	int failures = 0;
	for (uint32_t i = 0; i < count; i++) {
		float value = headroom(displays[i]);
		printf("display %u: %.9g\n", displays[i], value);
		if (!(value >= 1)) {
			puts("FAIL a display has a headroom of at least 1");
			failures++;
		}
		if (displays[i] == unknown)
			unknown--;
	}
	if (!(headroom(kCGNullDirectDisplay) >= 1)) {
		puts("FAIL display 0 has a headroom of at least 1");
		failures++;
	}
	if (headroom(unknown) != 0) {
		puts("FAIL a display that does not exist has a headroom of 0");
		failures++;
	}
	if (failures)
		return 1;
	puts("PASS: skylight-display-headroom");
	return 0;
}
