# NotesEditor.framework provenance

New code with only the names that Notes imports from NotesEditor: the Objective-C and C names, and 20 Swift names.

| Fact | Source |
|---|---|
| Framework name, the exported names | Notes' import list |
| 17 constants are `NSString *const` | inferred from the name |
| 7 names are functions that log once that they are not implemented and return zero | GUESS: the kind and the signature are not known |
| Bundle version `A`, `compatibility_version` and `current_version` `1.0.0`, `Info.plist` values | GUESS: Darling's defaults |
| `ICMForwardVerticalScrollEventsScrollView` sends a mostly vertical `scrollWheel:` to its next responder | inferred from the name |
| `ICTK2TextContainer` answers `layoutManager` | measured in a guest run; `NSTextContainer` provides it |

No Apple binary, resource, private header or cache was read or inspected.

## Inferred superclasses

| Class | Superclass | Reason |
|---|---|---|
| `ICAttachmentView` | `NSView` | `...View` |
| `ICAudioRecordingViewController` | `NSViewController` | `...ViewController` |
| `ICAutoCompleteSuggestionsTableView` | `NSTableView` | `...TableView` |
| `ICAutoCompleteSuggestionsViewController` | `NSViewController` | `...ViewController` |
| `ICLayoutManager` | `NSLayoutManager` | `...LayoutManager` |
| `ICMAttachmentRenameWindowController` | `NSWindowController` | `...WindowController` |
| `ICMForwardVerticalScrollEventsScrollView` | `NSScrollView` | `...ScrollView` |
| `ICNoteEditorBaseViewController` | `NSViewController` | `...ViewController` |
| `ICMNoteEditorController` | `ICNoteEditorBaseViewController` | GUESS: the Mac note editor controller of the base class |
| `ICMOverlayScrollView` | `NSScrollView` | `...ScrollView` |
| `ICMacBaseTextView` | `NSTextView` | `...TextView` |
| `ICMacTextView` | `ICMacBaseTextView` | family `IC*MacTextView` with a `Base` class |
| `ICNoteUserActivityState` | `ICNoteBaseUserActivityState` | family `IC*UserActivityState` with a `Base` class |
| `ICTK2MacTextView` | `ICMacBaseTextView` | family `IC*MacTextView` with a `Base` class |
| `ICTK2TextContainer` | `NSTextContainer` | `...TextContainer` |
| `ICTK2TextLayoutManager` | `NSTextLayoutManager` | `...TextLayoutManager` |
| `ICTableAttachmentView` | `NSView` | `...View` |
| `ICTableAttachmentViewController` | `NSViewController` | `...ViewController` |

These derive from `NSObject` because the name does not show an AppKit base:

- `ICAttachmentSharingServicePickerController`
- `ICMAppTouchBarController`
- `ICMAttachmentContentInspector`
- `ICMFilePromiseHelper`
- `ICMImageGalleryPrintController`
- `ICMovieController`
- `ICNoteBaseUserActivityState`
- `ICPaperCommonUtilities`
- `ICSharedWithYouController`
- `ICTextViewScrollState`

## Values we chose

- `ICPendingActivityContinuationTimeOut` = 30: seconds, our choice

Each of these constants holds its own name, because the real value is not known:

- `ICMMainWindowSplitViewControllerFolderListDidExpandNotification`
- `ICMMainWindowSplitViewControllerFolderListWillExpandNotification`
- `ICMNoteEditorControllerSelectionDidChangeNotification`
- `ICMNoteEditorWillBeginEditingNotification`
- `ICMNoteEditorWillEndEditingNotification`
- `ICMTouchBarIdentifierAddNote`
- `ICMTouchBarIdentifierChecklist`
- `ICMTouchBarIdentifierDelete`
- `ICNoteEditorControllerNoteKey`
- `ICNoteEditorNoteDidDisappearNotification`
- `ICNoteEditorNoteWillAppearNotification`
- `ICNoteEditorNoteWillDisappearNotification`
- `ICNotesEditNoteUserActivityType`
- `ICSharedWithYouControllerDidUpdateHighlightsNotification`
- `ICTableScrollViewBoundsDidChangeNotification`
- `ICTextViewLayoutDidChangeNotification`
- `ICUserActivityInfoDictionaryNoteIDKey`

## Swift names

Types and signatures are read from the mangled names in Notes' import list. `CollaboratorStatus` keeps `participantID`; `collaboratorStatuses` is stored. The two `Bool` getters of `AuthorHighlightsUpdater` return `false`; every other member logs once and returns `nil` or nothing.

GUESS: the classes are `final` with no superclass; `include/NotesEditor/NotesEditorSwiftTypes.h` declares `ICTTTextEditFilter` and `ICAuthorHighlightsController` as `NSObject` subclasses.

## Methods

Added from the list of methods that Notes was seen to call in a guest run. The names and the receiving classes come from that list; every argument and return type not spelled out by a name is a GUESS.

| Method | Behaviour |
|---|---|
| `editorControllerWithIdentifier:options:` | GUESS: a new controller with an empty view, since `-view` raises without a nib; both arguments are ignored |
| `dismissAutoCompleteUI` | GUESS: do nothing |
| `textView` | GUESS: returns `nil` until an editor text view is wired |
| `note`, `auxiliaryResponder` | GUESS: returns `nil` (no note or auxiliary responder loaded yet) |
| `canStyleTextForFomatter:`, `isShowingPasswordScreen`, `canAddTable`, `isEditingTableCell`, `canAddPhoto` | GUESS: returns `NO` (note the observed selector spelling `canStyleTextForFomatter:`) |
| `passwordViewController` (`ICMNoteEditorController`) | GUESS: returns `nil` (no password lock screen active) |
| `sharedController` (`ICSharedWithYouController`) | GUESS: one instance, made on first use |
| `setManagedObjectContext:` (`ICSharedWithYouController`) | GUESS: retains the managed object context and releases it on `dealloc` |
| `validateUserInterfaceItem:`, `wantsNoteUndoManager`, `canZoomIn`, `canZoomOut`, `canZoomReset` (`ICMNoteEditorController`), `shouldResumeLastQuickNote` (`ICPaperCommonUtilities`) | GUESS: return `NO` |
| `insertFile:`, `insertAudioAttachment:` (`ICMNoteEditorController`) | GUESS: do nothing (observed via AppKit supplemental target validation during Edit menu update) |
| `pauseIfPlaying` (`ICMovieController`), `closeStylePopoverIfNecessary`, `scrollToFirstSearchMatchIfNecessaryForSearchResult:` (`ICMNoteEditorController`) | GUESS: do nothing |
| `isSettingNote`, `invitation`, `searchRegexFinder` (`ICMNoteEditorController`) | GUESS: `NO`, `nil`, and `nil` |
| `showStyleMenu:`, `highlightSearchMatchesForRegexFinder:` (`ICMNoteEditorController`) | GUESS: do nothing |
