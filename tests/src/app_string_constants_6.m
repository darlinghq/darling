// CFLAGS: -framework Foundation -fno-objc-arc
// Copyright (C) 2026 Darling Developers
// Strings that Books, Photos, Reminders, Podcasts, Mail and App Store import. The values are those of macOS 26.7.3, where the test also passes.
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
	library = open_library("/System/Library/PrivateFrameworks/AOSKit.framework/AOSKit");
	checkString(library, "kAOSDeviceListKey", @"devices");
	checkString(library, "kAOSDeviceModelDisplayNameKey", @"modelDisplayName");
	checkString(library, "kAOSDeviceModelKey", @"model");
	checkString(library, "kAOSDeviceNameKey", @"name");
	library = open_library("/System/Library/PrivateFrameworks/CPAnalytics.framework/CPAnalytics");
	checkString(library, "CPAnalyticsEventEditEntered", @"com.apple.photos.CPAnalytics.editEntered");
	checkString(library, "CPAnalyticsPayloadAssetCollectionKey", @"assetCollection");
	checkString(library, "CPAnalyticsPayloadAssetCollectionLocalIdentifierKey", @"assetCollectionLocalIdentifier");
	checkString(library, "CPAnalyticsPayloadAssetsKey", @"assets");
	library = open_library("/System/Library/PrivateFrameworks/CommerceKit.framework/CommerceKit");
	checkString(library, "CKMacAppStoreClientIdentifier", @"com.apple.appstore");
	library = open_library("/System/Library/PrivateFrameworks/FrontBoardServices.framework/FrontBoardServices");
	checkString(library, "FBSOpenApplicationOptionKeyLaunchOrigin", @"__LaunchOrigin");
	checkString(library, "FBSOpenApplicationOptionKeyUnlockDevice", @"__UnlockDevice");
	library = open_library("/System/Library/Frameworks/Carbon.framework/Carbon");
	checkString(library, "kTISPropertyIntendedLanguage", @"TISPropertyIntendedLanguage");
	library = open_library("/System/Library/Frameworks/CoreTelephony.framework/CoreTelephony");
	checkString(library, "kCTCellularDataUsagePolicy", @"kCTCellularDataUsagePolicy");
	library = open_library("/System/Library/Frameworks/Quartz.framework/Versions/A/Frameworks/PDFKit.framework/PDFKit");
	checkString(library, "PDFPageImageProperty_DrawBookmark", @"PDFPageImageProperty_DrawBookmark");
	checkString(library, "PDFTextSelectionMenuDidChangeScrollPosition", @"PDFTextSelectionMenuDidChangeScrollPosition");
	checkString(library, "PDFTextSelectionMenuWillChangeScrollPosition", @"PDFTextSelectionMenuWillChangeScrollPosition");
	printf("%s\n", failures ? "FAIL" : "PASS");
	[pool release];
	return failures != 0;
}
