// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Libraries that export nothing: each one has to load from its install path.

#include <dlfcn.h>
#include <stdio.h>

#define FW(name) "/System/Library/Frameworks/" #name ".framework/Versions/A/" #name
#define MAC(name) "/System/Library/PrivateFrameworks/" #name ".framework/Versions/A/" #name
#define CATALYST(name) "/System/iOSSupport" MAC(name)

static const char* const paths[] = {
	CATALYST(ManagedConfiguration),
	CATALYST(NewsKit),
	CATALYST(NewsUserEvents),
	CATALYST(SilexVideo),
	CATALYST(SilexWeb),
	CATALYST(SocialLayer),
	CATALYST(Weather),
	MAC(AppStoreDaemon),
	FW(SoundAnalysis),
	MAC(ASEProcessing),
	MAC(AppContainer),
	MAC(GenerativeFunctionsFoundation),
	MAC(NewsDaemon),
	MAC(ProactiveEventTracker),
	MAC(ShareKit),
	MAC(TVAppServices),
	MAC(TokenGeneration),
	MAC(TokenGenerationCore),
};

int main(void)
{
	int failed = 0;
	for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++) {
		if (dlopen(paths[i], RTLD_NOW) != NULL) {
			printf("PASS %s\n", paths[i]);
		} else {
			printf("FAIL %s: %s\n", paths[i], dlerror());
			failed = 1;
		}
	}
	return failed;
}
