/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <SidecarUI/SidecarUI.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "SidecarUI.m must be compiled with MRC (-fno-objc-arc)"
#endif

SIDECARUI_EXPORT NSString *const SidecarDisplayMenuControllerMenuItemsChangedNotification =
	@"SidecarDisplayMenuControllerMenuItemsChangedNotification";

/* GUESS: true kind (function vs. data global), signatures, return types, and behavior are unknown. */
SIDECARUI_EXPORT void *SidecarLocalizedWirelessString(void)
{
	return NULL;
}

SIDECARUI_EXPORT void *SidecarRequestFromRepresentedObject(void)
{
	return NULL;
}

static inline void SidecarUIForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define SIDECARUI_FWD_CLASS(Cls) \
	SIDECARUI_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { SidecarUIForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { SidecarUIForwardInvocation(self, inv); } \
	@end

SIDECARUI_FWD_CLASS(SidecarAlertController)
SIDECARUI_FWD_CLASS(SidecarDisplayMenuController)
SIDECARUI_FWD_CLASS(SidecarMenuController)
SIDECARUI_FWD_CLASS(SidecarPopover)

#undef SIDECARUI_FWD_CLASS
