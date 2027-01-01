/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef NOTESEDITORCONSTANTS_H
#define NOTESEDITORCONSTANTS_H

#import <AppKit/AppKit.h>

__attribute__((visibility("default"))) extern NSString *const ICMMainWindowSplitViewControllerFolderListDidExpandNotification;
__attribute__((visibility("default"))) extern NSString *const ICMMainWindowSplitViewControllerFolderListWillExpandNotification;
__attribute__((visibility("default"))) extern NSString *const ICMNoteEditorControllerSelectionDidChangeNotification;
__attribute__((visibility("default"))) extern NSString *const ICMNoteEditorWillBeginEditingNotification;
__attribute__((visibility("default"))) extern NSString *const ICMNoteEditorWillEndEditingNotification;
__attribute__((visibility("default"))) extern NSString *const ICMTouchBarIdentifierAddNote;
__attribute__((visibility("default"))) extern NSString *const ICMTouchBarIdentifierChecklist;
__attribute__((visibility("default"))) extern NSString *const ICMTouchBarIdentifierDelete;
__attribute__((visibility("default"))) extern NSString *const ICNoteEditorControllerNoteKey;
__attribute__((visibility("default"))) extern NSString *const ICNoteEditorNoteDidDisappearNotification;
__attribute__((visibility("default"))) extern NSString *const ICNoteEditorNoteWillAppearNotification;
__attribute__((visibility("default"))) extern NSString *const ICNoteEditorNoteWillDisappearNotification;
__attribute__((visibility("default"))) extern NSString *const ICNotesEditNoteUserActivityType;
__attribute__((visibility("default"))) extern NSString *const ICSharedWithYouControllerDidUpdateHighlightsNotification;
__attribute__((visibility("default"))) extern NSString *const ICTableScrollViewBoundsDidChangeNotification;
__attribute__((visibility("default"))) extern NSString *const ICTextViewLayoutDidChangeNotification;
__attribute__((visibility("default"))) extern NSString *const ICUserActivityInfoDictionaryNoteIDKey;

__attribute__((visibility("default"))) extern const NSTimeInterval ICPendingActivityContinuationTimeOut;

__attribute__((visibility("default"))) void *ICNotesGetNoteMentionedByActivity(void);
__attribute__((visibility("default"))) void *ICNotesGetScrollStateFromActivity(void);
__attribute__((visibility("default"))) void *ICNotesGetSelectionRangesFromActivity(void);
__attribute__((visibility("default"))) void *ICNotesSupportsContinuationStreamsForUserActivity(void);
__attribute__((visibility("default"))) void *ICNotesUpdateUserActivityForViewingNoteWithState(void);
__attribute__((visibility("default"))) void *ICNotesWasNoteEditingInActivity(void);
__attribute__((visibility("default"))) NSRange ICNotesGetVisibleRangeFromActivity(void);

#endif
