// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// UIKit: private _UIVisualEffectBackdropView renderMode and captureGroup properties.
// Not yet directly measured on macOS 26; verifies NSInteger/id storage and defaults.
#import <UIKit/UIKit.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

@interface UIView (PrivateBackdropProperties)
@property (nonatomic) NSInteger renderMode;
@property (nonatomic, strong, nullable) id captureGroup;
@end

static int failures;

static void expect(BOOL ok, const char *what)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	if (!ok)
		failures++;
}

int main(void)
{
	@autoreleasepool {
		(void)[UIView class];
		Class cls = NSClassFromString(@"_UIVisualEffectBackdropView");
		expect(cls != Nil && [cls isSubclassOfClass:[UIView class]],
			"_UIVisualEffectBackdropView class exists and subclasses UIView");
		if (cls == Nil) {
			puts("FAIL");
			return 1;
		}
		SEL getter = @selector(renderMode);
		SEL setter = @selector(setRenderMode:);
		SEL cgGetter = @selector(captureGroup);
		SEL cgSetter = @selector(setCaptureGroup:);
		expect([cls instancesRespondToSelector:getter], "_UIVisualEffectBackdropView responds to renderMode");
		expect([cls instancesRespondToSelector:setter], "_UIVisualEffectBackdropView responds to setRenderMode:");
		expect([cls instancesRespondToSelector:cgGetter], "_UIVisualEffectBackdropView responds to captureGroup");
		expect([cls instancesRespondToSelector:cgSetter], "_UIVisualEffectBackdropView responds to setCaptureGroup:");
		if (![cls instancesRespondToSelector:getter] || ![cls instancesRespondToSelector:setter]
			|| ![cls instancesRespondToSelector:cgGetter] || ![cls instancesRespondToSelector:cgSetter]) {
			puts("FAIL");
			return 1;
		}

		UIView *v1 = [[cls alloc] initWithFrame:CGRectZero];
		UIView *v2 = [[cls alloc] initWithFrame:CGRectZero];
		expect(v1 != nil && v2 != nil, "alloc/initWithFrame: succeeds");
		expect([v1 renderMode] == 0, "renderMode defaults to 0");
		[v1 setRenderMode:1];
		expect([v1 renderMode] == 1, "renderMode stores 1");
		[v1 setRenderMode:2];
		expect([v1 renderMode] == 2 && [v2 renderMode] == 0, "renderMode is stored per instance");
		[v1 setRenderMode:0];
		expect([v1 renderMode] == 0, "renderMode resets to 0");

		expect([v1 captureGroup] == nil, "captureGroup defaults to nil");
		__weak id weakGroup = nil;
		@autoreleasepool {
			NSObject *group = [[NSObject alloc] init];
			weakGroup = group;
			[v1 setCaptureGroup:group];
		}
		expect(weakGroup != nil, "captureGroup retains assigned object");
		@autoreleasepool {
			expect([v1 captureGroup] == weakGroup && [v2 captureGroup] == nil, "captureGroup stores per instance");
		}
		[v1 setCaptureGroup:nil];
		expect([v1 captureGroup] == nil && weakGroup == nil, "captureGroup clears to nil and releases object");
		expect(![v1 isUserInteractionEnabled], "userInteractionEnabled remains NO");

		Method gm = class_getInstanceMethod(cls, getter);
		Method sm = class_getInstanceMethod(cls, setter);
		Method cgm = class_getInstanceMethod(cls, cgGetter);
		Method csm = class_getInstanceMethod(cls, cgSetter);
		expect(gm != NULL && sm != NULL && cgm != NULL && csm != NULL, "instance methods found");
		if (gm != NULL && sm != NULL && cgm != NULL && csm != NULL) {
			char retType[16] = {0}, setRetType[16] = {0}, argType[16] = {0};
			method_getReturnType(gm, retType, sizeof(retType));
			method_getReturnType(sm, setRetType, sizeof(setRetType));
			method_getArgumentType(sm, 2, argType, sizeof(argType));
			expect(strcmp(retType, @encode(NSInteger)) == 0 && method_getNumberOfArguments(gm) == 2,
				"renderMode encodes as NSInteger with 0 explicit args");
			expect(strcmp(setRetType, @encode(void)) == 0 && strcmp(argType, @encode(NSInteger)) == 0
				&& method_getNumberOfArguments(sm) == 3,
				"setRenderMode: returns void and takes 1 NSInteger arg");

			char cgRetType[16] = {0}, cgSetRetType[16] = {0}, cgArgType[16] = {0};
			method_getReturnType(cgm, cgRetType, sizeof(cgRetType));
			method_getReturnType(csm, cgSetRetType, sizeof(cgSetRetType));
			method_getArgumentType(csm, 2, cgArgType, sizeof(cgArgType));
			expect(strcmp(cgRetType, @encode(id)) == 0 && method_getNumberOfArguments(cgm) == 2,
				"captureGroup encodes as id with 0 explicit args");
			expect(strcmp(cgSetRetType, @encode(void)) == 0 && strcmp(cgArgType, @encode(id)) == 0
				&& method_getNumberOfArguments(csm) == 3,
				"setCaptureGroup: returns void and takes 1 id arg");
#ifdef DARLING
			Method methods[4] = {gm, sm, cgm, csm};
			const char *names[4] = {"renderMode", "setRenderMode:", "captureGroup", "setCaptureGroup:"};
			for (int i = 0; i < 4; i++) {
				Dl_info info = {0};
				IMP imp = method_getImplementation(methods[i]);
				expect(imp != NULL && dladdr((const void *)imp, &info) != 0
					&& info.dli_fname != NULL && strstr(info.dli_fname, "UIKitCore.framework/") != NULL,
					names[i]);
			}
#endif
		}
	}
	puts(failures ? "FAIL" : "PASS");
	return failures != 0;
}
