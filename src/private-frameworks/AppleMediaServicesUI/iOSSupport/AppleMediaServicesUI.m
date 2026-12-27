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

/* The last argument is an initializer that does not call another one of the subclass, as init of UIKit does. */
#define APPLEMEDIASERVICESUI_CLASS(Cls, Super, ...) \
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
	- (void)forwardInvocation:(NSInvocation *)inv { \
		forward(self, inv); \
		if (DarlingStubIsInitializer(inv.selector)) { id made = [super __VA_ARGS__]; [inv setReturnValue:&made]; } \
	} \
	@end

APPLEMEDIASERVICESUI_CLASS(AMSUIAlertDialogTask, NSObject, init)
APPLEMEDIASERVICESUI_CLASS(AMSUIAuthenticateTask, NSObject, init)
APPLEMEDIASERVICESUI_CLASS(AMSUIEngagementTask, NSObject, init)
APPLEMEDIASERVICESUI_CLASS(AMSUIMessageRequest, NSObject, init)
APPLEMEDIASERVICESUI_CLASS(AMSUIOnboardingFeature, NSObject, init)
APPLEMEDIASERVICESUI_CLASS(AMSUIDynamicViewController, UIViewController, initWithNibName:nil bundle:nil)
APPLEMEDIASERVICESUI_CLASS(AMSUIEngagementTaskViewController, UIViewController, initWithNibName:nil bundle:nil)
APPLEMEDIASERVICESUI_CLASS(AMSUIOnboardingViewController, UIViewController, initWithNibName:nil bundle:nil)
