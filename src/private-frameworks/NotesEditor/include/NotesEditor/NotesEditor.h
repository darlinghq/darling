/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef NOTESEDITOR_H
#define NOTESEDITOR_H

#import <AppKit/AppKit.h>
#import <NotesEditor/NotesEditorConstants.h>

@class NSManagedObjectContext;

__attribute__((visibility("default")))
@interface ICAttachmentSharingServicePickerController : NSObject
@end

__attribute__((visibility("default")))
@interface ICAttachmentView : NSView
@end

__attribute__((visibility("default")))
@interface ICAudioRecordingViewController : NSViewController
@end

__attribute__((visibility("default")))
@interface ICAutoCompleteSuggestionsTableView : NSTableView
@end

__attribute__((visibility("default")))
@interface ICAutoCompleteSuggestionsViewController : NSViewController
@end

__attribute__((visibility("default")))
@interface ICLayoutManager : NSLayoutManager
@end

__attribute__((visibility("default")))
@interface ICMAppTouchBarController : NSObject
@end

__attribute__((visibility("default")))
@interface ICMAttachmentContentInspector : NSObject
@end

__attribute__((visibility("default")))
@interface ICMAttachmentRenameWindowController : NSWindowController
@end

__attribute__((visibility("default")))
@interface ICMFilePromiseHelper : NSObject
@end

__attribute__((visibility("default")))
@interface ICMForwardVerticalScrollEventsScrollView : NSScrollView
@end

__attribute__((visibility("default")))
@interface ICMImageGalleryPrintController : NSObject
@end

__attribute__((visibility("default")))
@interface ICNoteEditorBaseViewController : NSViewController
@end

__attribute__((visibility("default")))
@interface ICMNoteEditorController : ICNoteEditorBaseViewController
+ (instancetype)editorControllerWithIdentifier:(id)identifier options:(NSUInteger)options;
- (void)dismissAutoCompleteUI;
- (NSTextView *)textView;
- (id)note;
- (BOOL)canStyleTextForFomatter:(id)formatter;
- (BOOL)isShowingPasswordScreen;
- (BOOL)canAddTable;
- (NSResponder *)auxiliaryResponder;
- (BOOL)isEditingTableCell;
- (BOOL)canAddPhoto;
- (NSViewController *)passwordViewController;
- (BOOL)validateUserInterfaceItem:(id)item;
- (BOOL)wantsNoteUndoManager;
- (BOOL)canZoomIn;
- (BOOL)canZoomOut;
- (BOOL)canZoomReset;
- (void)insertFile:(id)sender;
- (void)insertAudioAttachment:(id)sender;
- (void)closeStylePopoverIfNecessary;
- (BOOL)isSettingNote;
- (id)invitation;
- (id)searchRegexFinder;
- (void)scrollToFirstSearchMatchIfNecessaryForSearchResult:(id)result;
- (void)showStyleMenu:(id)sender;
- (void)highlightSearchMatchesForRegexFinder:(id)finder;
@end

__attribute__((visibility("default")))
@interface ICMOverlayScrollView : NSScrollView
@end

__attribute__((visibility("default")))
@interface ICMacBaseTextView : NSTextView
@end

__attribute__((visibility("default")))
@interface ICMacTextView : ICMacBaseTextView
@end

__attribute__((visibility("default")))
@interface ICMovieController : NSObject
+ (void)pauseIfPlaying;
@end

__attribute__((visibility("default")))
@interface ICNoteBaseUserActivityState : NSObject
@end

__attribute__((visibility("default")))
@interface ICNoteUserActivityState : ICNoteBaseUserActivityState
@end

__attribute__((visibility("default")))
@interface ICPaperCommonUtilities : NSObject
+ (BOOL)shouldResumeLastQuickNote;
@end

__attribute__((visibility("default")))
@interface ICSharedWithYouController : NSObject
+ (instancetype)sharedController;
- (void)setManagedObjectContext:(NSManagedObjectContext *)managedObjectContext;
@end

__attribute__((visibility("default")))
@interface ICTK2MacTextView : ICMacBaseTextView
@end

__attribute__((visibility("default")))
@interface ICTK2TextContainer : NSTextContainer
@end

__attribute__((visibility("default")))
@interface ICTK2TextLayoutManager : NSTextLayoutManager
@end

__attribute__((visibility("default")))
@interface ICTableAttachmentView : NSView
@end

__attribute__((visibility("default")))
@interface ICTableAttachmentViewController : NSViewController
@end

__attribute__((visibility("default")))
@interface ICTextViewScrollState : NSObject
@end

#endif
