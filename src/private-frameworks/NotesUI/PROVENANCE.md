# NotesUI.framework provenance

New code with only the names that Notes imports from NotesUI: the Objective-C and C names, and 83 Swift names.

| Fact | Source |
|---|---|
| Framework name, the exported names | Notes' import list |
| 25 constants are `NSString *const` | inferred from the name |
| 9 names are functions that log once that they are not implemented and return zero | GUESS: the kind and the signature are not known |
| Bundle version `A`, `compatibility_version` and `current_version` `1.0.0`, `Info.plist` values | GUESS: Darling's defaults |
| `NSPasteboardTypeWebURLsWithTitles` is `WebURLsWithTitlesPboardType` | Darling's WebKit source |
| The two `...KeyPath` constants are `view.effectiveAppearance` and `effectiveAppearance` | inferred: public AppKit properties that can be observed |

No Apple binary, resource, private header or cache was read or inspected.

## Behaviour inferred from a name

| Name | Behaviour |
|---|---|
| `ICAccessibilityNeedsAccessibilityElements` | returns `NO`: no assistive technology is assumed |
| `ICTintColorForICFilterType` | the public `controlAccentColor` for each filter type |
| `__ICAccessibilityStringForVariables` | joins the strings before the sentinel with a comma, skipping `nil` and empty ones |

## Inferred superclasses

| Class | Superclass | Reason |
|---|---|---|
| `ICAppGroupDefaultsController` | `NSUserDefaultsController` | `...DefaultsController`; runtime `NSUnknownKeyException` on key `values` during Notes Settings setup |
| `ICAttachmentBrickView` | `NSView` | `...View` |
| `ICAuthenticationAlert` | `NSAlert` | `...Alert` |
| `ICCalculateGraphExpressionAttachmentView` | `NSView` | `...View` |
| `ICCalculateGraphExpressionTextAttachment` | `NSTextAttachment` | `...TextAttachment` |
| `ICCalculatePreviewBehaviorMenu` | `NSMenu` | `...Menu` |
| `ICCollaboratorAvatarsView` | `NSView` | `...View` |
| `ICCopyModernNotesToLegacyAccountOperation` | `NSOperation` | `...Operation` |
| `ICInlineAttachmentView` | `NSView` | `...View` |
| `ICLabel` | `NSTextField` | GUESS: an AppKit label is a text field |
| `ICMFontManager` | `NSFontManager` | GUESS: a font manager that AppKit can make with `+setFontManagerFactory:` |
| `ICMDatePickerDebugWindowController` | `NSWindowController` | `...WindowController` |
| `ICMProgressWindowController` | `NSWindowController` | `...WindowController` |
| `ICMWindow` | `NSWindow` | `...Window` |
| `ICMediaTimeFormatter` | `NSFormatter` | `...Formatter` |
| `ICSystemPaperTextAttachment` | `NSTextAttachment` | `...TextAttachment` |
| `ICTTTextContentStorage` | `NSTextContentStorage` | `...TextContentStorage` |
| `ICTextAttachment` | `NSTextAttachment` | `...TextAttachment` |
| `ICTodoButton` | `NSButton` | `...Button` |

These derive from `NSObject` because the name does not show an AppKit base:

