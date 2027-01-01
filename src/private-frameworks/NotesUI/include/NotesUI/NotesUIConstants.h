/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef NOTESUICONSTANTS_H
#define NOTESUICONSTANTS_H

#import <AppKit/AppKit.h>

__attribute__((visibility("default"))) extern NSString *const ICAccessibilityElementToFocusForLayoutChangeKey;
__attribute__((visibility("default"))) extern NSString *const ICCloudSyncingObjectDidUpdateShareNotification;
__attribute__((visibility("default"))) extern NSString *const ICHelpTopicMigration;
__attribute__((visibility("default"))) extern NSString *const ICHelpTopicSettings;
__attribute__((visibility("default"))) extern NSString *const ICMAppearanceAlwaysShowLightContentDefaultsKey;
__attribute__((visibility("default"))) extern NSString *const ICMAppearanceAlwaysShowLightContentDidChangeNotification;
__attribute__((visibility("default"))) extern NSString *const ICMEffectiveAppearanceViewControllerKeyPath;
__attribute__((visibility("default"))) extern NSString *const ICMEffectiveAppearanceWindowKeyPath;
__attribute__((visibility("default"))) extern NSString *const ICMGlobalZoomDidChangeNotification;
__attribute__((visibility("default"))) extern NSString *const ICMGlobalZoomDidNotifyNotification;
__attribute__((visibility("default"))) extern NSString *const ICMTouchIDLockoutDidChangeNotification;
__attribute__((visibility("default"))) extern NSString *const ICMisTouchIDEnrolledDidChangeNotification;
__attribute__((visibility("default"))) extern NSString *const ICNoteLockManagerDidToggleLockNotification;
__attribute__((visibility("default"))) extern NSString *const ICNoteLockManagerWillToggleLockNotification;
__attribute__((visibility("default"))) extern NSString *const ICSearchResultsDidUpdateNotification;
__attribute__((visibility("default"))) extern NSString *const ICSystemPaperTextAttachmentDidAppearNotification;
__attribute__((visibility("default"))) extern NSString *const ICTouchIDEnabledDidChangeNotification;
__attribute__((visibility("default"))) extern NSString *const ICVirtualSmartFolderItemIdentifierTypeCallNotes;
__attribute__((visibility("default"))) extern NSString *const ICVirtualSmartFolderItemIdentifierTypeMathNotes;
__attribute__((visibility("default"))) extern NSString *const ICVirtualSmartFolderItemIdentifierTypeRecentlyDeletedMathNotes;
__attribute__((visibility("default"))) extern NSString *const ICVirtualSmartFolderItemIdentifierTypeSharedWithYou;
__attribute__((visibility("default"))) extern NSString *const ICVirtualSmartFolderItemIdentifierTypeSystemPaper;
__attribute__((visibility("default"))) extern NSString *const NSPasteboardTypeWebURLsWithTitles;
__attribute__((visibility("default"))) extern NSString *const __ICAccessibilityStringForVariablesSentinel;
__attribute__((visibility("default"))) extern NSString *const kICShowEditorDebugTooltips;

__attribute__((visibility("default"))) extern const CGFloat ICMTouchBarPrincipalItemWidth;
__attribute__((visibility("default"))) extern const CGFloat SingleNoteWindowTopMargin;
__attribute__((visibility("default"))) extern const NSUInteger ICStyleBIUSCount;
__attribute__((visibility("default"))) extern const NSUInteger ICStyleBIUSECount;

__attribute__((visibility("default"))) BOOL ICAccessibilityNeedsAccessibilityElements(void);
__attribute__((visibility("default"))) NSColor *ICTintColorForICFilterType(NSInteger type);
__attribute__((visibility("default"))) NSString *__ICAccessibilityStringForVariables(NSString *first, ...);
__attribute__((visibility("default"))) void *ICLocalizedStringForICFilterType(void);
__attribute__((visibility("default"))) void *ICMacDeviceKeyboardLanguage(void);
__attribute__((visibility("default"))) void *ICNotesContainerAccessibilityIdentifierForViewMode(void);
__attribute__((visibility("default"))) void *ICNotesContainerAccessibilityLabelForViewMode(void);
__attribute__((visibility("default"))) NSUInteger ICStyleBIUSAtIndex(NSUInteger index);
__attribute__((visibility("default"))) void *ICAccessibilityPostAnnouncementNotification(void);
__attribute__((visibility("default"))) void *ICAccessibilityPostHighPriorityAnnouncementNotification(void);
__attribute__((visibility("default"))) void *ICNotesListContainerAccessibilityLabel(void);
__attribute__((visibility("default"))) void *ICSymbolImageNameForICFilterType(void);
__attribute__((visibility("default"))) void *NSStringForSymbolImageNameFromICStyleBIUS(void);

#endif
