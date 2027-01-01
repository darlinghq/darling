// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

#import <Foundation/Foundation.h>

// GUESS: only the name is known, and that it is a C struct or an option set; the field is Darling's own.
typedef struct RCEndpointConfigEnvironment {
	NSInteger darlingValue;
} RCEndpointConfigEnvironment;

// Stubs: of these classes, declared here for Swift, only the names are known.
__attribute__((visibility("default")))
@interface RCConfigurationManager : NSObject
@end

__attribute__((visibility("default")))
@interface RCConfigurationSettings : NSObject
@end

__attribute__((visibility("default")))
@interface RCNetworkActivity : NSObject
@end
