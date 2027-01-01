# NotesSupport.framework provenance

New code for Darling. No Apple library was inspected or run, and no private header was read.

Every exported name comes from the list of names that the Notes app imports from NotesSupport. Nothing else about the framework is known, so:

| Group | Behaviour |
|---|---|
| `IC*Cast`, `ICKeyPathFromSelector`, main-thread helpers | inferred from the name; the casts accept either argument order. `ICClassAndProtocolCast` checks only the class: whether the protocols are variadic arguments is not known |
| `TSD*`, `TSUClamp` | inferred from the name. GUESS: argument order as in the name, `CGFloat` values, y grows downwards, "normalized" means relative to the rect |
| `ICKeyPathFromSelectors` | GUESS: variadic `NULL`-terminated `SEL` arguments joined with `"."`, returning `@""` when the first selector is `NULL`. Basis: the app imports the name, which is the plural of `ICKeyPathFromSelector`. In no-cache guest runs of stock `Notes.app` (2026-12-29), the run with a version that returned `NULL` (27ng) ended in an exception from Foundation's key-path code, and with this body the next run (27nh) went on. The signature (variadic, `NULL`-terminated) was not measured |
| Switches (`ICInternalSettings*`, `ICDebugModeEnabled`, `ICUseCoreDataCoreSpotlightIntegration`) | `NO`, except as below |
| `ICMutableBool`, `ICSelectorDelayer`, `ICNoCopyDictionary` | inferred from the name. GUESS: the selectors `boolValue`, `initWithTarget:selector:delay:`, `requestFire` |
| Other classes | `NSObject` subclasses with only the methods below. GUESS: the superclass |
| Swift `uniqued`, `range(byTrimmingCharactersIn:in:)`, `description` | signature read from the mangled name; behaviour from the name and public API |
| `CallTranscriptionModelAvailability`, `callTranscriptionModel` | case `NGASR` from the mangled name. GUESS: the second case `unavailable`, which the getter returns |

GUESS: these are data or functions by the form of the name only: `ICAttachmentNameMaxLength`, `TSDRectUnit` (data), `ICDebugModeEnabled`, `ICUseCoreDataCoreSpotlightIntegration` (functions).

`ICInternalSettingsShouldPreserveImportedCallRecordingData` returns `YES`: `NO` could let the caller discard user data.

`ICInternalSettingsIsTextKit2Enabled` returns `YES`: in our guest runs Notes used its TextKit 2 editor controller.

## Values we chose

- Every `NSString` constant (all `k*` names, `*Key`, `*Notification`, `ICSharingServiceName*`, `ICACAccountPropertyDidChooseToMigrate`, `ICMigrationStateChange*`) is its own name.
- `ICNotesAppBundleIdentifier` is `com.apple.Notes`, the public bundle identifier of Notes.
- `ICAttachmentNameMaxLength` is 255, the usual file name limit.
- `ICIndexState` has one case, `ICIndexStateUnknown = 0`. The other cases are not known.

## Methods

Added from the list of methods that Notes was seen to call in a guest run. The names and the receiving classes come from that list; every argument and return type not spelled out by a name is a GUESS.

