/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <NotesEditor/NotesEditorConstants.h>

NSString *const ICMMainWindowSplitViewControllerFolderListDidExpandNotification = @"ICMMainWindowSplitViewControllerFolderListDidExpandNotification";
NSString *const ICMMainWindowSplitViewControllerFolderListWillExpandNotification = @"ICMMainWindowSplitViewControllerFolderListWillExpandNotification";
NSString *const ICMNoteEditorControllerSelectionDidChangeNotification = @"ICMNoteEditorControllerSelectionDidChangeNotification";
NSString *const ICMNoteEditorWillBeginEditingNotification = @"ICMNoteEditorWillBeginEditingNotification";
NSString *const ICMNoteEditorWillEndEditingNotification = @"ICMNoteEditorWillEndEditingNotification";
NSString *const ICMTouchBarIdentifierAddNote = @"ICMTouchBarIdentifierAddNote";
NSString *const ICMTouchBarIdentifierChecklist = @"ICMTouchBarIdentifierChecklist";
NSString *const ICMTouchBarIdentifierDelete = @"ICMTouchBarIdentifierDelete";
NSString *const ICNoteEditorControllerNoteKey = @"ICNoteEditorControllerNoteKey";
NSString *const ICNoteEditorNoteDidDisappearNotification = @"ICNoteEditorNoteDidDisappearNotification";
NSString *const ICNoteEditorNoteWillAppearNotification = @"ICNoteEditorNoteWillAppearNotification";
NSString *const ICNoteEditorNoteWillDisappearNotification = @"ICNoteEditorNoteWillDisappearNotification";
NSString *const ICNotesEditNoteUserActivityType = @"ICNotesEditNoteUserActivityType";
NSString *const ICSharedWithYouControllerDidUpdateHighlightsNotification = @"ICSharedWithYouControllerDidUpdateHighlightsNotification";
NSString *const ICTableScrollViewBoundsDidChangeNotification = @"ICTableScrollViewBoundsDidChangeNotification";
NSString *const ICTextViewLayoutDidChangeNotification = @"ICTextViewLayoutDidChangeNotification";
NSString *const ICUserActivityInfoDictionaryNoteIDKey = @"ICUserActivityInfoDictionaryNoteIDKey";

const NSTimeInterval ICPendingActivityContinuationTimeOut = 30;

#define LOG_NOT_IMPLEMENTED(name) \
	do { \
		static dispatch_once_t once; \
		dispatch_once(&once, ^{ \
			NSLog(@"NotesEditor: %s is not implemented", #name); \
		}); \
	} while (0)

#define NOT_IMPLEMENTED(name) \
	void *name(void) \
	{ \
		LOG_NOT_IMPLEMENTED(name); \
		return NULL; \
	}

NOT_IMPLEMENTED(ICNotesGetNoteMentionedByActivity)
NOT_IMPLEMENTED(ICNotesGetScrollStateFromActivity)
NOT_IMPLEMENTED(ICNotesGetSelectionRangesFromActivity)
NOT_IMPLEMENTED(ICNotesSupportsContinuationStreamsForUserActivity)
NOT_IMPLEMENTED(ICNotesUpdateUserActivityForViewingNoteWithState)
NOT_IMPLEMENTED(ICNotesWasNoteEditingInActivity)

// Two zero words, so that a caller expecting a pointer also reads NULL.
NSRange ICNotesGetVisibleRangeFromActivity(void)
{
	LOG_NOT_IMPLEMENTED(ICNotesGetVisibleRangeFromActivity);
	return NSMakeRange(0, 0);
}
