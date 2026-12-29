// CFLAGS: -Isrc/private-frameworks/NotesUI/include -fno-objc-arc -Wall -Wextra -framework Foundation -F/System/Library/PrivateFrameworks -framework NotesUI -framework AppKit -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Foundation/Foundation.h>
#import <NotesUI/NotesUI.h>
#include <stdio.h>

static int failures;

static void expect(BOOL ok, const char *what)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

static void checkMethods(void)
{
	expect([[ICTextStyle defaultTextStyles] isEqual:[NSArray array]], "default text styles");
	expect([ICMentionNotificationController sharedController] != nil && [ICMentionNotificationController sharedController] == [ICMentionNotificationController sharedController], "mention notification controller");
	expect([ICCollaborationController sharedInstance] != nil && [ICCollaborationController sharedInstance] == [ICCollaborationController sharedInstance], "collaboration controller");
	expect([ICAttachmentPreviewGenerator sharedGenerator] != nil && [ICAttachmentPreviewGenerator sharedGenerator] == [ICAttachmentPreviewGenerator sharedGenerator], "preview generator");

	ICNoteSectionIdentifier *section = [[[ICNoteSectionIdentifier alloc] initWithNoteSectionType:3] autorelease];
	expect([[section valueForKey:@"noteSectionType"] integerValue] == 3, "section type is kept");
	id context = [[[NSObject alloc] init] autorelease];
	id indexer = [[[ICInvitationsCoreDataIndexer alloc] initWithModernManagedObjectContext:context sectionIdentifier:section] autorelease];
	expect([indexer valueForKey:@"modernManagedObjectContext"] == context && [indexer valueForKey:@"sectionIdentifier"] == section, "indexer arguments are kept");
	id controller = [[[ICManagedObjectContextChangeController alloc] initWithDelegate:section] autorelease];
	expect([controller valueForKey:@"delegate"] == section, "delegate is kept");

	NSFont *font = [NSFont systemFontOfSize:12];
	NSFontManager *fonts = [NSFontManager sharedFontManager];
	expect([fonts isKindOfClass:[ICMFontManager class]], "shared font manager class");
	expect([fonts convertFont:font toHaveTrait:NSBoldFontMask] != nil, "font trait");
	expect([font ic_fontWithSingleLineA] == font, "single line a");
	[NSImage ic_cacheSystemImages];

	ICCollapsibleActivityView *view = [[[NSClassFromString(@"ICCollapsibleActivityView") alloc] initWithFrame:NSMakeRect(0, 0, 10, 10)] autorelease];
	expect([view isKindOfClass:[NSView class]] && !view.collapsed && !view.hidden, "collapsible view starts shown");
	view.collapsed = YES;
	expect(view.collapsed && view.hidden, "collapsed view is hidden");
	view.collapsed = NO;
	expect(!view.collapsed && !view.hidden, "expanded view is shown");
}

