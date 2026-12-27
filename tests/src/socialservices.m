/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Verifies the Darling minimal forwarding-stub contract for
   SocialServices.framework only (MRC): dlopen, SLGoogleAuthController
   class/metaclass/NSObject superclass (GUESS) and zero added ivars,
   respondsToSelector: == NO, alloc/init/release, 0-arg and 1-arg forwarded
   class and instance calls returning nil, and intact NSObject behavior. This
   does NOT verify real macOS runtime semantics. */

#import <SocialServices/SocialServices.h>
#import <dlfcn.h>
#import <objc/runtime.h>
#include <stdio.h>

int main(void)
{
	@autoreleasepool {
		int failures = 0;

		void *h = dlopen("/System/Library/PrivateFrameworks/SocialServices.framework/Versions/A/SocialServices", RTLD_NOW);
		if (h == NULL) {
			const char *err = dlerror();
			printf("FAIL dlopen SocialServices: %s\n", err ? err : "(unknown)");
			return 1;
		}

		/* Fixture B: ObjC class, metaclass, GUESS NSObject superclass, zero added ivars */
		Class linkedCls = [SLGoogleAuthController class];
		Class lookupCls = NSClassFromString(@"SLGoogleAuthController");
		if (linkedCls == Nil || lookupCls != linkedCls) {
			printf("FAIL SLGoogleAuthController class lookup (%p, %p)\n", (void *)linkedCls, (void *)lookupCls);
			dlclose(h);
			return 1;
		}
		if (!class_isMetaClass(object_getClass(linkedCls))) {
			printf("FAIL SLGoogleAuthController metaclass check\n");
			++failures;
		}
		if ([linkedCls superclass] != [NSObject class]) {
			printf("FAIL SLGoogleAuthController superclass is %s\n", class_getName([linkedCls superclass]));
			++failures;
		}
		if (class_getInstanceSize(linkedCls) != class_getInstanceSize([NSObject class])) {
			printf("FAIL SLGoogleAuthController instance size %zu != NSObject %zu\n",
				class_getInstanceSize(linkedCls), class_getInstanceSize([NSObject class]));
			++failures;
		}

		/* Fixture C: MRC lifecycle and instance/class forwarding */
		SEL clsSel0 = NSSelectorFromString(@"slgacProbeUnknownClass");
		SEL clsSel1 = NSSelectorFromString(@"slgacProbeUnknownSelector:");
		SEL instSel0 = NSSelectorFromString(@"slgacProbeUnknownInstance");
		SEL instSel1 = NSSelectorFromString(@"slgacProbeUnknownSelector:");
		if ([linkedCls respondsToSelector:clsSel0] || [linkedCls respondsToSelector:clsSel1]) {
			printf("FAIL SLGoogleAuthController class respondsToSelector unexpectedly YES\n");
			++failures;
		}
		if ([linkedCls methodSignatureForSelector:clsSel1] == nil) {
			printf("FAIL SLGoogleAuthController +methodSignatureForSelector: returned nil\n");
			++failures;
		}
		id inst = [[linkedCls alloc] init];
		if (inst == nil) {
			printf("FAIL [[SLGoogleAuthController alloc] init] returned nil\n");
			dlclose(h);
			return 1;
		}
		if ([inst respondsToSelector:instSel0] || [inst respondsToSelector:instSel1]) {
			printf("FAIL SLGoogleAuthController instance respondsToSelector unexpectedly YES\n");
			++failures;
		}
		if ([inst methodSignatureForSelector:instSel1] == nil) {
			printf("FAIL SLGoogleAuthController -methodSignatureForSelector: returned nil\n");
			++failures;
		}
		id c0 = [linkedCls performSelector:clsSel0];
		id c1 = [linkedCls performSelector:clsSel1 withObject:@"a"];
		id i0 = [inst performSelector:instSel0];
		id i1 = [inst performSelector:instSel1 withObject:@"b"];
		if (c0 != nil || c1 != nil || i0 != nil || i1 != nil) {
			printf("FAIL SLGoogleAuthController forwarding returned non-nil (%p, %p, %p, %p)\n",
				(void *)c0, (void *)c1, (void *)i0, (void *)i1);
			++failures;
		}

		/* Fixture D: inherited NSObject behavior intact */
		if (![inst isKindOfClass:[NSObject class]] || [inst description] == nil) {
			printf("FAIL SLGoogleAuthController inherited NSObject check\n");
			++failures;
		}

		[inst release];
		if (dlclose(h) != 0) {
			const char *err = dlerror();
			printf("FAIL dlclose SocialServices: %s\n", err ? err : "(unknown)");
			++failures;
		}
		if (failures != 0) {
			printf("FAIL SocialServices: %d failure(s)\n", failures);
			return 1;
		}
		printf("PASS SocialServices: 2 exports + forwarding stub ok\n");
		return 0;
	}
}
