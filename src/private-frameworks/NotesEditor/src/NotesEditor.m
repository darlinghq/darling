/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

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
@end

@implementation ICMOverlayScrollView
@end

@implementation ICMacBaseTextView
@end

@implementation ICMacTextView
@end

@implementation ICMovieController
@end

@implementation ICNoteBaseUserActivityState
@end

@implementation ICNoteUserActivityState
@end

@implementation ICPaperCommonUtilities
@end

@implementation ICSharedWithYouController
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
