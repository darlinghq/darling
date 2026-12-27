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

// expected: the value
static const struct name constants[] = {
	{"CloudDocs", "BRCloudDocsErrorDomain", "BRCloudDocsErrorDomain"},
	{"CoreMediaStream", "kMSASModelErrorDomain", "MSASModelErrorDomain"},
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
				id object = ((id (*)(id, SEL, id))objc_msgSend)([cls alloc], sel_registerName("initWithDarling:"), nil);
				ok = object && object_getClass(object) == cls
					&& !((id (*)(id, SEL))objc_msgSend)(object, unknown)
					&& !((id (*)(id, SEL))objc_msgSend)((id)cls, unknown);
			}
			printf("%s %s\n", ok ? "ok" : "FAIL", n->symbol);
			failures += !ok;
		}
		for (size_t i = 0; i < sizeof constants / sizeof *constants; i++) {
			const struct name *n = &constants[i];
			NSString **address = find(n->framework, n->symbol);
			BOOL ok = address && [*address isEqual:@(n->expected)];
			printf("%s %s\n", ok ? "ok" : "FAIL", n->symbol);
			failures += !ok;
		}
	}
	printf("%d failures\n", failures);
	return failures != 0;
}
