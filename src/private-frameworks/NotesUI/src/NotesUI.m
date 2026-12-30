/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <NotesUI/NotesUI.h>
#import <QuartzCore/CALayer.h>
#import <darling-stub-completion.h>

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
IC_SHARED(sharedAppGroupDefaultsController)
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

- (void)generatePreviewsIfNeeded
{
}
@end

@implementation ICAudioController
+ (void)pauseIfPlaying
{
}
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
+ (void)deleteAllDocCamPDFs
{
}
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
+ (void)presentWithTopic:(NSString *)topic
{
	(void)topic;
}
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
+ (BOOL)supportsRTL
{
	return NO;
}
@end

@implementation ICLockedNotesModeMigrator
IC_SHARED(sharedMigrator)

- (BOOL)account:(id)account supportsMode:(NSInteger)mode
{
	(void)account;
	(void)mode;
	return NO;
}
@end

@implementation ICLongRunningTaskController
+ (void)setMainWindow:(NSWindow *)window
{
	(void)window;
}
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
- (void)disableFirstResponderChanges
{
}
@end

@implementation ICMZoomController
+ (NSArray *)globalZoomFactors
{
	return [NSArray arrayWithObject:[NSNumber numberWithDouble:1.0]];
}

+ (NSInteger)globalZoomFactorIndex
{
	return 0;
}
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

@implementation ICPaperSearchIndexerBackgroundTask {
	id _noteContext;
}

- (instancetype)initWithNoteContext:(id)noteContext
{
	if ((self = [super init]))
		_noteContext = [noteContext retain];
	return self;
}

- (void)dealloc
{
	[_noteContext release];
	[super dealloc];
}
@end

@implementation ICPasswordUtilities
IC_SHARED(sharedInstance)

+ (void)showReauthenticateTouchIDSheetInWindow:(NSWindow *)window completionHandler:(id)completionHandler
{
	(void)window;
	DarlingStubFailCompletion(completionHandler);
}

- (id)displayedSheet
{
	return nil;
}
@end

@implementation ICRecentNotesCoreDataIndexer
@end

@implementation ICSearchResult
@end

@implementation ICSearchResultConfiguration
@end

@implementation ICSearchResultRegexMatchFinder {
	NSString *_searchString;
}

- (instancetype)initWithSearchString:(NSString *)searchString
{
	if ((self = [super init]))
		_searchString = [searchString copy];
	return self;
}

- (void)dealloc
{
	[_searchString release];
	[super dealloc];
}
@end

@implementation ICSearchUserInput
@end

@implementation ICSectionedSearchResults
- (void)clear
{
}
@end

@implementation ICSystemPaperTextAttachment
@end

@implementation ICSystemPaperThumbnailService
IC_SHARED(sharedService)

- (void)observe
{
}

- (void)updateIfNeededWithCompletion:(id)completion
{
	DarlingStubFailCompletion(completion);
}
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

