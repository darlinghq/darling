/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <AccountsUI/AccountsUI.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "AccountsUI.m must be compiled with MRC (-fno-objc-arc)"
#endif

ACCOUNTSUI_EXPORT NSString * const ACUIUID = @"uid";

/* GUESS: values unknown. */
ACCOUNTSUI_EXPORT const double AccountsUIVersionNumber = 0;
ACCOUNTSUI_EXPORT const unsigned char AccountsUIVersionString[] = "";

/* GUESS: presence-only stubs. The result means nothing to a caller expecting a floating-point or struct return. */
ACCOUNTSUI_EXPORT void *ACUIAllowAccountModification(void) { return NULL; }
ACCOUNTSUI_EXPORT void *ACUICreateAccountInPreferencePane(void) { return NULL; }
ACCOUNTSUI_EXPORT void *ACUIDefaultUIDataclassIdentifiers(void) { return NULL; }
ACCOUNTSUI_EXPORT void *ACUIIsNetworkAvailable(void) { return NULL; }
ACCOUNTSUI_EXPORT void *ACUIIsRunningInternetAccountsPref(void) { return NULL; }
ACCOUNTSUI_EXPORT void *ACUILog(void) { return NULL; }
ACCOUNTSUI_EXPORT void *ACUIOpenPreferencePaneWithArgs(void) { return NULL; }
ACCOUNTSUI_EXPORT void *ACUIRevealAccountInPreferencePane(void) { return NULL; }
ACCOUNTSUI_EXPORT void *ACUIRevealAccountInPreferencePaneAndPromptToEnable(void) { return NULL; }

/* Stub logging must not change the errno the caller sees. */
static void acui_forward(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define ACUI_FWD_CLASS(Cls) \
	ACCOUNTSUI_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s \
	{ \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv \
	{ \
		acui_forward(self, inv); \
	} \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s \
	{ \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv \
	{ \
		acui_forward(self, inv); \
	} \
	@end

ACUI_FWD_CLASS(ACUIAccountDataclass) ACUI_FWD_CLASS(ACUIAccountDataclassCellView) ACUI_FWD_CLASS(ACUIAccountNotifier)
ACUI_FWD_CLASS(ACUIAccountRowItem) ACUI_FWD_CLASS(ACUIAccountTypeRowRadio) ACUI_FWD_CLASS(ACUIAccountTypesCellView)
ACUI_FWD_CLASS(ACUIAccountTypesViewController) ACUI_FWD_CLASS(ACUIAccountsTableViewController)
ACUI_FWD_CLASS(ACUICertificatePanelManager) ACUI_FWD_CLASS(ACUIInvisibleButton) ACUI_FWD_CLASS(ACUIPluginManager)
ACUI_FWD_CLASS(ACUISetupManagerViewController) ACUI_FWD_CLASS(ACUITableCellView) ACUI_FWD_CLASS(ACUIUtilities)
ACUI_FWD_CLASS(ACUIViewController) ACUI_FWD_CLASS(ACUIAccountDetailsViewController)
ACUI_FWD_CLASS(ACUIAccountInfoViewController) ACUI_FWD_CLASS(ACUIAccountSetupViewController)
ACUI_FWD_CLASS(ACUICredentialPromptViewController) ACUI_FWD_CLASS(ACUIWebAuthViewController)
ACUI_FWD_CLASS(ACUIWebLoginViewController)

static char kACUISetupCancelWillQuitKey;
static char kACUISetupDataclassFilterKey;

@implementation ACUISetupManagerViewController (Darling)
- (BOOL)cancelWillQuit
{
	return [objc_getAssociatedObject(self, &kACUISetupCancelWillQuitKey) boolValue];
}

- (void)setCancelWillQuit:(BOOL)cancelWillQuit
{
	objc_setAssociatedObject(self, &kACUISetupCancelWillQuitKey,
		[NSNumber numberWithBool:cancelWillQuit], OBJC_ASSOCIATION_RETAIN);
}

- (NSArray *)dataclassFilter
{
	return objc_getAssociatedObject(self, &kACUISetupDataclassFilterKey);
}

- (void)setDataclassFilter:(NSArray *)dataclassFilter
{
	NSArray *filtered = [dataclassFilter isKindOfClass:[NSArray class]] ? dataclassFilter : nil;
	objc_setAssociatedObject(self, &kACUISetupDataclassFilterKey,
		filtered, OBJC_ASSOCIATION_COPY);
}
@end