- `ICAccessibility`
- `ICActivityStreamSelection`
- `ICAddAttachmentsManager`
- `ICAddAttachmentsManagerAttachmentInfo`
- `ICAttachmentInsertionController`
- `ICAttachmentPreviewGenerator`
- `ICAudioController`
- `ICAudioRecordingManager`
- `ICAuthentication`
- `ICAuthenticationPrompt`
- `ICCollaborationController`
- `ICCreateNoteAction`
- `ICDocCamPDFGenerator`
- `ICExpansionState`
- `ICFolderCoreDataIndexer`: GUESS `ICCoreDataIndexer`, an Objective-C class that a Swift name of NotesUI extends
- `ICFolderListSectionIdentifier`
- `ICGalleryAttachmentUtilities`
- `ICHelp`
- `ICInvitationsCoreDataIndexer`: GUESS `ICCoreDataIndexer`, an Objective-C class that a Swift name of NotesUI extends
- `ICLegacyNoteUtilities`
- `ICLocalizationUtilities`
- `ICLockedNotesModeMigrator`
- `ICLongRunningTaskController`
- `ICMAlertSheetTouchBarController`
- `ICMZoomController`
- `ICManagedObjectContextChangeController`
- `ICMarkdownRepresentation`
- `ICMediaTime`
- `ICMentionNotificationController`
- `ICMoveAlertUtilities`
- `ICMoveDecision`
- `ICNoteLockManager`
- `ICNoteSectionIdentifier`
- `ICNoteTimelineController`
- `ICNoteTimelineSectionIdentifier`
- `ICNotesImporterClient`
- `ICPaperSearchIndexer`
- `ICPaperSearchIndexerBackgroundTask`
- `ICPasswordUtilities`
- `ICRecentNotesCoreDataIndexer`: GUESS `ICCoreDataIndexer`, an Objective-C class that a Swift name of NotesUI extends
- `ICSearchResult`
- `ICSearchResultConfiguration`
- `ICSearchResultRegexMatchFinder`
- `ICSearchUserInput`
- `ICSectionedSearchResults`
- `ICSystemPaperThumbnailService`
- `ICTagAllTagsItemIdentifier`
- `ICTextController`
- `ICTextStyle`
- `ICThumbnailConfiguration`
- `ICThumbnailDescription`
- `ICThumbnailGeneratorNote`
- `ICThumbnailService`
- `ICUnifiedNoteContext`
- `ICVirtualSmartFolderItemIdentifier`
- `NoteAttachmentPresentation`
- `UserStyleSheetGenerator`

## Values we chose

- `ICMTouchBarPrincipalItemWidth` = 0: there is no Touch Bar
- `SingleNoteWindowTopMargin` = 0: no margin is known
- `ICStyleBIUSCount` = 4: bold, italic, underline, strikethrough
- `ICStyleBIUSECount` = 5: the same and emphasis
- `ICMEffectiveAppearanceViewControllerKeyPath` = `view.effectiveAppearance`
- `ICMEffectiveAppearanceWindowKeyPath` = `effectiveAppearance`
- `NSPasteboardTypeWebURLsWithTitles` = `WebURLsWithTitlesPboardType`

Each of these constants holds its own name, because the real value is not known:

- `ICAccessibilityElementToFocusForLayoutChangeKey`
- `ICCloudSyncingObjectDidUpdateShareNotification`
- `ICHelpTopicMigration`
- `ICHelpTopicSettings`
- `ICMAppearanceAlwaysShowLightContentDefaultsKey`
- `ICMAppearanceAlwaysShowLightContentDidChangeNotification`
- `ICMGlobalZoomDidChangeNotification`
- `ICMGlobalZoomDidNotifyNotification`
- `ICMTouchIDLockoutDidChangeNotification`
- `ICMisTouchIDEnrolledDidChangeNotification`
- `ICNoteLockManagerDidToggleLockNotification`
- `ICNoteLockManagerWillToggleLockNotification`
- `ICSearchResultsDidUpdateNotification`
- `ICSystemPaperTextAttachmentDidAppearNotification`
- `ICTouchIDEnabledDidChangeNotification`
- `ICVirtualSmartFolderItemIdentifierTypeCallNotes`
- `ICVirtualSmartFolderItemIdentifierTypeMathNotes`
- `ICVirtualSmartFolderItemIdentifierTypeRecentlyDeletedMathNotes`
- `ICVirtualSmartFolderItemIdentifierTypeSharedWithYou`
- `ICVirtualSmartFolderItemIdentifierTypeSystemPaper`
- `__ICAccessibilityStringForVariablesSentinel`
- `kICShowEditorDebugTooltips`

GUESS: `ICAccessibilityPostAnnouncementNotification`, `ICAccessibilityPostHighPriorityAnnouncementNotification` (verbs) and `ICNotesListContainerAccessibilityLabel` (a localized text) are functions; each logs once and returns `NULL`. `ICStyleBIUSAtIndex` returns the index, so that each control has its own style.

## Swift names

Types, signatures and conformances are read from the mangled names in Notes' import list.

