// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// UIKit: private UIVisualEffectView _groupName / _setGroupName: and _captureView / _setCaptureView:.
// Not yet directly measured on macOS 26; verifies copied NSString and weak id storage defaulting to nil.
#import <UIKit/UIKit.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

@interface UIVisualEffectView (PrivateBackdropCapture)
- (nullable NSString *)_groupName;
- (void)_setGroupName:(nullable NSString *)groupName;
- (nullable id)_captureView;
- (void)_setCaptureView:(nullable id)captureView;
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
		SEL getter = @selector(_groupName);
		SEL setter = @selector(_setGroupName:);
		SEL cvGetter = @selector(_captureView);
		SEL cvSetter = @selector(_setCaptureView:);
		expect([UIVisualEffectView instancesRespondToSelector:getter],
			"UIVisualEffectView responds to _groupName");
		expect([UIVisualEffectView instancesRespondToSelector:setter],
			"UIVisualEffectView responds to _setGroupName:");
		expect([UIVisualEffectView instancesRespondToSelector:cvGetter],
			"UIVisualEffectView responds to _captureView");
		expect([UIVisualEffectView instancesRespondToSelector:cvSetter],
			"UIVisualEffectView responds to _setCaptureView:");
		if (![UIVisualEffectView instancesRespondToSelector:getter]
			|| ![UIVisualEffectView instancesRespondToSelector:setter]
			|| ![UIVisualEffectView instancesRespondToSelector:cvGetter]
			|| ![UIVisualEffectView instancesRespondToSelector:cvSetter]) {
			puts("FAIL");
			return 1;
		}

		UIVisualEffectView *v1 = [[UIVisualEffectView alloc] initWithEffect:[UIBlurEffect effectWithStyle:UIBlurEffectStyleDark]];
		UIVisualEffectView *v2 = [[UIVisualEffectView alloc] initWithEffect:nil];
		expect(v1 != nil && v2 != nil, "initWithEffect: succeeds");
		expect([v1 _groupName] == nil && [v2 _groupName] == nil, "_groupName defaults to nil");

		NSMutableString *src = [NSMutableString stringWithString:@"group-a"];
		[v1 _setGroupName:src];
		[src appendString:@"-mutated"];
		expect([[v1 _groupName] isEqualToString:@"group-a"], "_setGroupName: copies mutable NSString");
		expect([v2 _groupName] == nil, "_groupName is stored per instance");

		[v1 _setGroupName:@"group-b"];
		expect([[v1 _groupName] isEqualToString:@"group-b"], "_setGroupName: updates value");
		[v1 _setGroupName:nil];
		expect([v1 _groupName] == nil, "_setGroupName:nil clears value");

		expect([v1 _captureView] == nil && [v2 _captureView] == nil, "_captureView defaults to nil");
		UIView *heldCapture = [[UIView alloc] initWithFrame:CGRectZero];
		[v1 _setCaptureView:heldCapture];
		expect([v1 _captureView] == heldCapture && [v2 _captureView] == nil,
			"_captureView stores per instance while alive");
		[v1 _setCaptureView:nil];
		expect([v1 _captureView] == nil, "_setCaptureView:nil clears value");

		@autoreleasepool {
			UIView *ephemeral = [[UIView alloc] initWithFrame:CGRectZero];
			[v1 _setCaptureView:ephemeral];
			expect([v1 _captureView] == ephemeral, "_captureView returns live ephemeral view");
		}
		expect([v1 _captureView] == nil, "_captureView does not retain (clears on dealloc)");

		Method gm = class_getInstanceMethod([UIVisualEffectView class], getter);
		Method sm = class_getInstanceMethod([UIVisualEffectView class], setter);
		Method cvm = class_getInstanceMethod([UIVisualEffectView class], cvGetter);
		Method cvsm = class_getInstanceMethod([UIVisualEffectView class], cvSetter);
		expect(gm != NULL && sm != NULL && cvm != NULL && cvsm != NULL, "instance methods found");
		if (gm != NULL && sm != NULL && cvm != NULL && cvsm != NULL) {
			Method getters[2] = {gm, cvm};
			Method setters[2] = {sm, cvsm};
			const char *gnames[2] = {"_groupName", "_captureView"};
			const char *snames[2] = {"_setGroupName:", "_setCaptureView:"};
			for (int i = 0; i < 2; i++) {
				char retType[16] = {0}, setRetType[16] = {0}, argType[16] = {0};
				method_getReturnType(getters[i], retType, sizeof(retType));
				method_getReturnType(setters[i], setRetType, sizeof(setRetType));
				method_getArgumentType(setters[i], 2, argType, sizeof(argType));
				expect(strcmp(retType, @encode(id)) == 0 && method_getNumberOfArguments(getters[i]) == 2,
					gnames[i]);
				expect(strcmp(setRetType, @encode(void)) == 0 && strcmp(argType, @encode(id)) == 0
					&& method_getNumberOfArguments(setters[i]) == 3,
					snames[i]);
#ifdef DARLING
				Dl_info ginfo = {0}, sinfo = {0};
				IMP gimp = method_getImplementation(getters[i]);
				IMP simp = method_getImplementation(setters[i]);
				expect(gimp != NULL && dladdr((const void *)gimp, &ginfo) != 0
					&& ginfo.dli_fname != NULL && strstr(ginfo.dli_fname, "UIKitCore.framework/") != NULL,
					gnames[i]);
				expect(simp != NULL && dladdr((const void *)simp, &sinfo) != 0
					&& sinfo.dli_fname != NULL && strstr(sinfo.dli_fname, "UIKitCore.framework/") != NULL,
					snames[i]);
#endif
			}
		}
	}
	puts(failures ? "FAIL" : "PASS");
	return failures != 0;
}
