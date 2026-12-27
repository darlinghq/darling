/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>

static const char *const kDefaultPath =
	"/System/Library/PrivateFrameworks/SharedWebCredentials.framework/Versions/A/SharedWebCredentials";

struct ClassExpectation {
	const char *name;
	size_t lp64Size;
};

struct StringExpectation {
	const char *sym;
	const char *value;
};

static const struct ClassExpectation kClasses[] = {
	{ "_SWCApplicationIdentifier", 32 },
	{ "_SWCChatterboxResolver", 40 },
	{ "_SWCDomain", 32 },
	{ "_SWCGeneration", 24 },
	{ "_SWCPattern", 24 },
	{ "_SWCPatternList", 8 },
	{ "_SWCPatternMatchingEngine", 24 },
	{ "_SWCPatternMatchingResult", 24 },
	{ "_SWCPrefs", 8 },
	{ "_SWCServiceDetails", 24 },
	{ "_SWCServiceSettings", 40 },
	{ "_SWCServiceSpecifier", 32 },
	{ "_SWCSubstitutionVariableList", 8 },
	{ "_SWCTrackingDomainInfo", 24 },
};

static const struct StringExpectation kStrings[] = {
	{ "_SWCErrorDomain", "SWCErrorDomain" },
	{ "_SWCServiceSettingsDidChangeNotification", "com.apple.swc.serviceSettingsDidChangeNotification" },
	{ "_SWCServiceTypeActivityContinuation", "activitycontinuation" },
	{ "_SWCServiceTypeAppClips", "appclips" },
	{ "_SWCServiceTypeAppLinks", "applinks" },
	{ "_SWCServiceTypeAuthServices", "authsrv" },
	{ "_SWCServiceTypeMessageFiltering", "messagefilter" },
	{ "_SWCServiceTypeSpamReporting", "classificationreport" },
	{ "_SWCServiceTypeWebCredentials", "webcredentials" },
	{ "_SWCXPCServiceName", "com.apple.SharedWebCredentials" },
};

static const char *const kNonClassSymbols[] = {
	"_SWCErrorDomain",
	"_SWCServiceSettingsDidChangeNotification",
	"_SWCServiceTypeActivityContinuation",
	"_SWCServiceTypeAppClips",
	"_SWCServiceTypeAppLinks",
	"_SWCServiceTypeAuthServices",
	"_SWCServiceTypeMessageFiltering",
	"_SWCServiceTypeSpamReporting",
	"_SWCServiceTypeWebCredentials",
	"_SWCXPCServiceName",
	"_SWCServiceTypeMaximumDetailsCount",
	"_SWCCanAuditTokenConnect",
	"_SWCDiagnosticStorage",
	"_SWCEnabledConfigurationGetFromDetails",
	"_SWCFieldsEncodeWithCoder",
	"_SWCFieldsLogDebugDescription",
	"_SWCFieldsMakeWithCoder",
	"_SWCFileIsTTY",
	"_SWCForceTTY",
	"_SWCGetAuditTokenForSelf",
	"_SWCGetBundle",
	"_SWCGetServerConnection",
	"_SWCGetServerInterface",
	"_SWCIsAuditTokenEntitled",
	"_SWCLogHeader",
	"_SWCLogLine",
	"_SWCLogObject",
	"_SWCLogSeparator",
	"_SWCLogSubsystem",
	"_SWCLogValueForKey",
	"_SWCServerIsUsingTestListener",
	"_SWCServiceApprovalStateGetDebugDescription",
	"_SWCServiceTypeCanonicalize",
	"_SWCServiceTypeIsWhitelisted",
	"_SWCServiceTypeIsWhitelistedForAppClips",
	"_SWCSetServerListenerForTests",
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
		/* Verify all 36 non-class symbols resolve; never deref/call unknown ones */
		for (size_t i = 0; i < sizeof(kNonClassSymbols) / sizeof(kNonClassSymbols[0]); i++) {
			(void)lookup_sym(handle, kNonClassSymbols[i], &failures);
		}

		for (size_t i = 0; i < sizeof(kStrings) / sizeof(kStrings[0]); i++) {
			void *sym = lookup_sym(handle, kStrings[i].sym, &failures);
			if (sym == NULL) {
				continue;
			}
			NSString *val = *(NSString *const *)sym;
			NSString *expected = [NSString stringWithUTF8String:kStrings[i].value];
			if (val == nil || ![val isKindOfClass:[NSString class]] || ![val isEqualToString:expected]) {
				fprintf(stderr, "FAIL: string constant %s mismatch\n", kStrings[i].sym);
				failures++;
			}
		}

		Class nsobject = objc_getClass("NSObject");
		if (nsobject == Nil) {
			fprintf(stderr, "FAIL: missing NSObject class\n");
			failures++;
		}
		for (size_t i = 0; i < sizeof(kClasses) / sizeof(kClasses[0]); i++) {
			Class cls = objc_getClass(kClasses[i].name);
			if (cls == Nil) {
				fprintf(stderr, "FAIL: missing class %s\n", kClasses[i].name);
				failures++;
				continue;
			}
			if (class_getSuperclass(cls) != nsobject) {
				fprintf(stderr, "FAIL: superclass mismatch for %s\n", kClasses[i].name);
				failures++;
			}
#if defined(__LP64__)
			size_t actualSize = class_getInstanceSize(cls);
			if (actualSize != kClasses[i].lp64Size) {
				fprintf(stderr, "FAIL: instanceSize mismatch for %s: got %zu expected %zu\n",
					kClasses[i].name, actualSize, kClasses[i].lp64Size);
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

	printf("PASS: sharedwebcredentials_test\n");
	return 0;
}