+ (NSInteger)noteDefaultNamedStyle
{
	return 0;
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

@implementation ICFlippedView
- (BOOL)isFlipped
{
	return YES;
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

- (NSFont *)ic_fontConvertedToSize:(CGFloat)size
{
	if (!(size > 0))
		return self;
	NSFont *converted = [[NSFontManager sharedFontManager] convertFont:self toSize:size];
	return converted != nil ? converted : self;
}

- (NSFont *)ic_fontByAddingSymbolicTraits:(NSFontDescriptorSymbolicTraits)traits
{
	NSFontDescriptor *desc = [self fontDescriptor];
	NSFontDescriptor *updated = [desc fontDescriptorWithSymbolicTraits:[desc symbolicTraits] | traits];
	NSFont *converted = updated != nil ? [NSFont fontWithDescriptor:updated size:[self pointSize]] : nil;
	return converted != nil ? converted : self;
}
@end

@implementation NSAppearance (ICDarkMode)
- (BOOL)ic_isDark
{
	NSAppearanceName match = [self bestMatchFromAppearancesWithNames:
		[NSArray arrayWithObjects:NSAppearanceNameAqua, NSAppearanceNameDarkAqua, nil]];
	return [match isEqualToString:NSAppearanceNameDarkAqua];
}

+ (BOOL)ic_darkModeEnabled
{
	return [[NSAppearance currentDrawingAppearance] ic_isDark];
}

static BOOL alwaysShowLightContent;

+ (BOOL)ic_alwaysShowLightContent
{
	return __atomic_load_n(&alwaysShowLightContent, __ATOMIC_RELAXED);
}

+ (void)setIc_alwaysShowLightContent:(BOOL)value
{
	__atomic_store_n(&alwaysShowLightContent, value ? YES : NO, __ATOMIC_RELAXED);
}
@end

@implementation NSColor (ICNotesColors)
+ (NSColor *)ICBackgroundColor
{
	return [NSColor textBackgroundColor];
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

- (BOOL)ic_isRTL
{
	return [self userInterfaceLayoutDirection] == NSUserInterfaceLayoutDirectionRightToLeft;
}

- (void)setIc_backgroundColor:(NSColor *)color
{
	[self setWantsLayer:YES];
	[[self layer] setBackgroundColor:[color CGColor]];
}

- (BOOL)ic_isFirstResponder
{
	NSWindow *window = [self window];
	return window != nil && [window firstResponder] == self;
}

- (BOOL)ic_containsFirstResponder
{
	NSWindow *window = [self window];
	if (window == nil)
		return NO;
	NSResponder *responder = [window firstResponder];
	if (responder == self)
		return YES;
	if (![responder isKindOfClass:[NSView class]])
		return NO;
	for (NSView *view = (NSView *)responder; view != nil; view = [view superview]) {
		if (view == self)
			return YES;
	}
	return NO;
}
@end

@implementation NSImageView (ICSystemImages)
- (void)ic_setImageWithSystemImageName:(NSString *)name symbolFont:(NSFont *)font symbolScale:(NSInteger)scale
{
	(void)font;
	(void)scale;
	[self setImage:[NSImage ic_systemImageNamed:name]];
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

@implementation NSToolbar (ICItems)
- (NSToolbarItem *)ic_itemWithIdentifier:(NSToolbarItemIdentifier)identifier
{
	if (identifier == nil)
		return nil;
	for (NSToolbarItem *item in [self items]) {
		if ([[item itemIdentifier] isEqualToString:identifier])
			return item;
	}
	return nil;
}

- (NSUInteger)ic_indexOfItemWithIdentifier:(NSToolbarItemIdentifier)identifier
{
	if (identifier == nil)
		return NSNotFound;
	NSArray *items = [self items];
	NSUInteger count = [items count];
	for (NSUInteger index = 0; index < count; ++index) {
		if ([[[items objectAtIndex:index] itemIdentifier] isEqualToString:identifier])
			return index;
	}
	return NSNotFound;
}

- (void)ic_removeItemWithIdentifier:(NSToolbarItemIdentifier)identifier
{
	NSUInteger index = [self ic_indexOfItemWithIdentifier:identifier];
	if (index != NSNotFound)
		[self removeItemAtIndex:(NSInteger)index];
}

- (void)ic_insertItemWithIdentifier:(NSToolbarItemIdentifier)identifier atIndex:(NSUInteger)index
{
	if (identifier != nil && index <= [[self items] count])
		[self insertItemWithItemIdentifier:identifier atIndex:(NSInteger)index];
}
@end

static BOOL icEventSingleChar(NSEvent *event, unichar *outChar)
{
	NSEventType type = [event type];
	if (type != NSEventTypeKeyDown && type != NSEventTypeKeyUp)
		return NO;
	NSString *chars = [event charactersIgnoringModifiers];
	if ([chars length] != 1)
		return NO;
	*outChar = [chars characterAtIndex:0];
	return YES;
}

@implementation NSEvent (ICKeys)
- (BOOL)ic_isDeletePressed
{
	unichar ch = 0;
	return icEventSingleChar(self, &ch) && (ch == NSDeleteCharacter || ch == NSBackspaceCharacter);
}

- (BOOL)ic_isForwardDeletePressed
{
	unichar ch = 0;
	return icEventSingleChar(self, &ch) && ch == NSDeleteFunctionKey;
}

- (BOOL)ic_isRightArrowPressed
{
	unichar ch = 0;
	return icEventSingleChar(self, &ch) && ch == NSRightArrowFunctionKey;
}

- (BOOL)ic_isReturnOrEnterPressed
{
	unichar ch = 0;
	return icEventSingleChar(self, &ch) && (ch == NSCarriageReturnCharacter || ch == NSEnterCharacter || ch == NSNewlineCharacter);
}
@end

@implementation NSCollectionView (ICItems)
- (NSIndexPath *)ic_firstItemIndexPath
{
	NSInteger sections = [self numberOfSections];
	for (NSInteger section = 0; section < sections; ++section) {
		if ([self numberOfItemsInSection:section] > 0)
			return [NSIndexPath indexPathForItem:0 inSection:section];
	}
	return nil;
}
@end