| Method | Behaviour |
|---|---|
| `currentConfiguration`, `sharedInstance`, `sharedWidget`, `sharedReachabilityForInternetConnection` | GUESS: one instance, made on first use. No network check is made |
| `sharedAppGroupDefaults` | GUESS: the standard user defaults |
| `userDefaultsKey` | GUESS: the value is its own name |
| `handleFailedAssertWithCondition:functionName:simulateCrash:showAlert:format:` | logs the formatted message; never aborts or shows an alert. GUESS: the first two arguments are pointers that are not read |
| `sortDescriptorsForCurrentTypeIncludingPinnedNotes:` | logs once that it is not implemented and returns an empty array. GUESS: the argument is a `BOOL` |
| `upgradeLegacySortTypeToNewSortTypeIfNecessary`, `synchronizeSettingsWithUserDefaultsForKeys:` | GUESS: do nothing |
| `initWithTarget:selector:delay:waitToFireUntilRequestsStop:callOnMainThread:` | GUESS: `YES` restarts the delay at each request, `NO` keeps the first one; off the main thread means a global queue. The short initialiser passes `YES`, `YES` |
| `ic_addObserver:forKeyPath:context:` (`NSObject`) | GUESS: key-value observing with the new and old values |
| `ic_objectsPassingTest:`, `ic_objectPassingTest:` (`NSArray`) | GUESS: the block of the public `NSArray` test methods; the first match or `nil` |
| `cloudAccountArchiveName`, `localAccountArchiveName` (`ICLaunchConfiguration`) | GUESS: `nil` (no launch archive configured) |
| `fetchAndCacheAsyncAvailabilities:` (`ICModelAvailabilityManager`) | GUESS: do nothing; argument is not dereferenced |
| `supportsCallTranscription`, `supportsPrivateCloudComputeSummary` (`ICModelAvailabilityManager`) | GUESS: `NO` |
| `ic_didAddObserverForContext:inScope:` (`NSObject`) | GUESS: returns `YES` if `ic_addObserver:forKeyPath:context:` registered the receiver as an observer for that context; `scope` is ignored and not dereferenced |
| `setReloadsTimelinesAutomatically:` (`ICWidget`) | GUESS: stores a `BOOL` flag |
| `currentReachabilityStatus`, `startNotifier` (`ICReachability`) | GUESS: returns `0` and `NO` (no network monitoring yet) |
| `ic_addObserver:forKeyPath:context:explicitOptions:` (`NSObject`) | GUESS: registers the context on the observer and calls `addObserver:forKeyPath:options:context:` with the supplied options |
| `ic_shouldIgnoreObserveValue:ofObject:forKeyPath:` (`NSObject`) | GUESS: returns `YES` when both old and new values in the change dictionary are present and equal, `NO` otherwise |
| `ic_objectsOfClass:`, `ic_arrayFromNonNilObject:` (`NSArray`) | inferred from the names: elements matching `isKindOfClass:`, or a one-element/empty array |
| `sortTypeOrderValues`, `tagForSortTypeDirection:` (`ICFolderCustomNoteSortType`) | GUESS: returns an empty array and the direction value itself |
| `environment` (`ICLaunchConfiguration`) | GUESS: returns `0` |
| `isRunningUnitTests` (`ICDeviceSupport`) | returns `NO` |
| `sharedInstance` (`ICAccountUtilities`), `sharedIndexer` (`ICSearchIndexer`) | GUESS: one instance, made on first use |
| `registerStateHandler` (`ICAccountUtilities`, `ICIndexerStateHandler`), `addStateHandlerWithName:sysdiagnoseOnly:stateBlock:` (`ICStateHandler`) | GUESS: do nothing |
| `objectForKey:`, `setObject:forKey:` (`ICSettingsUtilities`) | GUESS: read and write via `[ICAppGroupDefaults sharedAppGroupDefaults]` |
| `ic_stringByTrimmingLeadingTrailingWhitespace` (`NSAttributedString`) | trims leading and trailing whitespace and newline characters while preserving attributes |
| `allICloudACAccounts` (`ICAccountUtilities`) | GUESS: empty array |
| `primaryICloudAccountEnabled`, `didChooseToMigratePrimaryICloudAccount` (`ICAccountUtilities`) | GUESS: `NO` |
| `primaryICloudACAccount` (`ICAccountUtilities`) | GUESS: `nil` |
| `reindexIfNecessaryWithDelegate:` (`ICSearchIndexer`) | GUESS: do nothing |
| `value`, `setValue:` (`ICMutableBool`) | GUESS: read and set `boolValue`. `value` was observed as an unrecognized selector that ended a no-cache guest run of stock `Notes.app`; its `BOOL` return type is a GUESS from `setValue:` |
| `ic_isEarlierThanDate:` (`NSDate`) | returns `YES` when `[self compare:other] == NSOrderedAscending` (`NO` for `nil`) |
| `defaultDateHeadersType` (`ICDateHeadersUtilities`), `currentNoteListSortType`, `tagForSortType:` (`ICNoteListSortUtilities`) | GUESS: defaults to `0` (updated by `setDefaultDateHeadersType:`), `0`, and identity tag |
| `modernViewContext`, `setModernViewContext:`, `setLegacyViewContext:`, `makeModernBackgroundContext`, `setMakeModernBackgroundContext:`, `makeLegacyBackgroundContext`, `setMakeLegacyBackgroundContext:`, `modernBackgroundContext`, `legacyBackgroundContext` (`ICPersistenceConfiguration`) | GUESS: retains view contexts, copies background-context factory blocks without invoking them, and returns `nil` for background contexts |
| `shared` (`NSUndoManager`) | GUESS: shared `NSUndoManager` singleton |
| `ic_stringByReplacingCharactersInSet:withString:` (`NSString`) | replaces each character in `set` with `replacement` (`@""` when `replacement` is `nil`; unchanged copy when `set` is `nil`). GUESS: per-character replacement rather than coalescing consecutive runs |
| `ic_stringByRemovingAttachmentCharacters` (`NSString`) | removes `U+FFFC` (`NSAttachmentCharacter`) occurrences. GUESS: only `U+FFFC` is stripped |
| `ic_trimmedString` (`NSString`) | GUESS: trims leading and trailing `whitespaceAndNewlineCharacterSet` characters |
| `universalTypeIdentifier` (`ICArchive`) | GUESS: returns `@"public.archive"`, a standard declared archive UTI |
| `ic_map:` (`NSArray`) | GUESS: maps each element via `id (^)(id)` block, omitting `nil` results (returns empty array for `nil` block) |
| `setBool:forKey:` (`ICSettingsUtilities`) | GUESS: writes a boolean via `[ICAppGroupDefaults sharedAppGroupDefaults]` (ignores `nil` key) |
| `setDefaultDateHeadersType:` (`ICDateHeadersUtilities`) | GUESS: stores the integer read back by `defaultDateHeadersType` |
