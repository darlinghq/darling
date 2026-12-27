/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <LocalAuthenticationUI/LocalAuthenticationUI.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "LocalAuthenticationUI.m must be compiled with MRC (-fno-objc-arc)"
#endif

LAUI_EXPORT NSString * const LAUIAuthenticationSheetAccountBlocked = @"com.apple.LocalAuthentication.LAUIAuthenticationSheetAccountBlocked";
LAUI_EXPORT NSString * const LAUIAuthenticationSheetBackoffTimeout = @"com.apple.LocalAuthentication.LAUIAuthenticationSheetBackoffTimeout";

/* GUESS: NIL / TAGGED_OR_NON_OBJC / presence-only placeholders; true kinds, types, and values unknown. */
LAUI_EXPORT const void * const LAAuthenticatorAnyAdmin = NULL;
LAUI_EXPORT const void * const LAAuthenticatorAnyAdminOrCurrentUser = NULL;
LAUI_EXPORT const void * const LAAuthenticatorAnyOwner = NULL;
LAUI_EXPORT const void * const LAAuthenticatorAnyUser = NULL;
LAUI_EXPORT const void * const LAAuthenticatorCurrentAdmin = NULL;
LAUI_EXPORT const void * const LAAuthenticatorCurrentUser = NULL;
LAUI_EXPORT const void * const LAAuthenticatorNone = NULL;
LAUI_EXPORT const void * const LAUIUseAlwaysOnPasswordField = NULL;
LAUI_EXPORT const void * const LAUIUserPasswordViewControllerHorizontalHuggingPriority = NULL;

/* GUESS: presence-only in Rung 4 probe; true kinds, signatures, and values unknown. */
LAUI_EXPORT void *_LAUIAuthenticationDialogInit(void) { return NULL; }
LAUI_EXPORT void *_LAUIAuthenticationIconForPath(void) { return NULL; }
LAUI_EXPORT void *_LAUIAuthenticationIconNamed(void) { return NULL; }
LAUI_EXPORT void *_LAUIAuthenticationIconShouldBeShownForPath(void) { return NULL; }

static inline void LocalAuthenticationUIForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define LAUI_FWD_CLASS(Cls) \
	LAUI_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { LocalAuthenticationUIForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { LocalAuthenticationUIForwardInvocation(self, inv); } \
	@end

LAUI_FWD_CLASS(LAUIAuthenticationSheetController)
LAUI_FWD_CLASS(LAUIAuthenticationView)
LAUI_FWD_CLASS(LAUIAuthenticationViewController)
LAUI_FWD_CLASS(LAUICheckmarkLayer)
LAUI_FWD_CLASS(LAUIPKGlyphWrapper)
LAUI_FWD_CLASS(LAUIUserPasswordViewController)

#undef LAUI_FWD_CLASS
