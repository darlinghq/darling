// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>

#if __has_feature(objc_arc)
#error "IMCore.m must be compiled with MRC (-fno-objc-arc)"
#endif

#define IMCORE_EXPORT __attribute__((visibility("default")))

// GUESS: the type and the texts. Nothing posts these notifications.
IMCORE_EXPORT NSString * const IMDaemonConnectionLostNotification = @"IMDaemonConnectionLostNotification";
IMCORE_EXPORT NSString * const IMDaemonDidConnectNotification = @"IMDaemonDidConnectNotification";
IMCORE_EXPORT NSString * const IMDaemonDidDisconnectNotification = @"IMDaemonDidDisconnectNotification";

// Stubs: the methods and superclasses of these classes are not known.
#define IMCORE_STUB_CLASS(name) \
	IMCORE_EXPORT \
	@interface name : NSObject \
	@end \
	@implementation name \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector \
	{ \
		return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)invocation \
	{ \
		DarlingStubForwardInvocation(self, invocation); \
	} \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector \
	{ \
		return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector); \
	} \
	- (void)forwardInvocation:(NSInvocation *)invocation \
	{ \
		DarlingStubForwardInvocation(self, invocation); \
		if (DarlingStubIsInitializer([invocation selector])) { \
			id made = [super init]; \
			[invocation setReturnValue: &made]; \
		} \
	} \
	@end

IMCORE_STUB_CLASS(IMAccount)
IMCORE_STUB_CLASS(IMAccountController)
IMCORE_STUB_CLASS(IMChatRegistry)
IMCORE_STUB_CLASS(IMDaemonController)
IMCORE_STUB_CLASS(IMHandle)
IMCORE_STUB_CLASS(IMServiceImpl)
