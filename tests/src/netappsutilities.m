/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

static const char *const kDefaultPath =
	"/System/Library/PrivateFrameworks/NetAppsUtilities.framework/NetAppsUtilities";

struct ClassExpectation {
	const char *name;
	const char *superName;
	size_t lp64Size;
};

static const struct ClassExpectation kClasses[] = {
	{ "NACancelationToken", "NSObject", 24 },
	{ "NADeallocationSentinel", "NSObject", 32 },
	{ "NADecayingTimer", "NSObject", 40 },
	{ "NADelegateDispatcher", "NSObject", 56 },
	{ "NADelegateMethodLogSettings", "NSObject", 40 },
	{ "NADescriptionBuilder", "NSObject", 56 },
	{ "NAFuture", "NSObject", 56 },
	{ "NAGroupDiffOperation", "NSObject", 40 },
	{ "NAGroupedItemDiff", "NSObject", 48 },
	{ "NAIdentity", "NSObject", 16 },
	{ "NAIdentityBuilder", "NSObject", 24 },
	{ "NAItemDiffOperation", "NSObject", 40 },
	{ "NAMutableTreeNode", "NATreeNode", 24 },
	{ "NAPair", "NSObject", 24 },
	{ "NAPromise", "NSObject", 16 },
	{ "NAQueue", "NSObject", 24 },
	{ "NAScheduler", "NSObject", 8 },
	{ "NASimpleDiffableItemGroup", "NSObject", 24 },
	{ "NATreeNode", "NSObject", 24 },
	{ "NAUniqueArrayDiff", "NSObject", 56 },
	{ "NAUniqueArrayDiffOptions", "NSObject", 40 },
	{ "NAValueThrottler", "NSObject", 48 },
};

static const char *const kBlockSymbols[] = {
	"kNAIdentityBuilderDefaultComparisonBlock",
	"kNAIdentityBuilderDefaultDoubleComparisionBlock",
	"kNAIdentityBuilderDefaultFloatComparisionBlock",
	"kNAIdentityBuilderDefaultHashBlock",
	"kNAIdentityBuilderDefaultNSNumberComparisonBlock",
	"kNAIdentityBuilderPointerComparisonBlock",
	"kNAIdentityBuilderPointerHashBlock",
};

static const char *const kNonClassSymbols[] = {
	"NAErrorDomain",
	"kNAIdentityBuilderDefaultComparisonBlock",
	"kNAIdentityBuilderDefaultDoubleComparisionBlock",
	"kNAIdentityBuilderDefaultFloatComparisionBlock",
	"kNAIdentityBuilderDefaultHashBlock",
	"kNAIdentityBuilderDefaultNSNumberComparisonBlock",
	"kNAIdentityBuilderPointerComparisonBlock",
	"kNAIdentityBuilderPointerHashBlock",
	"NAFutureCallbackStack",
	"NACancelableCancel",
	"NAEmptyResult",
	"NAEqualObjects",
	"NAStringFromBOOL",
	"NSStringFromNADiffOperationType",
	"_NADictionaryOfMetrics",
	"_NAPopScopedDescriptor",
	"_NAPushScopedDescriptor",
};

static void *require_sym(void *handle, const char *name)
{
	(void)dlerror();
	void *sym = dlsym(handle, name);
	const char *err = dlerror();
	if (err != NULL || sym == NULL) {
		fprintf(stderr, "FAIL: dlsym(%s): %s\n", name, err != NULL ? err : "NULL");
		return NULL;
	}
	return sym;
}

