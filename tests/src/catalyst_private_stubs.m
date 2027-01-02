// CFLAGS: -framework Foundation -fno-objc-arc
// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The classes that Books, Podcasts and Weather link from private frameworks of /System/iOSSupport: each comes from the
// framework there, has the expected superclass and answers an unknown message.
// Podcasts has subclasses of two of them, so a subclass must get its object from an unknown initializer too.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static int calledBack;

static id initWithNib(id self, SEL selector, id name, id bundle)
{
	calledBack++;
	return self;
}

static id initWithFrame(id self, SEL selector, CGRect frame)
{
	calledBack++;
	return self;
}

int main(void)
{
	static const char *const classes[][3] = {
		{ "AppleMediaServicesUI", "AMSUIAlertDialogTask", "NSObject" },
		{ "AppleMediaServicesUI", "AMSUIAuthenticateTask", "NSObject" },
		{ "AppleMediaServicesUI", "AMSUIEngagementTask", "NSObject" },
		{ "AppleMediaServicesUI", "AMSUIMessageRequest", "NSObject" },
		{ "AppleMediaServicesUI", "AMSUIOnboardingFeature", "NSObject" },
		{ "AppleMediaServicesUI", "AMSUIDynamicViewController", "UIViewController" },
		{ "AppleMediaServicesUI", "AMSUIEngagementTaskViewController", "UIViewController" },
		{ "AppleMediaServicesUI", "AMSUIOnboardingViewController", "UIViewController" },
		{ "CoreSuggestionsUI", "SGSuggestionAction", "NSObject" },
		{ "CoreSuggestionsUI", "SGBannerView", "UIView" },
		{ "MediaPlaybackCore", "MPCAssistantCommand", "NSObject" },
		{ "MediaPlaybackCore", "MPCAssistantPlaybackQueue", "NSObject" },
		{ "MediaPlaybackCore", "MPCAssistantRemoteControlDestination", "NSObject" },
		{ "MediaPlaybackCore", "MPCPlayerPath", "NSObject" },
		{ "MediaPlaybackCore", "MPCPlayerRequest", "NSObject" },
		{ "MediaPlaybackCore", "MPCPlayerResponseItem", "NSObject" },
		{ "MediaPlaybackCore", "MPCAssistantMutableRemoteControlDestination", "MPCAssistantRemoteControlDestination" },
	};
	int failures = 0;
	@autoreleasepool {
		for (size_t i = 0; i < sizeof(classes) / sizeof(*classes); i++) {
			const char *framework = classes[i][0], *name = classes[i][1];
			char path[256], symbol[128];
			snprintf(path, sizeof(path), "/System/iOSSupport/System/Library/PrivateFrameworks/%s.framework/Versions/A/%s", framework, framework);
			snprintf(symbol, sizeof(symbol), "OBJC_CLASS_$_%s", name);
			void *library = dlopen(path, RTLD_NOW);
			Class class = library ? (Class)dlsym(library, symbol) : Nil;
			Dl_info info;
			if (!class) {
				printf("FAIL %s: %s\n", name, dlerror());
				failures++;
			} else if (!dladdr((const void *)class, &info) || !strstr(info.dli_fname, path)) {
				printf("FAIL %s: from another library\n", name);
				failures++;
			} else if (strcmp(class_getName(class_getSuperclass(class)), classes[i][2]) != 0) {
				printf("FAIL %s: superclass %s\n", name, class_getName(class_getSuperclass(class)));
				failures++;
			} else if (((id (*)(id, SEL))objc_msgSend)((id)class, sel_registerName("darlingUnknownMessage")) != nil) {
				printf("FAIL %s: unknown message\n", name);
				failures++;
			} else {
				char subclassName[128];
				snprintf(subclassName, sizeof(subclassName), "Darling%s", name);
				Class subclass = objc_allocateClassPair(class, subclassName, 0);
				class_addMethod(subclass, sel_registerName("initWithNibName:bundle:"), (IMP)initWithNib, "@@:@@");
				class_addMethod(subclass, sel_registerName("initWithFrame:"), (IMP)initWithFrame, "@@:{CGRect={CGPoint=dd}{CGSize=dd}}");
				objc_registerClassPair(subclass);
				struct objc_super super = { [subclass alloc], class };
				id object = ((id (*)(struct objc_super *, SEL, id))objc_msgSendSuper)(&super, sel_registerName("initWithDarling:"), nil);
				if (object == nil || object_getClass(object) != subclass || calledBack) {
					printf("FAIL %s: unknown initializer of a subclass\n", name);
					failures++;
				}
				if (((id (*)(id, SEL))objc_msgSend)(object, sel_registerName("darlingUnknownMessage")) != nil) {
					printf("FAIL %s: unknown message to an instance\n", name);
					failures++;
				}
				[object release];
			}
		}
	}
	puts(failures ? "FAIL" : "PASS");
	return failures != 0;
}
