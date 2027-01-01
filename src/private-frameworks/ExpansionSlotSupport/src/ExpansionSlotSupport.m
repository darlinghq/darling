// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#include <sys/sysctl.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Whether NAME is the model of this computer, such as MacPro7,1
EXPORT int MatchPlatformName(NSString *name)
{
	char model[128] = "";
	size_t size = sizeof(model);
	if (sysctlbyname("hw.model", model, &size, NULL, 0) != 0) return 0;
	return [name isKindOfClass:[NSString class]] && [name isEqualToString:[NSString stringWithUTF8String:model]];
}
