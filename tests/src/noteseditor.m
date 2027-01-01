// CFLAGS: -Isrc/private-frameworks/NotesEditor/include -fno-objc-arc -Wall -Wextra -framework Foundation -F/System/Library/PrivateFrameworks -framework NotesEditor -framework AppKit -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Foundation/Foundation.h>
#import <NotesEditor/NotesEditor.h>
#include <stdio.h>

static int failures;
static int trackedDeallocated;

@interface TrackedObject : NSObject
@end

@implementation TrackedObject
- (void)dealloc
{
	++trackedDeallocated;
	[super dealloc];
}
@end

static void expect(BOOL ok, const char *what)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

@interface VerticalEvent : NSObject
@end

@implementation VerticalEvent
- (CGFloat)deltaX
{
	return 0;
}

- (CGFloat)deltaY
{
	return 3;
}
@end

@interface HorizontalEvent : NSObject
@end

@implementation HorizontalEvent
- (BOOL)hasPreciseScrollingDeltas
{
	return NO;
}

- (CGFloat)deltaX
{
	return 3;
}

- (CGFloat)deltaY
{
	return 0;
}

- (CGFloat)scrollingDeltaX
{
	return 3;
}

- (CGFloat)scrollingDeltaY
{
	return 0;
}
@end

@interface Receiver : NSResponder
{
@public
	id received;
}
@end

@implementation Receiver
- (void)scrollWheel:(NSEvent *)event
{
	received = event;
}
@end

static void checkMethods(void)
{
	ICMNoteEditorController *first = [ICMNoteEditorController editorControllerWithIdentifier:@"a" options:0];
	ICMNoteEditorController *second = [ICMNoteEditorController editorControllerWithIdentifier:@"a" options:0];
	expect([first isKindOfClass:[ICMNoteEditorController class]] && first != second, "a new editor controller each time");
	expect([first view] != nil, "editor controller has a view");
	[first dismissAutoCompleteUI];
	expect([first textView] == nil, "no editor text view yet");
	expect([first note] == nil && [first valueForKey:@"note"] == nil, "no note loaded yet");
	expect(![first canStyleTextForFomatter:nil], "cannot style text without note");
	expect(![first isShowingPasswordScreen], "not showing password screen");
	expect(![first canAddTable], "cannot add table without note");
	expect([first auxiliaryResponder] == nil, "no auxiliary responder");
	expect(![first isEditingTableCell], "not editing table cell");
	expect(![first canAddPhoto], "cannot add photo without note");
	expect([first passwordViewController] == nil, "no password view controller");
	expect(![first validateUserInterfaceItem:nil], "validateUserInterfaceItem returns NO without note");
	expect(![first wantsNoteUndoManager], "does not want note undo manager without note");
	expect(![first canZoomIn] && ![first canZoomOut] && ![first canZoomReset], "cannot zoom without note");
	[first insertFile:nil];
	[first insertAudioAttachment:nil];
	[first closeStylePopoverIfNecessary];
	expect(![first isSettingNote] && [first invitation] == nil && [first searchRegexFinder] == nil, "editor controller idle state without note");
	[first scrollToFirstSearchMatchIfNecessaryForSearchResult:nil];
	[first showStyleMenu:nil];
	[first highlightSearchMatchesForRegexFinder:nil];
	[ICMovieController pauseIfPlaying];
	expect(![ICPaperCommonUtilities shouldResumeLastQuickNote], "does not resume last quick note");
	ICSharedWithYouController *shared = [ICSharedWithYouController sharedController];
	expect(shared != nil && shared == [ICSharedWithYouController sharedController], "shared with you controller");
	[shared setManagedObjectContext:nil];
	trackedDeallocated = 0;
	ICSharedWithYouController *owned = [[ICSharedWithYouController alloc] init];
	TrackedObject *firstCtx = [[TrackedObject alloc] init];
	TrackedObject *secondCtx = [[TrackedObject alloc] init];
	[owned setManagedObjectContext:(NSManagedObjectContext *)firstCtx];
	[firstCtx release];
	expect([owned valueForKey:@"managedObjectContext"] == firstCtx && trackedDeallocated == 0, "shared with you controller retains context");
	[owned setManagedObjectContext:(NSManagedObjectContext *)firstCtx];
	expect([owned valueForKey:@"managedObjectContext"] == firstCtx && trackedDeallocated == 0, "self-assignment keeps context alive");
	[owned setManagedObjectContext:(NSManagedObjectContext *)secondCtx];
	[secondCtx release];
	expect([owned valueForKey:@"managedObjectContext"] == secondCtx && trackedDeallocated == 1, "replacing context releases previous");
	[owned setManagedObjectContext:nil];
	expect([owned valueForKey:@"managedObjectContext"] == nil && trackedDeallocated == 2, "clearing context releases it");
	TrackedObject *thirdCtx = [[TrackedObject alloc] init];
	[owned setManagedObjectContext:(NSManagedObjectContext *)thirdCtx];
	[thirdCtx release];
	[owned release];
	expect(trackedDeallocated == 3, "dealloc releases context");
}

