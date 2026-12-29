/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <NotesUI/NotesUI.h>

#define IC_SHARED(name) \
	+(instancetype)name \
	{ \
		static id instance; \
		static dispatch_once_t once; \
		dispatch_once(&once, ^{ instance = [[self alloc] init]; }); \
		return instance; \
	}

@implementation ICAccessibility
@end

@implementation ICActivityStreamSelection
@end

@implementation ICAddAttachmentsManager
@end

@implementation ICAddAttachmentsManagerAttachmentInfo
@end

@implementation ICAppGroupDefaultsController
@end

@implementation ICAttachmentBrickView
@end

@implementation ICAttachmentInsertionController
@end

@implementation ICAttachmentPreviewGenerator
IC_SHARED(sharedGenerator)

- (void)generateMissingOrOutdatedAttachmentMetaDataIfNeededInContext:(id)context
{
	(void)context;
}
@end

@implementation ICAudioController
@end

@implementation ICAudioRecordingManager
@end

@implementation ICAuthentication
@end

@implementation ICAuthenticationAlert
@end

@implementation ICAuthenticationPrompt
@end

@implementation ICCalculateGraphExpressionAttachmentView
@end

@implementation ICCalculateGraphExpressionTextAttachment
@end

@implementation ICCalculatePreviewBehaviorMenu
@end

@implementation ICCollaborationController {
	id _collaborationControllerDelegate;
	id _collaborationAnalyticsDelegate;
}
IC_SHARED(sharedInstance)

- (void)setCollaborationControllerDelegate:(id)delegate
{
	_collaborationControllerDelegate = delegate;
}

- (void)setCollaborationAnalyticsDelegate:(id)delegate
{
	_collaborationAnalyticsDelegate = delegate;
}
@end

@implementation ICCollaboratorAvatarsView
@end

@implementation ICCopyModernNotesToLegacyAccountOperation
@end

@implementation ICCreateNoteAction
@end

@implementation ICDocCamPDFGenerator
@end

@implementation ICExpansionState
@end

@implementation ICCoreDataIndexer
@end

@implementation ICFolderCoreDataIndexer
@end

@implementation ICFolderListSectionIdentifier
@end

@implementation ICGalleryAttachmentUtilities
@end

@implementation ICHelp
@end

@implementation ICInlineAttachmentView
@end

@implementation ICInvitationsCoreDataIndexer {
	NSManagedObjectContext *_modernManagedObjectContext;
	id _sectionIdentifier;
	BOOL _shouldIncludeOutlineParentItems;
	id _delegate;
}

- (instancetype)initWithModernManagedObjectContext:(NSManagedObjectContext *)context sectionIdentifier:(id)sectionIdentifier
{
	if ((self = [super init])) {
		_modernManagedObjectContext = [context retain];
		_sectionIdentifier = [sectionIdentifier retain];
	}
	return self;
}

- (void)setShouldIncludeOutlineParentItems:(BOOL)shouldInclude
{
	_shouldIncludeOutlineParentItems = shouldInclude;
}

- (void)setDelegate:(id)delegate
{
	_delegate = delegate;
}

- (void)dealloc
{
	[_modernManagedObjectContext release];
	[_sectionIdentifier release];
	[super dealloc];
}
@end

@implementation ICLabel
@end

@implementation ICLegacyNoteUtilities
@end

@implementation ICLocalizationUtilities
@end

@implementation ICLockedNotesModeMigrator
@end

@implementation ICLongRunningTaskController
@end

@implementation ICMAlertSheetTouchBarController
@end

@implementation ICMDatePickerDebugWindowController
@end

@implementation ICMFontManager
@end

@implementation ICMProgressWindowController
@end

@implementation ICMWindow
@end

@implementation ICMZoomController
@end

@implementation ICManagedObjectContextChangeController {
	id _delegate;
}

- (instancetype)initWithDelegate:(id)delegate
{
	if ((self = [super init]))
		_delegate = delegate;
	return self;
}
@end