int main(int argc, char **argv)
{
	const char *path = (argc >= 2 && argv[1][0] != '\0') ? argv[1] : kDefaultPath;
	(void)dlerror();
	void *handle = dlopen(path, RTLD_NOW);
	if (handle == NULL) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlopen(%s): %s\n", path, err != NULL ? err : "unknown");
		return 1;
	}

	@autoreleasepool {
		for (size_t i = 0; i < sizeof(kNonClassSymbols) / sizeof(kNonClassSymbols[0]); i++) {
			if (require_sym(handle, kNonClassSymbols[i]) == NULL) {
				(void)dlclose(handle);
				return 1;
			}
		}

		for (size_t i = 0; i < sizeof(kClasses) / sizeof(kClasses[0]); i++) {
			Class cls = objc_getClass(kClasses[i].name);
			if (cls == Nil) {
				fprintf(stderr, "FAIL: missing class %s\n", kClasses[i].name);
				(void)dlclose(handle);
				return 1;
			}
			Class expectedSuper = objc_getClass(kClasses[i].superName);
			if (expectedSuper == Nil || class_getSuperclass(cls) != expectedSuper) {
				fprintf(stderr, "FAIL: superclass mismatch for %s\n", kClasses[i].name);
				(void)dlclose(handle);
				return 1;
			}
#if defined(__LP64__)
			size_t actualSize = class_getInstanceSize(cls);
			if (actualSize != kClasses[i].lp64Size) {
				fprintf(stderr, "FAIL: instanceSize mismatch for %s: got %zu expected %zu\n",
					kClasses[i].name, actualSize, kClasses[i].lp64Size);
				(void)dlclose(handle);
				return 1;
			}
#endif
		}

		void *domSym = require_sym(handle, "NAErrorDomain");
		if (domSym == NULL) {
			(void)dlclose(handle);
			return 1;
		}
		NSString *domain = *(NSString *const *)domSym;
		if (domain == nil || ![domain isEqualToString:@"NAErrorDomain"]) {
			fprintf(stderr, "FAIL: NAErrorDomain value mismatch\n");
			(void)dlclose(handle);
			return 1;
		}

		for (size_t i = 0; i < sizeof(kBlockSymbols) / sizeof(kBlockSymbols[0]); i++) {
			void *blkSym = require_sym(handle, kBlockSymbols[i]);
			if (blkSym == NULL) {
				(void)dlclose(handle);
				return 1;
			}
			id blk = *(id *)blkSym;
			const char *clsName = blk != nil ? object_getClassName(blk) : NULL;
			if (clsName == NULL || strcmp(clsName, "__NSGlobalBlock__") != 0) {
				fprintf(stderr, "FAIL: %s class=%s\n", kBlockSymbols[i], clsName ? clsName : "NULL");
				(void)dlclose(handle);
				return 1;
			}
		}

		void *emptySym = require_sym(handle, "NAEmptyResult");
		void *eqSym = require_sym(handle, "NAEqualObjects");
		void *boolSym = require_sym(handle, "NAStringFromBOOL");
		if (emptySym == NULL || eqSym == NULL || boolSym == NULL) {
			(void)dlclose(handle);
			return 1;
		}

		id (*emptyFn)(void) = NULL;
		BOOL (*eqFn)(id, id) = NULL;
		NSString *(*boolFn)(BOOL) = NULL;
		memcpy(&emptyFn, &emptySym, sizeof(emptyFn));
		memcpy(&eqFn, &eqSym, sizeof(eqFn));
		memcpy(&boolFn, &boolSym, sizeof(boolFn));

		if (emptyFn() != [NSNull null]) {
			fprintf(stderr, "FAIL: NAEmptyResult != NSNull\n");
			(void)dlclose(handle);
			return 1;
		}

		NSString *ab = [NSString stringWithFormat:@"%s%s", "a", "b"];
		if (!eqFn(nil, nil) || eqFn(nil, @"a") || eqFn(@"a", nil) || !eqFn(@"ab", ab) || eqFn(@"a", @"b")) {
			fprintf(stderr, "FAIL: NAEqualObjects check failed\n");
			(void)dlclose(handle);
			return 1;
		}

		NSString *yesStr = boolFn(YES);
		NSString *noStr = boolFn(NO);
		if (yesStr == nil || ![yesStr isEqualToString:@"YES"] || noStr == nil || ![noStr isEqualToString:@"NO"]) {
			fprintf(stderr, "FAIL: NAStringFromBOOL check failed\n");
			(void)dlclose(handle);
			return 1;
		}
	}

	(void)dlerror();
	if (dlclose(handle) != 0) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlclose failed: %s\n", err != NULL ? err : "unknown");
		return 1;
	}

	printf("PASS: netappsutilities_test\n");
	return 0;
}