| Behaviour | Names |
|---|---|
| inferred from the name or from public API | `Font.systemSingleLineA`, `Color.quaternary`, `Color(NSColor)`, `ic_frame(size:)`, `withMutations`, `replace(placeholder:with:)` (every occurrence), `objectFromNib` (nib named after the class, in its bundle), `ICUnifiedNoteContext.perform(with:using:)` (the object's context), `ActivityEventResolver` (the object's context, or a new main-queue `NSManagedObjectContext` when `object` is `nil` or has no context), `$prefersViewContext` (default `false`) |
| throws `CocoaError(.featureUnsupported)` after logging once | creating and appending notes, `managedObjectContext(for:)`, `ICActivityStreamDigest(object:)` |
| returns the empty value, logging once where something is missing | everything else; the two `ActivityStream.Updater` publishers never publish |

GUESS: the views are SwiftUI views with an empty body (only `AvatarThumbnailView` and `ActivityStreamPanelView` show the conformance); `ActivityStreamPanelView`'s generic parameter conforms to `ActivityStreamControlling`; `ActivityStream.Item`, `ActivityStreamItemConvertible` and `ICTTTextStorage.Selection` have no members or cases; `ActivityStream.Layout.primaryFont` is `.body`; sizes are zero.

`include/NotesUI/NotesUISwiftTypes.h` declares the class, protocol and option set that only the Swift names mention. Their members, superclasses and the option `ICNoteAttributeOptionsNone` are GUESS.

## Methods

Added from the list of methods that Notes was seen to call in a guest run. The names and the receiving classes come from that list; every argument and return type not spelled out by a name is a GUESS.

