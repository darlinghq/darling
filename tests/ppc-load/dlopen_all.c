// Copyright (C) 2026 Lubos Dolezel
// A C program for 32-bit PowerPC (Mac OS X 10.5) that loads, with dlopen(RTLD_NOW), the images a classic application
// reaches: Foundation, ColorSync, the Carbon umbrella and the images of the Toolbox groups of LaunchCFMApp
// (src/frameworks/Carbon/LaunchCFMApp/cfm_libmap.c). RTLD_NOW binds every symbol of an image and of the images it
// depends on when the image is loaded, so an image that names a symbol no loaded image defines, or a library that has
// no ppc slice, fails here (dlopen(3)). Prints a line for each image and, at the end, PASS or the number of failures.
//
//   dlopen_all [<image path>...]      the images to load instead of the built-in list
#include <dlfcn.h>
#include <stdio.h>

#define FRAMEWORKS "/System/Library/Frameworks/"
#define TOP(name) FRAMEWORKS name ".framework/Versions/A/" name
#define NESTED(umbrella, name) \
	FRAMEWORKS umbrella ".framework/Versions/A/Frameworks/" name ".framework/Versions/A/" name

static const char *const images[] = {
	FRAMEWORKS "Foundation.framework/Versions/C/Foundation",
	TOP("ColorSync"),
	TOP("CoreFoundation"),
	TOP("Carbon"),
	TOP("ApplicationServices"),
	TOP("CoreServices"),
	NESTED("Carbon", "HIToolbox"),
	NESTED("Carbon", "CarbonSound"),
	NESTED("ApplicationServices", "QD"),
	NESTED("ApplicationServices", "HIServices"),
	NESTED("ApplicationServices", "ATS"),
	NESTED("CoreServices", "CarbonCore"),
	NESTED("CoreServices", "AE"),
	NESTED("CoreServices", "LaunchServices"),
	NESTED("CoreServices", "OSServices"),
	NULL
};

int main(int argc, char **argv)
{
	const char *const *list = images;
	int failures = 0, i;

	if (argc > 1)
		list = (const char *const *)argv + 1;
	for (i = 0; list[i] != NULL; i++) {
		void *handle = dlopen(list[i], RTLD_NOW);
		if (handle != NULL) {
			printf("ok: %s\n", list[i]);
		} else {
			const char *why = dlerror();
			printf("FAIL: %s: %s\n", list[i], why != NULL ? why : "(no message)");
			failures++;
		}
	}
	if (failures == 0)
		printf("PASS: %d images loaded\n", i);
	else
		printf("FAIL: %d of %d images did not load\n", failures, i);
	return failures != 0;
}