int main(void)
{
	@autoreleasepool {
		// Before anything makes the shared manager.
		[NSFontManager setFontManagerFactory:[ICMFontManager class]];
		expect([ICAccessibilityElementToFocusForLayoutChangeKey isEqualToString:@"ICAccessibilityElementToFocusForLayoutChangeKey"], "ICAccessibilityElementToFocusForLayoutChangeKey");
		expect(ICAccessibilityPostAnnouncementNotification() == NULL, "ICAccessibilityPostAnnouncementNotification");
		expect(ICAccessibilityPostHighPriorityAnnouncementNotification() == NULL, "ICAccessibilityPostHighPriorityAnnouncementNotification");
		expect([ICCloudSyncingObjectDidUpdateShareNotification isEqualToString:@"ICCloudSyncingObjectDidUpdateShareNotification"], "ICCloudSyncingObjectDidUpdateShareNotification");
		expect([ICHelpTopicMigration isEqualToString:@"ICHelpTopicMigration"], "ICHelpTopicMigration");
		expect([ICHelpTopicSettings isEqualToString:@"ICHelpTopicSettings"], "ICHelpTopicSettings");
		expect([ICMAppearanceAlwaysShowLightContentDefaultsKey isEqualToString:@"ICMAppearanceAlwaysShowLightContentDefaultsKey"], "ICMAppearanceAlwaysShowLightContentDefaultsKey");
		expect([ICMAppearanceAlwaysShowLightContentDidChangeNotification isEqualToString:@"ICMAppearanceAlwaysShowLightContentDidChangeNotification"], "ICMAppearanceAlwaysShowLightContentDidChangeNotification");
		expect([ICMEffectiveAppearanceViewControllerKeyPath isEqualToString:@"view.effectiveAppearance"], "ICMEffectiveAppearanceViewControllerKeyPath");
		expect([ICMEffectiveAppearanceWindowKeyPath isEqualToString:@"effectiveAppearance"], "ICMEffectiveAppearanceWindowKeyPath");
		expect([ICMGlobalZoomDidChangeNotification isEqualToString:@"ICMGlobalZoomDidChangeNotification"], "ICMGlobalZoomDidChangeNotification");
		expect([ICMGlobalZoomDidNotifyNotification isEqualToString:@"ICMGlobalZoomDidNotifyNotification"], "ICMGlobalZoomDidNotifyNotification");
		expect([ICMTouchIDLockoutDidChangeNotification isEqualToString:@"ICMTouchIDLockoutDidChangeNotification"], "ICMTouchIDLockoutDidChangeNotification");
		expect([ICMisTouchIDEnrolledDidChangeNotification isEqualToString:@"ICMisTouchIDEnrolledDidChangeNotification"], "ICMisTouchIDEnrolledDidChangeNotification");
		expect([ICNoteLockManagerDidToggleLockNotification isEqualToString:@"ICNoteLockManagerDidToggleLockNotification"], "ICNoteLockManagerDidToggleLockNotification");
		expect([ICNoteLockManagerWillToggleLockNotification isEqualToString:@"ICNoteLockManagerWillToggleLockNotification"], "ICNoteLockManagerWillToggleLockNotification");
		expect(ICNotesListContainerAccessibilityLabel() == NULL, "ICNotesListContainerAccessibilityLabel");
		expect([ICSearchResultsDidUpdateNotification isEqualToString:@"ICSearchResultsDidUpdateNotification"], "ICSearchResultsDidUpdateNotification");
		expect([ICSystemPaperTextAttachmentDidAppearNotification isEqualToString:@"ICSystemPaperTextAttachmentDidAppearNotification"], "ICSystemPaperTextAttachmentDidAppearNotification");
		expect([ICTouchIDEnabledDidChangeNotification isEqualToString:@"ICTouchIDEnabledDidChangeNotification"], "ICTouchIDEnabledDidChangeNotification");
		expect([ICVirtualSmartFolderItemIdentifierTypeCallNotes isEqualToString:@"ICVirtualSmartFolderItemIdentifierTypeCallNotes"], "ICVirtualSmartFolderItemIdentifierTypeCallNotes");
		expect([ICVirtualSmartFolderItemIdentifierTypeMathNotes isEqualToString:@"ICVirtualSmartFolderItemIdentifierTypeMathNotes"], "ICVirtualSmartFolderItemIdentifierTypeMathNotes");
		expect([ICVirtualSmartFolderItemIdentifierTypeRecentlyDeletedMathNotes isEqualToString:@"ICVirtualSmartFolderItemIdentifierTypeRecentlyDeletedMathNotes"], "ICVirtualSmartFolderItemIdentifierTypeRecentlyDeletedMathNotes");
		expect([ICVirtualSmartFolderItemIdentifierTypeSharedWithYou isEqualToString:@"ICVirtualSmartFolderItemIdentifierTypeSharedWithYou"], "ICVirtualSmartFolderItemIdentifierTypeSharedWithYou");
		expect([ICVirtualSmartFolderItemIdentifierTypeSystemPaper isEqualToString:@"ICVirtualSmartFolderItemIdentifierTypeSystemPaper"], "ICVirtualSmartFolderItemIdentifierTypeSystemPaper");
		expect([NSPasteboardTypeWebURLsWithTitles isEqualToString:@"WebURLsWithTitlesPboardType"], "NSPasteboardTypeWebURLsWithTitles");
		expect([__ICAccessibilityStringForVariablesSentinel isEqualToString:@"__ICAccessibilityStringForVariablesSentinel"], "__ICAccessibilityStringForVariablesSentinel");
		expect([kICShowEditorDebugTooltips isEqualToString:@"kICShowEditorDebugTooltips"], "kICShowEditorDebugTooltips");
		expect(ICMTouchBarPrincipalItemWidth == 0, "ICMTouchBarPrincipalItemWidth");
		expect(SingleNoteWindowTopMargin == 0, "SingleNoteWindowTopMargin");
		expect(ICStyleBIUSCount == 4, "ICStyleBIUSCount");
		expect(ICStyleBIUSECount == 5, "ICStyleBIUSECount");
		expect(ICLocalizedStringForICFilterType() == NULL, "ICLocalizedStringForICFilterType");
		expect(ICMacDeviceKeyboardLanguage() == NULL, "ICMacDeviceKeyboardLanguage");
		expect(ICNotesContainerAccessibilityIdentifierForViewMode() == NULL, "ICNotesContainerAccessibilityIdentifierForViewMode");
		expect(ICNotesContainerAccessibilityLabelForViewMode() == NULL, "ICNotesContainerAccessibilityLabelForViewMode");
		expect(ICStyleBIUSAtIndex(3) == 3, "ICStyleBIUSAtIndex");
		expect(ICSymbolImageNameForICFilterType() == NULL, "ICSymbolImageNameForICFilterType");
		expect(NSStringForSymbolImageNameFromICStyleBIUS() == NULL, "NSStringForSymbolImageNameFromICStyleBIUS");
		expect([ICAccessibility superclass] == [NSObject class], "ICAccessibility superclass");
		expect([ICActivityStreamSelection superclass] == [NSObject class], "ICActivityStreamSelection superclass");
		expect([ICAddAttachmentsManager superclass] == [NSObject class], "ICAddAttachmentsManager superclass");
		expect([ICAddAttachmentsManagerAttachmentInfo superclass] == [NSObject class], "ICAddAttachmentsManagerAttachmentInfo superclass");
		expect([ICAppGroupDefaultsController superclass] == [NSObject class], "ICAppGroupDefaultsController superclass");
		expect([ICAttachmentBrickView superclass] == [NSView class], "ICAttachmentBrickView superclass");
		expect([ICAttachmentInsertionController superclass] == [NSObject class], "ICAttachmentInsertionController superclass");
		expect([ICAttachmentPreviewGenerator superclass] == [NSObject class], "ICAttachmentPreviewGenerator superclass");
		expect([ICAudioController superclass] == [NSObject class], "ICAudioController superclass");
		expect([ICAudioRecordingManager superclass] == [NSObject class], "ICAudioRecordingManager superclass");
		expect([ICAuthentication superclass] == [NSObject class], "ICAuthentication superclass");
		expect([ICAuthenticationAlert superclass] == [NSAlert class], "ICAuthenticationAlert superclass");
		expect([ICAuthenticationPrompt superclass] == [NSObject class], "ICAuthenticationPrompt superclass");
		expect([ICCalculateGraphExpressionAttachmentView superclass] == [NSView class], "ICCalculateGraphExpressionAttachmentView superclass");
		expect([ICCalculateGraphExpressionTextAttachment superclass] == [NSTextAttachment class], "ICCalculateGraphExpressionTextAttachment superclass");
		expect([ICCalculatePreviewBehaviorMenu superclass] == [NSMenu class], "ICCalculatePreviewBehaviorMenu superclass");
		expect([ICCollaborationController superclass] == [NSObject class], "ICCollaborationController superclass");
		expect([ICCollaboratorAvatarsView superclass] == [NSView class], "ICCollaboratorAvatarsView superclass");
		expect([ICCopyModernNotesToLegacyAccountOperation superclass] == [NSOperation class], "ICCopyModernNotesToLegacyAccountOperation superclass");
		expect([ICCreateNoteAction superclass] == [NSObject class], "ICCreateNoteAction superclass");
		expect([ICDocCamPDFGenerator superclass] == [NSObject class], "ICDocCamPDFGenerator superclass");
		expect([ICExpansionState superclass] == [NSObject class], "ICExpansionState superclass");
		expect([ICFolderCoreDataIndexer superclass] == NSClassFromString(@"ICCoreDataIndexer"), "ICFolderCoreDataIndexer superclass");
		expect([ICFolderListSectionIdentifier superclass] == [NSObject class], "ICFolderListSectionIdentifier superclass");
		expect([ICGalleryAttachmentUtilities superclass] == [NSObject class], "ICGalleryAttachmentUtilities superclass");
		expect([ICHelp superclass] == [NSObject class], "ICHelp superclass");
		expect([ICInlineAttachmentView superclass] == [NSView class], "ICInlineAttachmentView superclass");
		expect([ICInvitationsCoreDataIndexer superclass] == NSClassFromString(@"ICCoreDataIndexer"), "ICInvitationsCoreDataIndexer superclass");
		expect([ICLabel superclass] == [NSTextField class], "ICLabel superclass");
		expect([ICLegacyNoteUtilities superclass] == [NSObject class], "ICLegacyNoteUtilities superclass");
		expect([ICLocalizationUtilities superclass] == [NSObject class], "ICLocalizationUtilities superclass");
		expect([ICLockedNotesModeMigrator superclass] == [NSObject class], "ICLockedNotesModeMigrator superclass");
		expect([ICLongRunningTaskController superclass] == [NSObject class], "ICLongRunningTaskController superclass");
		expect([ICMAlertSheetTouchBarController superclass] == [NSObject class], "ICMAlertSheetTouchBarController superclass");
		expect([ICMDatePickerDebugWindowController superclass] == [NSWindowController class], "ICMDatePickerDebugWindowController superclass");
		expect([ICMFontManager superclass] == [NSFontManager class], "ICMFontManager superclass");
		expect([ICMProgressWindowController superclass] == [NSWindowController class], "ICMProgressWindowController superclass");
		expect([ICMWindow superclass] == [NSWindow class], "ICMWindow superclass");
		expect([ICMZoomController superclass] == [NSObject class], "ICMZoomController superclass");
		expect([ICManagedObjectContextChangeController superclass] == [NSObject class], "ICManagedObjectContextChangeController superclass");
		expect([ICMarkdownRepresentation superclass] == [NSObject class], "ICMarkdownRepresentation superclass");
		expect([ICMediaTime superclass] == [NSObject class], "ICMediaTime superclass");
		expect([ICMediaTimeFormatter superclass] == [NSFormatter class], "ICMediaTimeFormatter superclass");
		expect([ICMentionNotificationController superclass] == [NSObject class], "ICMentionNotificationController superclass");
		expect([ICMoveAlertUtilities superclass] == [NSObject class], "ICMoveAlertUtilities superclass");
		expect([ICMoveDecision superclass] == [NSObject class], "ICMoveDecision superclass");
		expect([ICNoteLockManager superclass] == [NSObject class], "ICNoteLockManager superclass");
		expect([ICNoteSectionIdentifier superclass] == [NSObject class], "ICNoteSectionIdentifier superclass");
		expect([ICNoteTimelineController superclass] == [NSObject class], "ICNoteTimelineController superclass");
		expect([ICNoteTimelineSectionIdentifier superclass] == [NSObject class], "ICNoteTimelineSectionIdentifier superclass");
		expect([ICNotesImporterClient superclass] == [NSObject class], "ICNotesImporterClient superclass");
		expect([ICPaperSearchIndexer superclass] == [NSObject class], "ICPaperSearchIndexer superclass");
		expect([ICPaperSearchIndexerBackgroundTask superclass] == [NSObject class], "ICPaperSearchIndexerBackgroundTask superclass");
		expect([ICPasswordUtilities superclass] == [NSObject class], "ICPasswordUtilities superclass");
		expect([ICRecentNotesCoreDataIndexer superclass] == NSClassFromString(@"ICCoreDataIndexer"), "ICRecentNotesCoreDataIndexer superclass");
		expect([ICSearchResult superclass] == [NSObject class], "ICSearchResult superclass");
		expect([ICSearchResultConfiguration superclass] == [NSObject class], "ICSearchResultConfiguration superclass");
		expect([ICSearchResultRegexMatchFinder superclass] == [NSObject class], "ICSearchResultRegexMatchFinder superclass");
		expect([ICSearchUserInput superclass] == [NSObject class], "ICSearchUserInput superclass");
		expect([ICSectionedSearchResults superclass] == [NSObject class], "ICSectionedSearchResults superclass");
		expect([ICSystemPaperTextAttachment superclass] == [NSTextAttachment class], "ICSystemPaperTextAttachment superclass");
		expect([ICSystemPaperThumbnailService superclass] == [NSObject class], "ICSystemPaperThumbnailService superclass");
		expect([ICTTTextContentStorage superclass] == [NSTextContentStorage class], "ICTTTextContentStorage superclass");
		expect([ICTagAllTagsItemIdentifier superclass] == [NSObject class], "ICTagAllTagsItemIdentifier superclass");
		expect([ICTextAttachment superclass] == [NSTextAttachment class], "ICTextAttachment superclass");
		expect([ICTextController superclass] == [NSObject class], "ICTextController superclass");
		expect([ICTextStyle superclass] == [NSObject class], "ICTextStyle superclass");
		expect([ICThumbnailConfiguration superclass] == [NSObject class], "ICThumbnailConfiguration superclass");
		expect([ICThumbnailDescription superclass] == [NSObject class], "ICThumbnailDescription superclass");
		expect([ICThumbnailGeneratorNote superclass] == [NSObject class], "ICThumbnailGeneratorNote superclass");
		expect([ICThumbnailService superclass] == [NSObject class], "ICThumbnailService superclass");
		expect([ICTodoButton superclass] == [NSButton class], "ICTodoButton superclass");
		expect([ICUnifiedNoteContext superclass] == [NSObject class], "ICUnifiedNoteContext superclass");
		expect([ICVirtualSmartFolderItemIdentifier superclass] == [NSObject class], "ICVirtualSmartFolderItemIdentifier superclass");
		expect([NoteAttachmentPresentation superclass] == [NSObject class], "NoteAttachmentPresentation superclass");
		expect([UserStyleSheetGenerator superclass] == [NSObject class], "UserStyleSheetGenerator superclass");
		NSString *end = __ICAccessibilityStringForVariablesSentinel;
		NSString *joined = __ICAccessibilityStringForVariables(@"a", nil, @"", @"b", end);
		expect([joined isEqualToString:@"a, b"], "accessibility string");
		expect([ICTintColorForICFilterType(0) isEqual:[NSColor controlAccentColor]], "tint color");
		expect(ICAccessibilityNeedsAccessibilityElements() == NO, "accessibility elements");
		checkMethods();
	}
	return failures ? 1 : 0;
}
