/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>

static const char *const kDefaultPath =
	"/System/Library/PrivateFrameworks/SidecarCore.framework/Versions/A/SidecarCore";

struct ClassExpectation {
	const char *name;
	const char *superName;
	size_t lp64Size;
};

struct StringExpectation {
	const char *sym;
	const char *value;
};

static const struct ClassExpectation kClasses[] = {
	{ "SidecarDisplayReceivingManager", "NSObject", 8 },
	{ "SidecarRelayDelegateConduit", "NSObject", 8 },
	{ "SidecarService", "NSObject", 16 },
	{ "SidecarItem", "NSObject", 24 },
	{ "SidecarDisplaySendingDeviceSessionState", "NSObject", 32 },
	{ "SidecarMapTable", "NSObject", 32 },
	{ "SidecarPasteboardInfo", "NSObject", 32 },
	{ "SidecarStream", "NSObject", 56 },
	{ "SidecarDisplayManager", "NSObject", 72 },
	{ "SidecarSession", "NSObject", 88 },
	{ "SidecarDevice", "NSObject", 96 },
	{ "SidecarRequest", "NSObject", 160 },
	{ "SidecarResponse", "SidecarRequest", 168 },
	{ "SidecarDebugRequest", "SidecarResponse", 168 },
	{ "SidecarDisplayConfig", "NSObject", 192 },
};

static const struct StringExpectation kStrings[] = {
	{ "SidecarDevicesChangedNotification", "SidecarDevicesChangedNotification" },
	{ "SidecarDisplayManagerConnectedDevicesChangedNotification", "SidecarDisplayManagerConnectedDevicesChangedNotification" },
	{ "SidecarDisplayManagerPreferencesChangedNotification", "SidecarDisplayManagerPreferencesChangedNotification" },
	{ "SidecarDisplayReceivingManagerSendingDeviceSessionStatesChangedNotification", "SidecarDisplayReceivingManagerSendingDeviceSessionStatesChangedNotification" },
	{ "SidecarErrorDomain", "SidecarErrorDomain" },
	{ "SidecarPasteboardInfoType", "com.apple.sidecar.pasteboard-info" },
	{ "SidecarServiceNameAnnotation", "SidecarServiceNameAnnotation" },
	{ "SidecarServiceNameCapture", "SidecarServiceNameCapture" },
	{ "SidecarServiceNameDisplay", "SidecarServiceNameDisplay" },
	{ "SidecarServiceNameMarkupDisplay", "SidecarServiceNameMarkupDisplay" },
	{ "SidecarServiceNameScanDocument", "SidecarServiceNameScanDocument" },
	{ "SidecarServiceNameScanLosslessDocument", "SidecarServiceNameScanLosslessDocument" },
	{ "SidecarServiceNameSignature", "SidecarServiceNameSignature" },
	{ "SidecarServiceNameSketch", "SidecarServiceNameSketch" },
	{ "SidecarServiceNameTakePhoto", "SidecarServiceNameTakePhoto" },
};

/* Non-string symbols: checked for dlsym != NULL only, never deref'd or called */
static const char *const kOpaqueNonClassSymbols[] = {
	"SidecarPDFDefaultPageRect",
	"SidecarPDFJPEGCompression",
	"SidecarDeviceGeneration",
	"SidecarDeviceVisualDetectabilityAsNSString",
	"SidecarDiagnose",
	"SidecarDisplayIsSupportedMac",
	"SidecarDisplayIsSupportedReceivingDevice",
	"SidecarGetProcessUniqueID",
	"SidecarMapTableAddObject",
	"SidecarMapTableCreateStrong",
	"SidecarMapTableCreateWeak",
	"SidecarMapTableGetCount",
	"SidecarMapTableGetHandle",
	"SidecarMapTableGetObject",
	"SidecarMapTableIterateObjects",
	"SidecarMapTableRemoveAllObjects",
	"SidecarMapTableRemoveObject",
	"SidecarMapTableReplaceObject",
	"SidecarMessageCreateMutable",
	"SidecarMessageGetDefaults",
	"SidecarMessageGetDictionaryRepresentation",
	"SidecarMessageGetItemData",
	"SidecarMessageGetRequestID",
	"SidecarMessageGetServiceName",
	"SidecarMessageGetTransferID",
	"SidecarMessageGetType",
	"SidecarMessageSetDefaults",
	"SidecarMessageSetItemData",
	"SidecarMessageSetItemMetaData",
	"SidecarMessageSetRequestID",
	"SidecarMessageSetServiceName",
	"SidecarMessageSetTransferID",
	"SidecarMessageSetType",
	"SidecarOptOutOfReconnect",
	"SidecarRegisterServicePresenter",
	"SidecarRegisterServiceProvider",
	"SidecarServicePresenterReady",
	"SidecarServiceProviderReady",
	"SidecarSessionStateAsNSString",
	"makeDeviceIdentifierMap",
};

