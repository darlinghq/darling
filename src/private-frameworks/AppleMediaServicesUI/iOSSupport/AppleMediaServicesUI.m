/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* The classes that Mac Catalyst applications import. GUESS: the superclasses; PROVENANCE.md says why. */
#import <UIKit/UIKit.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

static void forward(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define APPLEMEDIASERVICESUI_CLASS(Cls, Super) \
	__attribute__((visibility("default"))) @interface Cls : Super @end \
	@implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { forward(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { forward(self, inv); } \
	@end

APPLEMEDIASERVICESUI_CLASS(AMSUIAlertDialogTask, NSObject)
APPLEMEDIASERVICESUI_CLASS(AMSUIAuthenticateTask, NSObject)
APPLEMEDIASERVICESUI_CLASS(AMSUIEngagementTask, NSObject)
APPLEMEDIASERVICESUI_CLASS(AMSUIMessageRequest, NSObject)
APPLEMEDIASERVICESUI_CLASS(AMSUIOnboardingFeature, NSObject)
APPLEMEDIASERVICESUI_CLASS(AMSUIDynamicViewController, UIViewController)
APPLEMEDIASERVICESUI_CLASS(AMSUIEngagementTaskViewController, UIViewController)
APPLEMEDIASERVICESUI_CLASS(AMSUIOnboardingViewController, UIViewController)
