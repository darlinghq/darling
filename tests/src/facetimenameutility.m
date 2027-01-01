/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Verifies the Darling minimal forwarding-stub contract for
   FaceTimeNameUtility.framework only (MRC): version symbol linkage and dlsym
   identity, FTNUServiceNames class/metaclass/NSObject superclass (GUESS) and
   zero added ivars, respondsToSelector: == NO, alloc/init/release, 0-arg and
   1-arg forwarded class and instance calls returning nil, and intact
   NSObject behavior. This does NOT verify real macOS runtime semantics. */

#import <FaceTimeNameUtility/FaceTimeNameUtility.h>
#import <dlfcn.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
	@autoreleasepool {
		int failures = 0;

		/* Fixture A: link and dlsym binding for version exports */
		void *h = dlopen("/System/Library/PrivateFrameworks/FaceTimeNameUtility.framework/Versions/A/FaceTimeNameUtility", RTLD_NOW);
		if (h == NULL) {
			const char *err = dlerror();
			printf("FAIL dlopen FaceTimeNameUtility: %s\n", err ? err : "(unknown)");
			return 1;
		}
		(void)dlerror();
		double *verNumPtr = (double *)dlsym(h, "FaceTimeNameUtilityVersionNumber");
		const char *verNumErr = (verNumPtr == NULL) ? dlerror() : NULL;
		if (verNumPtr != &FaceTimeNameUtilityVersionNumber || FaceTimeNameUtilityVersionNumber != 1.0) {
			printf("FAIL FaceTimeNameUtilityVersionNumber mismatch (%p vs %p, val=%f, err=%s)\n",
				(void *)verNumPtr, (void *)&FaceTimeNameUtilityVersionNumber,
				FaceTimeNameUtilityVersionNumber, verNumErr ? verNumErr : "(none)");
			++failures;
		}
		(void)dlerror();
		const unsigned char *verStrPtr = (const unsigned char *)dlsym(h, "FaceTimeNameUtilityVersionString");
		const char *verStrErr = (verStrPtr == NULL) ? dlerror() : NULL;
		const char *expectedVerStr = "@(#)PROGRAM:FaceTimeNameUtility\n";
		if (verStrPtr != FaceTimeNameUtilityVersionString ||
		    strcmp((const char *)FaceTimeNameUtilityVersionString, expectedVerStr) != 0) {
			printf("FAIL FaceTimeNameUtilityVersionString mismatch (%p vs %p, err=%s)\n",
				(void *)verStrPtr, (void *)FaceTimeNameUtilityVersionString,
				verStrErr ? verStrErr : "(none)");
			++failures;
		}

		/* Fixture B: ObjC class, metaclass, GUESS NSObject superclass, zero added ivars */
		Class linkedCls = [FTNUServiceNames class];
		Class lookupCls = NSClassFromString(@"FTNUServiceNames");
		if (linkedCls == Nil || lookupCls != linkedCls) {
			printf("FAIL FTNUServiceNames class lookup (%p, %p)\n", (void *)linkedCls, (void *)lookupCls);
			dlclose(h);
			return 1;
		}
		if (!class_isMetaClass(object_getClass(linkedCls))) {
			printf("FAIL FTNUServiceNames metaclass check\n");
			++failures;
		}
		if ([linkedCls superclass] != [NSObject class]) {
			printf("FAIL FTNUServiceNames superclass is %s\n", class_getName([linkedCls superclass]));
			++failures;
		}
		if (class_getInstanceSize(linkedCls) != class_getInstanceSize([NSObject class])) {
			printf("FAIL FTNUServiceNames instance size %zu != NSObject %zu\n",
				class_getInstanceSize(linkedCls), class_getInstanceSize([NSObject class]));
			++failures;
		}

		/* Fixture C: MRC lifecycle and instance/class forwarding */
		SEL clsSel0 = NSSelectorFromString(@"ftnuProbeUnknownClass");
		SEL clsSel1 = NSSelectorFromString(@"ftnuProbeUnknownSelector:");
		SEL instSel0 = NSSelectorFromString(@"ftnuProbeUnknownInstance");
		SEL instSel1 = NSSelectorFromString(@"ftnuProbeUnknownSelector:");
		if ([linkedCls respondsToSelector:clsSel0] || [linkedCls respondsToSelector:clsSel1]) {
			printf("FAIL FTNUServiceNames class respondsToSelector unexpectedly YES\n");
			++failures;
		}
		if ([linkedCls methodSignatureForSelector:clsSel1] == nil) {
			printf("FAIL FTNUServiceNames +methodSignatureForSelector: returned nil\n");
			++failures;
		}
		id inst = [[linkedCls alloc] init];
		if (inst == nil) {
			printf("FAIL [[FTNUServiceNames alloc] init] returned nil\n");
			dlclose(h);
			return 1;
		}
		if ([inst respondsToSelector:instSel0] || [inst respondsToSelector:instSel1]) {
			printf("FAIL FTNUServiceNames instance respondsToSelector unexpectedly YES\n");
			++failures;
		}
		if ([inst methodSignatureForSelector:instSel1] == nil) {
			printf("FAIL FTNUServiceNames -methodSignatureForSelector: returned nil\n");
			++failures;
		}
		id c0 = [linkedCls performSelector:clsSel0];
		id c1 = [linkedCls performSelector:clsSel1 withObject:@"a"];
		id i0 = [inst performSelector:instSel0];
		id i1 = [inst performSelector:instSel1 withObject:@"b"];
		if (c0 != nil || c1 != nil || i0 != nil || i1 != nil) {
			printf("FAIL FTNUServiceNames forwarding returned non-nil (%p, %p, %p, %p)\n",
				(void *)c0, (void *)c1, (void *)i0, (void *)i1);
			++failures;
		}

		/* Fixture D: inherited NSObject behavior intact */
		if (![inst isKindOfClass:[NSObject class]] || [inst description] == nil) {
			printf("FAIL FTNUServiceNames inherited NSObject check\n");
			++failures;
		}

		[inst release];
		if (dlclose(h) != 0) {
			const char *err = dlerror();
			printf("FAIL dlclose FaceTimeNameUtility: %s\n", err ? err : "(unknown)");
			++failures;
		}
		if (failures != 0) {
			printf("FAIL FaceTimeNameUtility: %d failure(s)\n", failures);
			return 1;
		}
		printf("PASS FaceTimeNameUtility: 4 exports + forwarding stub ok\n");
		return 0;
	}
}
