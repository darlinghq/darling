/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef NOTESUI_H
#define NOTESUI_H

#import <AppKit/AppKit.h>
#import <CoreData/CoreData.h>
#import <NotesUI/NotesUIConstants.h>

__attribute__((visibility("default")))
@interface ICAccessibility : NSObject
@end

__attribute__((visibility("default")))
@interface ICActivityStreamSelection : NSObject
@end

__attribute__((visibility("default")))
@interface ICAddAttachmentsManager : NSObject
@end

__attribute__((visibility("default")))
@interface ICAddAttachmentsManagerAttachmentInfo : NSObject
@end

__attribute__((visibility("default")))
@interface ICAppGroupDefaultsController : NSUserDefaultsController
+ (instancetype)sharedAppGroupDefaultsController;
@end

__attribute__((visibility("default")))
@interface ICAttachmentBrickView : NSView
@end

__attribute__((visibility("default")))
@interface ICAttachmentInsertionController : NSObject
@end

__attribute__((visibility("default")))
@interface ICAttachmentPreviewGenerator : NSObject
+ (instancetype)sharedGenerator;
- (void)generateMissingOrOutdatedAttachmentMetaDataIfNeededInContext:(id)context;
- (void)generatePreviewsIfNeeded;
@end

__attribute__((visibility("default")))
@interface ICAudioController : NSObject
+ (void)pauseIfPlaying;
@end

__attribute__((visibility("default")))
@interface ICAudioRecordingManager : NSObject
@end

__attribute__((visibility("default")))
@interface ICAuthentication : NSObject
@end

__attribute__((visibility("default")))
@interface ICAuthenticationAlert : NSAlert
@end

__attribute__((visibility("default")))
@interface ICAuthenticationPrompt : NSObject
@end

__attribute__((visibility("default")))
@interface ICCalculateGraphExpressionAttachmentView : NSView
@end

__attribute__((visibility("default")))
@interface ICCalculateGraphExpressionTextAttachment : NSTextAttachment
@end

__attribute__((visibility("default")))
@interface ICCalculatePreviewBehaviorMenu : NSMenu
@end

__attribute__((visibility("default")))
@interface ICCollaborationController : NSObject
+ (instancetype)sharedInstance;
// Delegates are not retained.
- (void)setCollaborationControllerDelegate:(id)delegate;
- (void)setCollaborationAnalyticsDelegate:(id)delegate;
@end

__attribute__((visibility("default")))
@interface ICCollaboratorAvatarsView : NSView
@end

__attribute__((visibility("default")))
@interface ICCopyModernNotesToLegacyAccountOperation : NSOperation
@end

__attribute__((visibility("default")))
@interface ICCreateNoteAction : NSObject
@end

__attribute__((visibility("default")))
@interface ICDocCamPDFGenerator : NSObject
+ (void)deleteAllDocCamPDFs;
@end

__attribute__((visibility("default")))
@interface ICExpansionState : NSObject
@end

// Not exported: the common base of the *CoreDataIndexer classes, which Swift extends.
@interface ICCoreDataIndexer : NSObject
@end

__attribute__((visibility("default")))
@interface ICFolderCoreDataIndexer : ICCoreDataIndexer
@end

__attribute__((visibility("default")))
@interface ICFolderListSectionIdentifier : NSObject
@end

__attribute__((visibility("default")))
@interface ICGalleryAttachmentUtilities : NSObject
@end

__attribute__((visibility("default")))
@interface ICHelp : NSObject
+ (void)presentWithTopic:(NSString *)topic;
@end

__attribute__((visibility("default")))
@interface ICInlineAttachmentView : NSView
@end

__attribute__((visibility("default")))
@interface ICInvitationsCoreDataIndexer : ICCoreDataIndexer
- (instancetype)initWithModernManagedObjectContext:(NSManagedObjectContext *)context sectionIdentifier:(id)sectionIdentifier;
- (void)setShouldIncludeOutlineParentItems:(BOOL)shouldInclude;
// The delegate is not retained.
- (void)setDelegate:(id)delegate;
@end

__attribute__((visibility("default")))
@interface ICLabel : NSTextField
@end