int main(void)
{
	@autoreleasepool {
		expect([ICMMainWindowSplitViewControllerFolderListDidExpandNotification isEqualToString:@"ICMMainWindowSplitViewControllerFolderListDidExpandNotification"], "ICMMainWindowSplitViewControllerFolderListDidExpandNotification");
		expect([ICMMainWindowSplitViewControllerFolderListWillExpandNotification isEqualToString:@"ICMMainWindowSplitViewControllerFolderListWillExpandNotification"], "ICMMainWindowSplitViewControllerFolderListWillExpandNotification");
		expect([ICMNoteEditorControllerSelectionDidChangeNotification isEqualToString:@"ICMNoteEditorControllerSelectionDidChangeNotification"], "ICMNoteEditorControllerSelectionDidChangeNotification");
		expect([ICMNoteEditorWillBeginEditingNotification isEqualToString:@"ICMNoteEditorWillBeginEditingNotification"], "ICMNoteEditorWillBeginEditingNotification");
		expect([ICMNoteEditorWillEndEditingNotification isEqualToString:@"ICMNoteEditorWillEndEditingNotification"], "ICMNoteEditorWillEndEditingNotification");
		expect([ICMTouchBarIdentifierAddNote isEqualToString:@"ICMTouchBarIdentifierAddNote"], "ICMTouchBarIdentifierAddNote");
		expect([ICMTouchBarIdentifierChecklist isEqualToString:@"ICMTouchBarIdentifierChecklist"], "ICMTouchBarIdentifierChecklist");
		expect([ICMTouchBarIdentifierDelete isEqualToString:@"ICMTouchBarIdentifierDelete"], "ICMTouchBarIdentifierDelete");
		expect([ICNoteEditorControllerNoteKey isEqualToString:@"ICNoteEditorControllerNoteKey"], "ICNoteEditorControllerNoteKey");
		expect([ICNoteEditorNoteDidDisappearNotification isEqualToString:@"ICNoteEditorNoteDidDisappearNotification"], "ICNoteEditorNoteDidDisappearNotification");
		expect([ICNoteEditorNoteWillAppearNotification isEqualToString:@"ICNoteEditorNoteWillAppearNotification"], "ICNoteEditorNoteWillAppearNotification");
		expect([ICNoteEditorNoteWillDisappearNotification isEqualToString:@"ICNoteEditorNoteWillDisappearNotification"], "ICNoteEditorNoteWillDisappearNotification");
		expect([ICNotesEditNoteUserActivityType isEqualToString:@"ICNotesEditNoteUserActivityType"], "ICNotesEditNoteUserActivityType");
		expect([ICSharedWithYouControllerDidUpdateHighlightsNotification isEqualToString:@"ICSharedWithYouControllerDidUpdateHighlightsNotification"], "ICSharedWithYouControllerDidUpdateHighlightsNotification");
		expect([ICTableScrollViewBoundsDidChangeNotification isEqualToString:@"ICTableScrollViewBoundsDidChangeNotification"], "ICTableScrollViewBoundsDidChangeNotification");
		expect([ICTextViewLayoutDidChangeNotification isEqualToString:@"ICTextViewLayoutDidChangeNotification"], "ICTextViewLayoutDidChangeNotification");
		expect([ICUserActivityInfoDictionaryNoteIDKey isEqualToString:@"ICUserActivityInfoDictionaryNoteIDKey"], "ICUserActivityInfoDictionaryNoteIDKey");
		expect(ICPendingActivityContinuationTimeOut == 30, "ICPendingActivityContinuationTimeOut");
		expect(ICNotesGetNoteMentionedByActivity() == NULL, "ICNotesGetNoteMentionedByActivity");
		expect(ICNotesGetScrollStateFromActivity() == NULL, "ICNotesGetScrollStateFromActivity");
		expect(ICNotesGetSelectionRangesFromActivity() == NULL, "ICNotesGetSelectionRangesFromActivity");
		expect(ICNotesSupportsContinuationStreamsForUserActivity() == NULL, "ICNotesSupportsContinuationStreamsForUserActivity");
		expect(ICNotesUpdateUserActivityForViewingNoteWithState() == NULL, "ICNotesUpdateUserActivityForViewingNoteWithState");
		expect(ICNotesWasNoteEditingInActivity() == NULL, "ICNotesWasNoteEditingInActivity");
		expect([ICAttachmentSharingServicePickerController superclass] == [NSObject class], "ICAttachmentSharingServicePickerController superclass");
		expect([ICAttachmentView superclass] == [NSView class], "ICAttachmentView superclass");
		expect([ICAudioRecordingViewController superclass] == [NSViewController class], "ICAudioRecordingViewController superclass");
		expect([ICAutoCompleteSuggestionsTableView superclass] == [NSTableView class], "ICAutoCompleteSuggestionsTableView superclass");
		expect([ICAutoCompleteSuggestionsViewController superclass] == [NSViewController class], "ICAutoCompleteSuggestionsViewController superclass");
		expect([ICLayoutManager superclass] == [NSLayoutManager class], "ICLayoutManager superclass");
		expect([ICMAppTouchBarController superclass] == [NSObject class], "ICMAppTouchBarController superclass");
		expect([ICMAttachmentContentInspector superclass] == [NSObject class], "ICMAttachmentContentInspector superclass");
		expect([ICMAttachmentRenameWindowController superclass] == [NSWindowController class], "ICMAttachmentRenameWindowController superclass");
		expect([ICMFilePromiseHelper superclass] == [NSObject class], "ICMFilePromiseHelper superclass");
		expect([ICMForwardVerticalScrollEventsScrollView superclass] == [NSScrollView class], "ICMForwardVerticalScrollEventsScrollView superclass");
		expect([ICMImageGalleryPrintController superclass] == [NSObject class], "ICMImageGalleryPrintController superclass");
		expect([ICNoteEditorBaseViewController superclass] == [NSViewController class], "ICNoteEditorBaseViewController superclass");
		expect([ICMNoteEditorController superclass] == [ICNoteEditorBaseViewController class], "ICMNoteEditorController superclass");
		expect([ICMOverlayScrollView superclass] == [NSScrollView class], "ICMOverlayScrollView superclass");
		expect([ICMacBaseTextView superclass] == [NSTextView class], "ICMacBaseTextView superclass");
		expect([ICMacTextView superclass] == [ICMacBaseTextView class], "ICMacTextView superclass");
		expect([ICMovieController superclass] == [NSObject class], "ICMovieController superclass");
		expect([ICNoteBaseUserActivityState superclass] == [NSObject class], "ICNoteBaseUserActivityState superclass");
		expect([ICNoteUserActivityState superclass] == [ICNoteBaseUserActivityState class], "ICNoteUserActivityState superclass");
		expect([ICPaperCommonUtilities superclass] == [NSObject class], "ICPaperCommonUtilities superclass");
		expect([ICSharedWithYouController superclass] == [NSObject class], "ICSharedWithYouController superclass");
		expect([ICTK2MacTextView superclass] == [ICMacBaseTextView class], "ICTK2MacTextView superclass");
		expect([ICTK2TextContainer superclass] == [NSTextContainer class], "ICTK2TextContainer superclass");
		expect([ICTK2TextLayoutManager superclass] == [NSTextLayoutManager class], "ICTK2TextLayoutManager superclass");
		expect([ICTableAttachmentView superclass] == [NSView class], "ICTableAttachmentView superclass");
		expect([ICTableAttachmentViewController superclass] == [NSViewController class], "ICTableAttachmentViewController superclass");
		expect([ICTextViewScrollState superclass] == [NSObject class], "ICTextViewScrollState superclass");
		Receiver *receiver = [[[Receiver alloc] init] autorelease];
		NSScrollView *scroll = [[[ICMForwardVerticalScrollEventsScrollView alloc] initWithFrame:NSMakeRect(0, 0, 10, 10)] autorelease];
		[scroll setDocumentView:[[[NSView alloc] initWithFrame:NSMakeRect(0, 0, 100, 100)] autorelease]];
		[scroll setNextResponder:receiver];
		id event = [[[VerticalEvent alloc] init] autorelease];
		[scroll scrollWheel:event];
		expect(receiver->received == event, "vertical scroll is forwarded");
		receiver->received = nil;
		[scroll scrollWheel:(id)[[[HorizontalEvent alloc] init] autorelease]];
		expect(receiver->received == nil, "horizontal scroll is not forwarded");
		expect(ICNotesGetVisibleRangeFromActivity().length == 0, "visible range");
		ICTK2TextContainer *container = [[[ICTK2TextContainer alloc] initWithSize:NSMakeSize(10, 10)] autorelease];
		expect([container layoutManager] == nil, "layoutManager");
		checkMethods();
	}
	return failures ? 1 : 0;
}
