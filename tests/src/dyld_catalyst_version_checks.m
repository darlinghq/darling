/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * What the version checks of dyld answer in a macOS and in a Mac Catalyst
 * process, and that objects keep their reference count in themselves in both.
 * Run once as it is and once with DYLD_FORCE_PLATFORM=6.  Passes on macOS
 * 26.7.3.
 */
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <mach-o/dyld.h>

typedef struct { uint32_t platform, version; } build_version;
enum { macOS = 1, iOS = 2, tvOS = 3, catalyst = 6, simulator = 7 };

static int failures;
static void check(bool ok, const char *what)
{
	if (!ok) {
		failures++;
		printf("FAIL: %s\n", what);
	}
}

int main(void)
{
	uint32_t (*active)(void) = dlsym(RTLD_DEFAULT, "dyld_get_active_platform");
	bool (*sdk)(build_version) = dlsym(RTLD_DEFAULT, "dyld_program_sdk_at_least");
	bool (*minimum)(build_version) = dlsym(RTLD_DEFAULT, "dyld_program_minos_at_least");
	bool (*image)(const struct mach_header *, build_version) = dlsym(RTLD_DEFAULT, "dyld_sdk_at_least");
	const struct mach_header *program = _dyld_get_image_header(0);
	/* Any version there can be, and one that is never reached. */
	build_version old = { 0, 0x00010000 }, never = { 0, 0x00630000 };
	bool asCatalyst = active() == catalyst;

	printf("as %s\n", asCatalyst ? "Mac Catalyst" : "macOS");
	for (uint32_t platform = macOS; platform <= simulator; platform++) {
		bool own = asCatalyst ? platform == iOS || platform == catalyst : platform == macOS;
		char what[80];

		old.platform = never.platform = platform;
		snprintf(what, sizeof(what), "program and platform %u", platform);
		check(sdk(old) == own && minimum(old) == own, what);
		check(!sdk(never) && !minimum(never), what);
		check(!own || image(program, old), what);
	}
	if (asCatalyst) {
		old.platform = simulator;
		check(image(program, old), "an image is compared by the platform's base");
	}

	NSObject *object = [NSObject new];
	check((*(uintptr_t *)object & 1) != 0, "an object has its reference count in itself");
	printf("%d failures\n", failures);
	return failures != 0;
}