@implementation ICMarkdownRepresentation
@end

@implementation ICMediaTime
@end

@implementation ICMediaTimeFormatter
@end

@implementation ICMentionNotificationController
IC_SHARED(sharedController)

- (void)listenForReachabilityChange
{
}
@end

@implementation ICMoveAlertUtilities
@end

@implementation ICMoveDecision
@end

@implementation ICNoteLockManager
@end

@implementation ICNoteSectionIdentifier {
	NSInteger _noteSectionType;
}

- (instancetype)initWithNoteSectionType:(NSInteger)noteSectionType
{
	if ((self = [super init]))
		_noteSectionType = noteSectionType;
	return self;
}
@end

@implementation ICNoteTimelineController
@end

@implementation ICNoteTimelineSectionIdentifier
@end

@implementation ICNotesImporterClient
@end

@implementation ICPaperSearchIndexer
@end

@implementation ICPaperSearchIndexerBackgroundTask
@end

@implementation ICPasswordUtilities
@end

@implementation ICRecentNotesCoreDataIndexer
@end

@implementation ICSearchResult
@end

@implementation ICSearchResultConfiguration
@end

@implementation ICSearchResultRegexMatchFinder
@end

@implementation ICSearchUserInput
@end

@implementation ICSectionedSearchResults
@end

@implementation ICSystemPaperTextAttachment
@end

@implementation ICSystemPaperThumbnailService
@end

@implementation ICTTTextContentStorage
@end

@implementation ICTagAllTagsItemIdentifier
@end

@implementation ICTextAttachment
@end

@implementation ICTextController
@end

@implementation ICTextStyle
+ (NSArray *)defaultTextStyles
{
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		NSLog(@"NotesUI: defaultTextStyles is not implemented");
	});
	return [NSArray array];
}
@end

@implementation ICThumbnailConfiguration
@end

@implementation ICThumbnailDescription
@end

@implementation ICThumbnailGeneratorNote
@end

@implementation ICThumbnailService
@end

@implementation ICTodoButton
@end

@implementation ICUnifiedNoteContext
@end

@implementation ICVirtualSmartFolderItemIdentifier
@end

@implementation NoteAttachmentPresentation
@end

@implementation UserStyleSheetGenerator
@end

@implementation ICCollapsibleActivityView
- (void)setCollapsed:(BOOL)collapsed
{
	_collapsed = collapsed;
	[self setHidden:collapsed];
}
@end

@implementation NSImage (ICSystemImages)
+ (void)ic_cacheSystemImages
{
}

+ (instancetype)ic_systemImageNamed:(NSString *)name
{
	if (name == nil)
		return nil;
	return [self imageWithSystemSymbolName:name accessibilityDescription:nil];
}
@end

@implementation NSFont (ICSingleLineA)
// Darling's +fontWithDescriptor:size: drops font feature settings, so there is no other face to return.
- (NSFont *)ic_fontWithSingleLineA
{
	return self;
}
@end

@implementation NSView (ICAnchors)
- (void)ic_addAnchorsToFillSuperview
{
	NSView *superview = [self superview];
	if (superview == nil)
		return;
	[self setTranslatesAutoresizingMaskIntoConstraints:NO];
	[NSLayoutConstraint activateConstraints:[NSArray arrayWithObjects:
		[[self leadingAnchor] constraintEqualToAnchor:[superview leadingAnchor]],
		[[self trailingAnchor] constraintEqualToAnchor:[superview trailingAnchor]],
		[[self topAnchor] constraintEqualToAnchor:[superview topAnchor]],
		[[self bottomAnchor] constraintEqualToAnchor:[superview bottomAnchor]],
		nil]];
}
@end

@implementation NSMenu (ICItems)
- (void)ic_addItems:(NSArray *)items
{
	for (NSMenuItem *item in items) {
		[self addItem:item];
	}
}
@end
