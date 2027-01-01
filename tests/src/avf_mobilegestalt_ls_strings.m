// CFLAGS: -framework Foundation -fno-objc-arc
// Copyright (C) 2026 Darling Developers
// Strings that Podcasts, Maps, Photos, VoiceMemos, Books and Mail import from AVFoundation, MobileGestalt and LaunchServices.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

static int failures;

static void *open_library(const char *path)
{
	void *library = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (!library) {
		printf("FAIL dlopen: %s\n", dlerror());
		failures++;
	}
	return library;
}

static void checkString(void *library, const char *name, NSString *expected)
{
	NSString **value = library ? dlsym(library, name) : NULL;
	if (!value || ![*value isEqualToString:expected]) {
		printf("FAIL %s: %s\n", name, value ? [*value UTF8String] : "missing");
		failures++;
	}
}

int main(void)
{
	NSAutoreleasePool *pool = [NSAutoreleasePool new];
	void *library;
	library = open_library("/System/Library/Frameworks/AVFoundation.framework/AVFoundation");
	checkString(library, "AVAssetExportPresetPhotoStreamHD", @"AVAssetExportPresetPhotoStreamHD");
	checkString(library, "AVAssetExportPresetVoiceMemoALAC", @"AVAssetExportPresetVoiceMemoALAC");
	checkString(library, "AVAssetPreferPreciseDurationAndTimingKey", @"AVAssetPreferPreciseDurationAndTimingKey");
	checkString(library, "AVAssetReferenceRestrictionsKey", @"AVAssetReferenceRestrictionsKey");
	checkString(library, "AVURLAssetAlternativeConfigurationOptionsKey", @"AVURLAssetAlternativeConfigurationOptionsKey");
	checkString(library, "AVURLAssetAlternativeConfigurationServiceIdentifierKey", @"ServiceIdentifier");
	checkString(library, "AVURLAssetCacheKey", @"AVURLAssetCacheKey");
	checkString(library, "AVURLAssetDownloadCompleteSuccessNotification", @"AVURLAssetDownloadCompleteSuccessNotification");
	checkString(library, "AVURLAssetDownloadDestinationURLKey", @"AVURLAssetDownloadDestinationURLKey");
	library = open_library("/usr/lib/libMobileGestalt.dylib");
	checkString(library, "kMGQDiskUsageTotalDataAvailable", @"TotalDataAvailable");
	checkString(library, "kMGQDiskUsageTotalDataCapacity", @"TotalDataCapacity");
	checkString(library, "kMGQDiskUsageTotalDiskCapacity", @"TotalDiskCapacity");
	checkString(library, "kMGQDiskUsageTotalSystemAvailable", @"TotalSystemAvailable");
	checkString(library, "kMGQDiskUsageTotalSystemCapacity", @"TotalSystemCapacity");
	library = open_library("/System/Library/Frameworks/CoreServices.framework/CoreServices");
	checkString(library, "_kLSApplicationTypeToRestoreKey", @"LSApplicationTypeToRestore");
	printf("%s\n", failures ? "FAIL" : "PASS");
	[pool release];
	return failures != 0;
}