static void *lookup_sym(void *handle, const char *name, int *failures)
{
	(void)dlerror();
	void *sym = dlsym(handle, name);
	const char *err = dlerror();
	if (err != NULL || sym == NULL) {
		fprintf(stderr, "FAIL: dlsym(%s): %s\n", name, err != NULL ? err : "NULL");
		(*failures)++;
		return NULL;
	}
	return sym;
}

int main(int argc, char **argv)
{
	const char *path = (argc > 1 && argv[1][0] != '\0') ? argv[1] : kDefaultPath;
	int failures = 0;

	(void)dlerror();
	void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (handle == NULL) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlopen(%s): %s\n", path, err != NULL ? err : "unknown");
		return 1;
	}

	@autoreleasepool {
		for (size_t i = 0; i < sizeof(kOpaqueNonClassSymbols) / sizeof(kOpaqueNonClassSymbols[0]); i++) {
			(void)lookup_sym(handle, kOpaqueNonClassSymbols[i], &failures);
		}

		for (size_t i = 0; i < sizeof(kStrings) / sizeof(kStrings[0]); i++) {
			void *sym = lookup_sym(handle, kStrings[i].sym, &failures);
			if (sym == NULL) {
				continue;
			}
			NSString *val = *(NSString *const *)sym;
			NSString *expected = [NSString stringWithUTF8String:kStrings[i].value];
			BOOL isStr = (val != nil && [val isKindOfClass:[NSString class]]);
			if (!isStr || ![val isEqualToString:expected]) {
				fprintf(stderr, "FAIL: %s got=%s expected=%s\n",
					kStrings[i].sym,
					val == nil ? "nil" : (isStr ? [val UTF8String] : "<non-NSString>"),
					kStrings[i].value);
				failures++;
			}
		}

		for (size_t i = 0; i < sizeof(kClasses) / sizeof(kClasses[0]); i++) {
			Class cls = objc_getClass(kClasses[i].name);
			if (cls == Nil) {
				fprintf(stderr, "FAIL: missing class %s\n", kClasses[i].name);
				failures++;
				continue;
			}
			Class expectedSuper = objc_getClass(kClasses[i].superName);
			Class actualSuper = class_getSuperclass(cls);
			if (expectedSuper == Nil || actualSuper != expectedSuper) {
				fprintf(stderr, "FAIL: %s super got=%s expected=%s\n",
					kClasses[i].name, actualSuper ? class_getName(actualSuper) : "Nil", kClasses[i].superName);
				failures++;
			}
			size_t actualSize = class_getInstanceSize(cls);
#if defined(__LP64__)
			if (actualSize != kClasses[i].lp64Size) {
				fprintf(stderr, "FAIL: %s instanceSize got=%zu expected=%zu\n",
					kClasses[i].name, actualSize, kClasses[i].lp64Size);
				failures++;
			}
#else
			if (actualSize == 0) {
				fprintf(stderr, "FAIL: %s instanceSize == 0\n", kClasses[i].name);
				failures++;
			}
#endif
		}
	}

	(void)dlerror();
	if (dlclose(handle) != 0) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlclose failed: %s\n", err != NULL ? err : "unknown");
		failures++;
	}

	if (failures != 0) {
		return 1;
	}

	printf("PASS: sidecarcore_test\n");
	return 0;
}
