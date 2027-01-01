// CFLAGS: -framework Foundation -fno-objc-arc
//
// Private names of UIKit, MessageUI, IntentsUI and libDiskUnlock that Books, Find My, Maps and Disk Utility link.
// Also passes on macOS 26.7.3 in a Mac Catalyst process. Prints PASS, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static int failures;

static void *library(const char *path)
{
	void *result = dlopen(path, RTLD_NOW);
	if (!result) {
		printf("FAIL %s: %s\n", path, dlerror());
		failures++;
	}
	return result;
}

int main(void)
{
	static const char *const classes[][2] = {
		{ "_UIRemoteViewController", "UIViewController" },
		{ "INUIRemoteViewController", "_UIRemoteViewController" },
		{ "MFComposeHeaderView", "UIView" },
		{ "MFComposeRecipient", "NSObject" },
		{ "MFComposeRecipientTextView", "MFComposeHeaderView" },
	};
	static const char *const functions[] = { "_UIAXAssignFocusToItem", "_UISheetFormSize", "_UIShowContextMenuByBuildingFromView" };
	@autoreleasepool {
		library("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit");
		library("/System/iOSSupport/System/Library/Frameworks/MessageUI.framework/MessageUI");
		library("/System/iOSSupport/System/Library/Frameworks/IntentsUI.framework/IntentsUI");
		void *unlock = library("/usr/lib/libDiskUnlock.dylib");
		for (size_t i = 0; i < sizeof(classes) / sizeof(*classes); i++) {
			Class class = objc_getClass(classes[i][0]);
			const char *super = class ? class_getName(class_getSuperclass(class)) : "none, class missing";
			if (strcmp(super, classes[i][1]) != 0) {
				printf("FAIL %s: superclass %s\n", classes[i][0], super);
				failures++;
			}
		}
		Class recipient = objc_getClass("MFComposeRecipient");
		if (![recipient conformsToProtocol: @protocol(NSCopying)] || ![recipient conformsToProtocol: @protocol(NSSecureCoding)]) {
			puts("FAIL MFComposeRecipient: protocols");
			failures++;
		}
		for (size_t i = 0; i < sizeof(functions) / sizeof(*functions); i++) {
			if (!dlsym(RTLD_DEFAULT, functions[i])) {
				printf("FAIL %s: missing\n", functions[i]);
				failures++;
			}
		}
		if (unlock && !dlsym(unlock, "DUUnlockVolumeWithOptions")) {
			puts("FAIL DUUnlockVolumeWithOptions: missing");
			failures++;
		}
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
