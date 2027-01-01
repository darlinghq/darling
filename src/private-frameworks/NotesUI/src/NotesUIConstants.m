/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <NotesUI/NotesUIConstants.h>

NSString *const ICAccessibilityElementToFocusForLayoutChangeKey = @"ICAccessibilityElementToFocusForLayoutChangeKey";
NSString *const ICCloudSyncingObjectDidUpdateShareNotification = @"ICCloudSyncingObjectDidUpdateShareNotification";
NSString *const ICHelpTopicMigration = @"ICHelpTopicMigration";
NSString *const ICHelpTopicSettings = @"ICHelpTopicSettings";
NSString *const ICMAppearanceAlwaysShowLightContentDefaultsKey = @"ICMAppearanceAlwaysShowLightContentDefaultsKey";
NSString *const ICMAppearanceAlwaysShowLightContentDidChangeNotification = @"ICMAppearanceAlwaysShowLightContentDidChangeNotification";
NSString *const ICMEffectiveAppearanceViewControllerKeyPath = @"view.effectiveAppearance";
NSString *const ICMEffectiveAppearanceWindowKeyPath = @"effectiveAppearance";
NSString *const ICMGlobalZoomDidChangeNotification = @"ICMGlobalZoomDidChangeNotification";
NSString *const ICMGlobalZoomDidNotifyNotification = @"ICMGlobalZoomDidNotifyNotification";
NSString *const ICMTouchIDLockoutDidChangeNotification = @"ICMTouchIDLockoutDidChangeNotification";
NSString *const ICMisTouchIDEnrolledDidChangeNotification = @"ICMisTouchIDEnrolledDidChangeNotification";
NSString *const ICNoteLockManagerDidToggleLockNotification = @"ICNoteLockManagerDidToggleLockNotification";
NSString *const ICNoteLockManagerWillToggleLockNotification = @"ICNoteLockManagerWillToggleLockNotification";
NSString *const ICSearchResultsDidUpdateNotification = @"ICSearchResultsDidUpdateNotification";
NSString *const ICSystemPaperTextAttachmentDidAppearNotification = @"ICSystemPaperTextAttachmentDidAppearNotification";
NSString *const ICTouchIDEnabledDidChangeNotification = @"ICTouchIDEnabledDidChangeNotification";
NSString *const ICVirtualSmartFolderItemIdentifierTypeCallNotes = @"ICVirtualSmartFolderItemIdentifierTypeCallNotes";
NSString *const ICVirtualSmartFolderItemIdentifierTypeMathNotes = @"ICVirtualSmartFolderItemIdentifierTypeMathNotes";
NSString *const ICVirtualSmartFolderItemIdentifierTypeRecentlyDeletedMathNotes = @"ICVirtualSmartFolderItemIdentifierTypeRecentlyDeletedMathNotes";
NSString *const ICVirtualSmartFolderItemIdentifierTypeSharedWithYou = @"ICVirtualSmartFolderItemIdentifierTypeSharedWithYou";
NSString *const ICVirtualSmartFolderItemIdentifierTypeSystemPaper = @"ICVirtualSmartFolderItemIdentifierTypeSystemPaper";
NSString *const NSPasteboardTypeWebURLsWithTitles = @"WebURLsWithTitlesPboardType";
NSString *const __ICAccessibilityStringForVariablesSentinel = @"__ICAccessibilityStringForVariablesSentinel";
NSString *const kICShowEditorDebugTooltips = @"kICShowEditorDebugTooltips";

const CGFloat ICMTouchBarPrincipalItemWidth = 0;
const CGFloat SingleNoteWindowTopMargin = 0;
const NSUInteger ICStyleBIUSCount = 4;
const NSUInteger ICStyleBIUSECount = 5;

BOOL ICAccessibilityNeedsAccessibilityElements(void)
{
	return NO;
}

NSColor *ICTintColorForICFilterType(NSInteger type)
{
	return [NSColor controlAccentColor];
}

NSString *__ICAccessibilityStringForVariables(NSString *first, ...)
{
	NSMutableArray *parts = [NSMutableArray array];
	va_list arguments;
	va_start(arguments, first);
	for (NSString *part = first; part != __ICAccessibilityStringForVariablesSentinel; part = va_arg(arguments, NSString *)) {
		if ([part length]) {
			[parts addObject:part];
		}
	}
	va_end(arguments);
	return [parts componentsJoinedByString:@", "];
}

#define LOG_NOT_IMPLEMENTED(name) \
	do { \
		static dispatch_once_t once; \
		dispatch_once(&once, ^{ \
			NSLog(@"NotesUI: %s is not implemented", #name); \
		}); \
	} while (0)

#define NOT_IMPLEMENTED(name) \
	void *name(void) \
	{ \
		LOG_NOT_IMPLEMENTED(name); \
		return NULL; \
	}

NOT_IMPLEMENTED(ICLocalizedStringForICFilterType)
NOT_IMPLEMENTED(ICMacDeviceKeyboardLanguage)
NOT_IMPLEMENTED(ICNotesContainerAccessibilityIdentifierForViewMode)
NOT_IMPLEMENTED(ICNotesContainerAccessibilityLabelForViewMode)
NOT_IMPLEMENTED(ICAccessibilityPostAnnouncementNotification)
NOT_IMPLEMENTED(ICAccessibilityPostHighPriorityAnnouncementNotification)
NOT_IMPLEMENTED(ICNotesListContainerAccessibilityLabel)

NSUInteger ICStyleBIUSAtIndex(NSUInteger index)
{
	return index;
}

NOT_IMPLEMENTED(ICSymbolImageNameForICFilterType)
NOT_IMPLEMENTED(NSStringForSymbolImageNameFromICStyleBIUS)
