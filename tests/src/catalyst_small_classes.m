// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Classes of small private libraries that Home and Journal import, as on macOS 26.
// On a Mac: clang -fno-objc-arc -target x86_64-apple-ios26.0-macabi -isysroot "$(xcrun --show-sdk-path)"
// catalyst_small_classes.m -framework Foundation

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>

// For libraries of ours that were built on a Mac: ROOT is their folder.
#ifndef ROOT
#define ROOT ""
#endif

static const char *const paths[] = {
	ROOT "/System/iOSSupport/System/Library/PrivateFrameworks/HomeUICommon.framework/HomeUICommon",
	ROOT "/System/iOSSupport/System/Library/PrivateFrameworks/PhotosUICore.framework/PhotosUICore",
};

// Index of the library, class, superclass
static const struct { int library; const char *name, *parent; } classes[] = {
	{ 0, "HUFontUtilities", "NSObject" },
	{ 0, "HUIconView", "UIView" },
	{ 0, "HUScheduleAccessViewController", "UIViewController" },
	{ 1, "PXPlacesMapController", "NSObject" },
	{ 1, "PXPlacesMapGeometricClusterLayout", "PXPlacesMapLayout" },
	{ 1, "PXPlacesMapInPlaceUpdatePlan", "NSObject" },
	{ 1, "PXPlacesMapPipeline", "NSObject" },
	{ 1, "PXPlacesMapPointAnnotation", "NSObject" },
	{ 1, "PXPlacesMapThumbnailClusterLayout", "PXPlacesMapLayout" },
	{ 1, "PXPlacesMapThumbnailRenderer", "NSObject" },
	{ 1, "PXPlacesMapView", "MKMapView" },
	{ 1, "PXPlacesPopoverImageFactory", "NSObject" },
	{ 1, "PXPlacesStore", "NSObject" },
};

static int failures;

static void expect(BOOL condition, const char *what)
{
	if (condition) return;
	printf("FAIL: %s\n", what);
	failures++;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		void *handles[2];
		for (int i = 0; i < 2; i++) {
			handles[i] = dlopen(paths[i], RTLD_NOW);
			expect(handles[i] != NULL, paths[i]);
		}
		for (size_t i = 0; i < sizeof(classes) / sizeof(*classes); i++) {
			void *handle = handles[classes[i].library];
			Class class = handle ? dlsym(handle, [[NSString stringWithFormat:@"OBJC_CLASS_$_%s", classes[i].name] UTF8String]) : Nil;
			expect(class && !strcmp(class_getName(class_getSuperclass(class)), classes[i].parent), classes[i].name);
#ifdef DARLING
			// The classes are stubs here: a message that nobody implements gives nil.
			expect(class && ![(id)class performSelector:@selector(darlingTestMessage)], classes[i].name);
#endif
		}
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
