/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef ACCOUNTSUI_H
#define ACCOUNTSUI_H

#import <AppKit/AppKit.h>

#ifndef ACCOUNTSUI_EXPORT
#define ACCOUNTSUI_EXPORT __attribute__((visibility("default")))
#endif

extern ACCOUNTSUI_EXPORT NSString * const ACUIUID;

/* GUESS: values unknown; names and types are the ones Xcode generates. */
extern ACCOUNTSUI_EXPORT const double AccountsUIVersionNumber;
extern ACCOUNTSUI_EXPORT const unsigned char AccountsUIVersionString[];

/* GUESS: presence-only stubs (signatures and behaviors unknown). */
ACCOUNTSUI_EXPORT void *ACUIAllowAccountModification(void), *ACUICreateAccountInPreferencePane(void),
	*ACUIDefaultUIDataclassIdentifiers(void), *ACUIIsNetworkAvailable(void), *ACUIIsRunningInternetAccountsPref(void),
	*ACUILog(void), *ACUIOpenPreferencePaneWithArgs(void), *ACUIRevealAccountInPreferencePane(void),
	*ACUIRevealAccountInPreferencePaneAndPromptToEnable(void);

#define ACUI_CLASS(Cls, Super) ACCOUNTSUI_EXPORT @interface Cls : Super @end
ACUI_CLASS(ACUIAccountDataclass, NSObject) ACUI_CLASS(ACUIAccountDataclassCellView, NSTableCellView)
ACUI_CLASS(ACUIAccountNotifier, NSObject) ACUI_CLASS(ACUIAccountRowItem, NSObject)
ACUI_CLASS(ACUIAccountTypeRowRadio, NSTableCellView) ACUI_CLASS(ACUIAccountTypesCellView, NSTableCellView)
ACUI_CLASS(ACUIAccountTypesViewController, NSViewController)
ACUI_CLASS(ACUIAccountsTableViewController, NSViewController) ACUI_CLASS(ACUICertificatePanelManager, NSObject)
ACUI_CLASS(ACUIInvisibleButton, NSButton) ACUI_CLASS(ACUIPluginManager, NSObject)
ACUI_CLASS(ACUISetupManagerViewController, NSViewController) ACUI_CLASS(ACUITableCellView, NSTableCellView)
ACUI_CLASS(ACUIUtilities, NSObject) ACUI_CLASS(ACUIViewController, NSViewController)
ACUI_CLASS(ACUIAccountDetailsViewController, ACUIViewController)
ACUI_CLASS(ACUIAccountInfoViewController, ACUIViewController)
ACUI_CLASS(ACUIAccountSetupViewController, ACUIViewController)
ACUI_CLASS(ACUICredentialPromptViewController, ACUIViewController)
ACUI_CLASS(ACUIWebAuthViewController, ACUIViewController) ACUI_CLASS(ACUIWebLoginViewController, ACUIViewController)

@interface ACUISetupManagerViewController (Darling)
- (BOOL)cancelWillQuit;
- (void)setCancelWillQuit:(BOOL)cancelWillQuit;
- (NSArray *)dataclassFilter;
- (void)setDataclassFilter:(NSArray *)dataclassFilter;
@end

#endif
