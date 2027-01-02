// CFLAGS: -framework Foundation
// Copyright (C) 2026 Darling developers
//
// Private data constants that Xcode 26.3 binds to: 13 in CoreSimulator (Xcode imports them from CoreSimulator; on
// macOS most live in its CoreSimDeviceIO subframework), 3 in LaunchServices, AMDErrorDomain in MobileDevice,
// and the first four words of kAMRestorableDeviceStateVersion2 (MobileDevice) and CONTAINER_PERSONA_PRIMARY
// (libsystem_containermanager). Values are what black-box macOS 26.1 probes X63 and X64 read through dlsym.
// Prints XCODE_PRIVATE_CONSTANTS_X63X64_OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static const char *const frameworks[] = {
	"/Library/Developer/PrivateFrameworks/CoreSimulator.framework/CoreSimulator",
	"/System/Library/Frameworks/CoreServices.framework/CoreServices",
	"/System/Library/PrivateFrameworks/MobileDevice.framework/MobileDevice",
	"/Library/Apple/System/Library/PrivateFrameworks/MobileDevice.framework/MobileDevice",
	"/usr/lib/system/libsystem_containermanager.dylib",
};

static const struct { const char *symbol, *value; } strings[] = {
	{ "SimAudioHostUseSystemDefaultDeviceUID", "__sim__hostUseSystemDefaultDeviceUID" },
	{ "SimDeviceLaunchApplicationKeyBinPref", "binpref" },
	{ "SimDeviceLaunchApplicationKeyPayloadURL", "payload_url" },
	{ "SimFeatureAlwaysOnDisplay", "com.apple.display.aot" },
	{ "SimFeatureCarPlay", "com.apple.carplay" },
	{ "SimFeatureDigitalCrown", "com.apple.hid.digital-crown" },
	{ "SimFeatureDigitalDial", "com.apple.hid.digital-dial" },
	{ "SimFeatureExternalDisplay", "com.apple.display.supports-external" },
	{ "SimFeatureInternalDisplay", "com.apple.display.integrated" },
	{ "SimFeatureKeyboard", "com.apple.hid.keyboard" },
	{ "SimFeaturePairing", "com.apple.CoreSimulator.pairing" },
	{ "SimFeatureSystemAppAccessibility", "com.apple.a11y.system-app-based" },
	{ "SimFeatureTouchID", "com.apple.touch-id" },
	{ "_kLSLaunchBeforeTranslocationLaunchBundlePathKey", "LSLaunchBeforeTranslocationLaunchBundlePathKey" },
	{ "_kLSOpenOptionAddToRecentsKey", "_kLSOpenOptionAddToRecentsKey" },
	{ "_kLSOpenOptionHideKey", "_kLSOpenOptionHideKey" },
	{ "AMDErrorDomain", "com.apple.mobiledevice" },
};

int main(void)
{
	int failures = 0;
	@autoreleasepool {
		for (size_t i = 0; i < sizeof(frameworks) / sizeof(frameworks[0]); i++)
			dlopen(frameworks[i], RTLD_LAZY);
		for (size_t i = 0; i < sizeof(strings) / sizeof(strings[0]); i++) {
			const CFTypeRef *p = dlsym(RTLD_DEFAULT, strings[i].symbol);
			if (p == NULL) {
				printf("FAIL: %s not found\n", strings[i].symbol);
				failures++;
			} else if (*p == NULL || CFGetTypeID(*p) != CFStringGetTypeID() ||
			           !CFEqual(*p, (__bridge CFStringRef)@(strings[i].value))) {
				printf("FAIL: %s is not the string \"%s\"\n", strings[i].symbol, strings[i].value);
				failures++;
			}
		}
		const int32_t *version = dlsym(RTLD_DEFAULT, "kAMRestorableDeviceStateVersion2");
		if (version == NULL || version[0] != 0 || version[1] != 1 || version[2] != 2 || version[3] != 3) {
			printf("FAIL: kAMRestorableDeviceStateVersion2 %s\n", version ? "is not {0, 1, 2, 3}" : "not found");
			failures++;
		}
		const char *const *persona = dlsym(RTLD_DEFAULT, "CONTAINER_PERSONA_PRIMARY");
		if (persona == NULL || *persona == NULL || strcmp(*persona, "com.apple.containermanager.primary-persona") != 0) {
			printf("FAIL: CONTAINER_PERSONA_PRIMARY %s\n", persona ? "has the wrong value" : "not found");
			failures++;
		}
	}
	if (failures != 0) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("XCODE_PRIVATE_CONSTANTS_X63X64_OK\n");
	return 0;
}