| Method | Behaviour |
|---|---|
| `sharedController`, `sharedInstance`, `sharedGenerator`, `sharedService` | GUESS: one instance, made on first use |
| `defaultTextStyles` | logs once that it is not implemented and returns an empty array |
| `initWithNoteSectionType:`, `initWithModernManagedObjectContext:sectionIdentifier:`, `initWithDelegate:` | GUESS: keep the arguments; the delegate is not retained, the type is an `NSInteger` |
| `convertFont:toHaveTrait:` | GUESS: what `NSFontManager` does, by inheritance |
| `ic_cacheSystemImages` (`NSImage`) | GUESS: nothing |
| `ic_fontWithSingleLineA` (`NSFont`) | GUESS: returns the font itself. Darling's `+fontWithDescriptor:size:` drops font feature settings |
| `setCollapsed:` | GUESS: the receiver is `ICCollapsibleActivityView`, a class that Notes' nib names, here an `NSView` subclass that hides itself. It is not exported |
| `listenForReachabilityChange` (`ICMentionNotificationController`), `generateMissingOrOutdatedAttachmentMetaDataIfNeededInContext:` (`ICAttachmentPreviewGenerator`) | GUESS: do nothing |
| `setCollaborationControllerDelegate:`, `setCollaborationAnalyticsDelegate:` (`ICCollaborationController`), `setDelegate:` (`ICInvitationsCoreDataIndexer`) | GUESS: unretained delegate setters |
| `setShouldIncludeOutlineParentItems:` (`ICInvitationsCoreDataIndexer`) | GUESS: stores a `BOOL` flag |
| `ic_systemImageNamed:` (`NSImage`) | delegates to `+imageWithSystemSymbolName:accessibilityDescription:` (`nil` description); `nil` for a `nil` name |
| `ic_addAnchorsToFillSuperview` (`NSView`) | disables autoresizing mask translation and activates leading, trailing, top and bottom constraints to `superview` (no-op without a superview) |
| `ic_addItems:` (`NSMenu`) | adds each item in the array to the menu in order |
| `setMainWindow:` (`ICLongRunningTaskController`) | GUESS: do nothing |
| `initWithNoteContext:` (`ICPaperSearchIndexerBackgroundTask`) | GUESS: retains the note context and releases it on `dealloc` |
| `ic_fontConvertedToSize:` (`NSFont`) | converts the font via `[[NSFontManager sharedFontManager] convertFont:self toSize:]`, falling back to `self` |
| `ic_darkModeEnabled`, `ic_isDark` (`NSAppearance`) | matches the appearance (or `[NSAppearance currentDrawingAppearance]`) against Aqua and DarkAqua |
| `ICBackgroundColor` (`NSColor`) | GUESS: `[NSColor textBackgroundColor]` |
| `ic_isRTL`, `setIc_backgroundColor:` (`NSView`) | checks `NSUserInterfaceLayoutDirectionRightToLeft`; enables layer backing and sets `layer.backgroundColor` |
| `ic_itemWithIdentifier:`, `ic_indexOfItemWithIdentifier:`, `ic_removeItemWithIdentifier:`, `ic_insertItemWithIdentifier:atIndex:` (`NSToolbar`) | finds, removes and inserts toolbar items by identifier |
| `observe`, `updateIfNeededWithCompletion:` (`ICSystemPaperThumbnailService`) | GUESS: do nothing; the completion handler is not invoked because its exact block signature is unknown |
| `generatePreviewsIfNeeded` (`ICAttachmentPreviewGenerator`), `deleteAllDocCamPDFs` (`ICDocCamPDFGenerator`) | GUESS: do nothing |
| `ic_isDeletePressed`, `ic_isForwardDeletePressed`, `ic_isRightArrowPressed`, `ic_isReturnOrEnterPressed` (`NSEvent`) | checks key-down/key-up single-character `charactersIgnoringModifiers` against AppKit delete, forward-delete, right-arrow and return/enter characters. GUESS: accepts `NSEventTypeKeyUp`, ignores modifier flags, and includes `NSBackspaceCharacter` and `NSNewlineCharacter` |
| `sharedAppGroupDefaultsController` (`ICAppGroupDefaultsController`), `sharedMigrator` (`ICLockedNotesModeMigrator`), `sharedInstance` (`ICPasswordUtilities`) | GUESS: one instance, made on first use |
| `supportsRTL` (`ICLocalizationUtilities`), `ic_alwaysShowLightContent` (`NSAppearance`) | GUESS: `NO` (`ic_alwaysShowLightContent` defaults to `NO`, updated by `setIc_alwaysShowLightContent:`) |
| `globalZoomFactors`, `globalZoomFactorIndex` (`ICMZoomController`), `noteDefaultNamedStyle` (`ICTextStyle`) | GUESS: `@[@1.0]`, `0`, and `0` |
| `ic_isFirstResponder`, `ic_containsFirstResponder` (`NSView`) | checks whether `window.firstResponder` equals the receiver or is a descendant view. GUESS: `ic_isFirstResponder` checks direct responder equality (without field-editor delegation) and `ic_containsFirstResponder` includes the receiver itself |
| `ic_setImageWithSystemImageName:symbolFont:symbolScale:` (`NSImageView`) | sets the image from `+[NSImage ic_systemImageNamed:]`; GUESS: `symbolFont` and `symbolScale` are ignored |
| `displayedSheet` (`ICPasswordUtilities`), `account:supportsMode:` (`ICLockedNotesModeMigrator`) | GUESS: `nil` and `NO` |
| `pauseIfPlaying` (`ICAudioController`) | GUESS: do nothing |
| `ICFlippedView` (`isFlipped`) | GUESS: `NSView` subclass returning `YES` from `isFlipped`, named by Notes' Help nibs; not exported |
| `ic_fontByAddingSymbolicTraits:` (`NSFont`) | merges `traits` into `fontDescriptor.symbolicTraits` and converts via `+fontWithDescriptor:size:`, falling back to `self` |
| `ic_firstItemIndexPath` (`NSCollectionView`) | returns `[NSIndexPath indexPathForItem:0 inSection:section]` for the first non-empty section, or `nil` when empty |
| `disableFirstResponderChanges` (`ICMWindow`), `clear` (`ICSectionedSearchResults`) | GUESS: do nothing |
| `initWithSearchString:` (`ICSearchResultRegexMatchFinder`) | GUESS: copies the search string and releases it on `dealloc` |
| `presentWithTopic:` (`ICHelp`), `showReauthenticateTouchIDSheetInWindow:completionHandler:` (`ICPasswordUtilities`) | GUESS: do nothing; `completionHandler` is not invoked because its exact block signature is unknown |
| `setIc_alwaysShowLightContent:` (`NSAppearance`) | GUESS: stores the boolean read back by `ic_alwaysShowLightContent` |
