/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CoreData/CoreData.h>
#import <NotesEditor/NotesEditor.h>

@implementation ICAttachmentSharingServicePickerController
@end

@implementation ICAttachmentView
@end

@implementation ICAudioRecordingViewController
@end

@implementation ICAutoCompleteSuggestionsTableView
@end

@implementation ICAutoCompleteSuggestionsViewController
@end

@implementation ICLayoutManager
@end

@implementation ICMAppTouchBarController
@end

@implementation ICMAttachmentContentInspector
@end

@implementation ICMAttachmentRenameWindowController
@end

@implementation ICMFilePromiseHelper
@end

@implementation ICMForwardVerticalScrollEventsScrollView
- (void)scrollWheel:(NSEvent *)event
{
	if (fabs([event deltaY]) > fabs([event deltaX])) {
		[[self nextResponder] scrollWheel:event];
	} else {
		[super scrollWheel:event];
	}
}
@end

@implementation ICMImageGalleryPrintController
@end

@implementation ICNoteEditorBaseViewController
@end

@implementation ICMNoteEditorController
+ (instancetype)editorControllerWithIdentifier:(id)identifier options:(NSUInteger)options
{
	ICMNoteEditorController *controller = [[[self alloc] init] autorelease];
	// -view raises without a nib.
	NSView *view = [[NSView alloc] initWithFrame:NSZeroRect];
	[controller setView:view];
	[view release];
	return controller;
}

- (void)dismissAutoCompleteUI
{
}

- (NSTextView *)textView
{
	return nil;
}

- (id)note
{
	return nil;
}

- (BOOL)canStyleTextForFomatter:(id)formatter
{
	(void)formatter;
	return NO;
}

- (BOOL)isShowingPasswordScreen
{
	return NO;
}

- (BOOL)canAddTable
{
	return NO;
}

- (NSResponder *)auxiliaryResponder
{
	return nil;
}

- (BOOL)isEditingTableCell
{
	return NO;
}

- (BOOL)canAddPhoto
{
	return NO;
}

- (NSViewController *)passwordViewController
{
	return nil;
}

- (BOOL)validateUserInterfaceItem:(id)item
{
	(void)item;
	return NO;
}

- (BOOL)wantsNoteUndoManager
{
	return NO;
}

- (BOOL)canZoomIn
{
	return NO;
}

- (BOOL)canZoomOut
{
	return NO;
}

- (BOOL)canZoomReset
{
	return NO;
}

- (void)insertFile:(id)sender
{
	(void)sender;
}

- (void)insertAudioAttachment:(id)sender
{
	(void)sender;
}

- (void)closeStylePopoverIfNecessary
{
}

- (BOOL)isSettingNote
{
	return NO;
}

- (id)invitation
{
	return nil;
}

- (id)searchRegexFinder
{
	return nil;
}

- (void)scrollToFirstSearchMatchIfNecessaryForSearchResult:(id)result
{
	(void)result;
}

- (void)showStyleMenu:(id)sender
{
	(void)sender;
}

- (void)highlightSearchMatchesForRegexFinder:(id)finder
{
	(void)finder;
}
@end

@implementation ICMOverlayScrollView
@end

@implementation ICMacBaseTextView
@end

@implementation ICMacTextView
@end

@implementation ICMovieController
+ (void)pauseIfPlaying
{
}
@end

@implementation ICNoteBaseUserActivityState
@end

@implementation ICNoteUserActivityState
@end

@implementation ICPaperCommonUtilities
+ (BOOL)shouldResumeLastQuickNote
{
	return NO;
}
@end

@implementation ICSharedWithYouController {
	NSManagedObjectContext *_managedObjectContext;
}

+ (instancetype)sharedController
{
	static id instance;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		instance = [[self alloc] init];
	});
	return instance;
}

- (void)setManagedObjectContext:(NSManagedObjectContext *)managedObjectContext
{
	NSManagedObjectContext *previous = _managedObjectContext;
	_managedObjectContext = [managedObjectContext retain];
	[previous release];
}

- (void)dealloc
{
	[_managedObjectContext release];
	[super dealloc];
}
@end

@implementation ICTK2MacTextView
@end

@implementation ICTK2TextContainer
@end

@implementation ICTK2TextLayoutManager
@end

@implementation ICTableAttachmentView
@end

@implementation ICTableAttachmentViewController
@end

@implementation ICTextViewScrollState
@end