__attribute__((visibility("default")))
@interface ICLegacyNoteUtilities : NSObject
@end

__attribute__((visibility("default")))
@interface ICLocalizationUtilities : NSObject
+ (BOOL)supportsRTL;
@end

__attribute__((visibility("default")))
@interface ICLockedNotesModeMigrator : NSObject
+ (instancetype)sharedMigrator;
- (BOOL)account:(id)account supportsMode:(NSInteger)mode;
@end

__attribute__((visibility("default")))
@interface ICLongRunningTaskController : NSObject
// The window is not retained.
+ (void)setMainWindow:(NSWindow *)window;
@end

__attribute__((visibility("default")))
@interface ICMAlertSheetTouchBarController : NSObject
@end

__attribute__((visibility("default")))
@interface ICMDatePickerDebugWindowController : NSWindowController
@end

__attribute__((visibility("default")))
@interface ICMFontManager : NSFontManager
@end

__attribute__((visibility("default")))
@interface ICMProgressWindowController : NSWindowController
@end

__attribute__((visibility("default")))
@interface ICMWindow : NSWindow
- (void)disableFirstResponderChanges;
@end

__attribute__((visibility("default")))
@interface ICMZoomController : NSObject
+ (NSArray *)globalZoomFactors;
+ (NSInteger)globalZoomFactorIndex;
@end

__attribute__((visibility("default")))
@interface ICManagedObjectContextChangeController : NSObject
// The delegate is not retained.
- (instancetype)initWithDelegate:(id)delegate;
@end

__attribute__((visibility("default")))
@interface ICMarkdownRepresentation : NSObject
@end

__attribute__((visibility("default")))
@interface ICMediaTime : NSObject
@end

__attribute__((visibility("default")))
@interface ICMediaTimeFormatter : NSFormatter
@end

__attribute__((visibility("default")))
@interface ICMentionNotificationController : NSObject
+ (instancetype)sharedController;
- (void)listenForReachabilityChange;
@end

__attribute__((visibility("default")))
@interface ICMoveAlertUtilities : NSObject
@end

__attribute__((visibility("default")))
@interface ICMoveDecision : NSObject
@end

__attribute__((visibility("default")))
@interface ICNoteLockManager : NSObject
@end

__attribute__((visibility("default")))
@interface ICNoteSectionIdentifier : NSObject
- (instancetype)initWithNoteSectionType:(NSInteger)noteSectionType;
@end

__attribute__((visibility("default")))
@interface ICNoteTimelineController : NSObject
@end

__attribute__((visibility("default")))
@interface ICNoteTimelineSectionIdentifier : NSObject
@end

__attribute__((visibility("default")))
@interface ICNotesImporterClient : NSObject
@end

__attribute__((visibility("default")))
@interface ICPaperSearchIndexer : NSObject
@end

__attribute__((visibility("default")))
@interface ICPaperSearchIndexerBackgroundTask : NSObject
- (instancetype)initWithNoteContext:(id)noteContext;
@end

__attribute__((visibility("default")))
@interface ICPasswordUtilities : NSObject
+ (instancetype)sharedInstance;
+ (void)showReauthenticateTouchIDSheetInWindow:(NSWindow *)window completionHandler:(id)completionHandler;
- (id)displayedSheet;
@end

__attribute__((visibility("default")))
@interface ICRecentNotesCoreDataIndexer : ICCoreDataIndexer
@end

__attribute__((visibility("default")))
@interface ICSearchResult : NSObject
@end

__attribute__((visibility("default")))
@interface ICSearchResultConfiguration : NSObject
@end

__attribute__((visibility("default")))
@interface ICSearchResultRegexMatchFinder : NSObject
- (instancetype)initWithSearchString:(NSString *)searchString;
@end

__attribute__((visibility("default")))
@interface ICSearchUserInput : NSObject
@end

__attribute__((visibility("default")))
@interface ICSectionedSearchResults : NSObject
- (void)clear;
@end

__attribute__((visibility("default")))
@interface ICSystemPaperTextAttachment : NSTextAttachment
@end

__attribute__((visibility("default")))
@interface ICSystemPaperThumbnailService : NSObject
+ (instancetype)sharedService;
- (void)observe;
- (void)updateIfNeededWithCompletion:(id)completion;
@end

