// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The classes and constants that some applications import from small private frameworks.
// An argument names a directory to use in place of /System/Library/PrivateFrameworks.
// --names-only checks Apple's frameworks, which do not answer as the placeholders here do.

#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <objc/message.h>

struct name {
	const char *framework, *symbol, *expected;
};

// expected: the superclass
static const struct name classes[] = {
	{"FMCoreLite", "FMPreferencesUtil", "NSObject"},
	{"FMF", "FMFFence", "NSObject"},
	{"FindMyDevice", "FMDSharedConfiguration", "NSObject"},
	{"BluetoothManager", "BluetoothManager", "NSObject"},
	{"BluetoothServices", "BTAudioSession", "NSObject"},
	{"BackgroundTaskManagement", "BTMItem", "NSObject"},
	{"BackgroundTaskManagement", "BTMManager", "NSObject"},
	{"CloudSharing", "CSCloudSharing", "NSObject"},
	{"FamilyCircleUI", "FAProfilePictureStore", "NSObject"},
	{"CoreBluetoothUI", "CBDeviceCollectionView", "NSViewController"},
};

// Darling gives each the name of its symbol (GUESS); the values of macOS are not looked at.
static const struct name constants[] = {
	{"CloudDocs", "BRCloudDocsErrorDomain"},
	{"CoreMediaStream", "kMSASModelErrorDomain"},
};

static const char *root = "/System/Library/PrivateFrameworks";

// The address of a symbol, if the named framework itself has it.
static void *find(const char *framework, const char *symbol)
{
	char path[1024], prefix[1024];
	snprintf(prefix, sizeof prefix, "%s/%s.framework/", root, framework);
	snprintf(path, sizeof path, "%s%s", prefix, framework);
	void *handle = dlopen(path, RTLD_NOW);
	if (!handle) {
		printf("%s\n", dlerror());
		return NULL;
	}
	void *address = dlsym(handle, symbol);
	Dl_info info;
	if (!address || !dladdr(address, &info) || !strstr(info.dli_fname, prefix))
		return NULL;
	return address;
}

int main(int argc, char **argv)
{
	int failures = 0;
	BOOL namesOnly = argc > 1 && strcmp(argv[1], "--names-only") == 0;
	if (argc > 1 && !namesOnly)
		root = argv[1];
	@autoreleasepool {
		for (size_t i = 0; i < sizeof classes / sizeof *classes; i++) {
			const struct name *n = &classes[i];
			char symbol[256];
			snprintf(symbol, sizeof symbol, "OBJC_CLASS_$_%s", n->symbol);
			// Not objc_getClass: a test of another copy may find Apple's class in the process.
			Class cls = [(id)find(n->framework, symbol) class];
			BOOL ok = cls && strcmp(class_getName(cls), n->symbol) == 0
				&& strcmp(class_getName(class_getSuperclass(cls)), n->expected) == 0;
			if (ok && !namesOnly) {
				SEL unknown = sel_registerName("darlingUnknownMessage");
				id object = [[cls alloc] init];
				ok = object
					&& !((id (*)(id, SEL, id))objc_msgSend)([cls alloc], sel_registerName("initWithDarling:"), nil)
					&& !((id (*)(id, SEL))objc_msgSend)(object, unknown)
					&& !((id (*)(id, SEL))objc_msgSend)((id)cls, unknown);
			}
			printf("%s %s\n", ok ? "ok" : "FAIL", n->symbol);
			failures += !ok;
		}
		for (size_t i = 0; i < sizeof constants / sizeof *constants; i++) {
			const struct name *n = &constants[i];
			NSString **address = find(n->framework, n->symbol);
			BOOL ok = address && [*address isKindOfClass:[NSString class]] && [*address length] > 0
				&& (namesOnly || [*address isEqualToString:@(n->symbol)]);
			printf("%s %s\n", ok ? "ok" : "FAIL", n->symbol);
			failures += !ok;
		}
		BOOL (*managed)(BOOL *, NSError **) = find("CloudDocs", "BRLoggedInUserHasManagedAppleID");
		// bit 0 passes the first argument, bit 1 the second
		for (int given = 0; managed && given < 4; given++) {
			unsigned char isManaged = 0x5a;
			NSError *error = nil;
			BOOL ok = !managed(given & 1 ? (BOOL *)&isManaged : NULL, given & 2 ? &error : NULL);
			if (given & 1)
				ok = ok && isManaged == 0;
			if (given & 2) {
				ok = ok && [error isKindOfClass:[NSError class]];
				if (!namesOnly)
					ok = ok && [[error domain] isEqual:NSCocoaErrorDomain] && [error code] == NSFeatureUnsupportedError;
			}
			printf("%s BRLoggedInUserHasManagedAppleID %d\n", ok ? "ok" : "FAIL", given);
			failures += !ok;
		}
		if (!managed) {
			printf("FAIL BRLoggedInUserHasManagedAppleID\n");
			failures++;
		}
	}
	printf("%d failures\n", failures);
	return failures != 0;
}
