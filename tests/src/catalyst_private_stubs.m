// CFLAGS: -framework Foundation -fno-objc-arc
// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The classes that Books, Podcasts and Weather link from private frameworks of /System/iOSSupport: each comes from the
// framework there, has the expected superclass and answers an unknown message.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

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
			} else if (strcmp(classes[i][2], "NSObject") == 0) {
				id object = [[class alloc] init];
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