__attribute__((visibility("default")))
@interface ICTTTextContentStorage : NSTextContentStorage
@end

__attribute__((visibility("default")))
@interface ICTagAllTagsItemIdentifier : NSObject
@end

__attribute__((visibility("default")))
@interface ICTextAttachment : NSTextAttachment
@end

__attribute__((visibility("default")))
@interface ICTextController : NSObject
@end

__attribute__((visibility("default")))
@interface ICTextStyle : NSObject
+ (NSArray *)defaultTextStyles;
+ (NSInteger)noteDefaultNamedStyle;
@end

__attribute__((visibility("default")))
@interface ICThumbnailConfiguration : NSObject
@end

__attribute__((visibility("default")))
@interface ICThumbnailDescription : NSObject
@end

__attribute__((visibility("default")))
@interface ICThumbnailGeneratorNote : NSObject
@end

__attribute__((visibility("default")))
@interface ICThumbnailService : NSObject
@end

__attribute__((visibility("default")))
@interface ICTodoButton : NSButton
@end

__attribute__((visibility("default")))
@interface ICUnifiedNoteContext : NSObject
@end

__attribute__((visibility("default")))
@interface ICVirtualSmartFolderItemIdentifier : NSObject
@end

__attribute__((visibility("default")))
@interface NoteAttachmentPresentation : NSObject
@end

__attribute__((visibility("default")))
@interface UserStyleSheetGenerator : NSObject
@end

// Not exported: Notes' nib creates it by class name.
@interface ICCollapsibleActivityView : NSView
@property (nonatomic) BOOL collapsed;
@end

// Not exported: Notes' Help nibs create it by class name.
@interface ICFlippedView : NSView
@end

@interface NSImage (ICSystemImages)
+ (void)ic_cacheSystemImages;
+ (instancetype)ic_systemImageNamed:(NSString *)name;
@end

@interface NSFont (ICSingleLineA)
- (NSFont *)ic_fontWithSingleLineA;
- (NSFont *)ic_fontConvertedToSize:(CGFloat)size;
- (NSFont *)ic_fontByAddingSymbolicTraits:(NSFontDescriptorSymbolicTraits)traits;
@end

@interface NSAppearance (ICDarkMode)
+ (BOOL)ic_darkModeEnabled;
+ (BOOL)ic_alwaysShowLightContent;
+ (void)setIc_alwaysShowLightContent:(BOOL)alwaysShowLightContent;
- (BOOL)ic_isDark;
@end

@interface NSColor (ICNotesColors)
+ (NSColor *)ICBackgroundColor;
@end

@interface NSView (ICAnchors)
- (void)ic_addAnchorsToFillSuperview;
- (BOOL)ic_isRTL;
- (void)setIc_backgroundColor:(NSColor *)color;
- (BOOL)ic_isFirstResponder;
- (BOOL)ic_containsFirstResponder;
@end

@interface NSImageView (ICSystemImages)
- (void)ic_setImageWithSystemImageName:(NSString *)name symbolFont:(NSFont *)font symbolScale:(NSInteger)scale;
@end

@interface NSMenu (ICItems)
- (void)ic_addItems:(NSArray *)items;
@end

@interface NSToolbar (ICItems)
- (NSToolbarItem *)ic_itemWithIdentifier:(NSToolbarItemIdentifier)identifier;
- (NSUInteger)ic_indexOfItemWithIdentifier:(NSToolbarItemIdentifier)identifier;
- (void)ic_removeItemWithIdentifier:(NSToolbarItemIdentifier)identifier;
- (void)ic_insertItemWithIdentifier:(NSToolbarItemIdentifier)identifier atIndex:(NSUInteger)index;
@end

@interface NSEvent (ICKeys)
- (BOOL)ic_isDeletePressed;
- (BOOL)ic_isForwardDeletePressed;
- (BOOL)ic_isRightArrowPressed;
- (BOOL)ic_isReturnOrEnterPressed;
@end

@interface NSCollectionView (ICItems)
- (NSIndexPath *)ic_firstItemIndexPath;
@end

#endif
