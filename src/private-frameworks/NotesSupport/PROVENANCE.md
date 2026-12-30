# NotesSupport.framework provenance

New code for Darling. No Apple library was inspected or run, and no private header was read.

Every exported name comes from the list of names that the Notes app imports from NotesSupport. Nothing else about the framework is known, so:

| Group | Behaviour |
|---|---|
| `IC*Cast`, `ICKeyPathFromSelector`, main-thread helpers | inferred from the name; the casts accept either argument order. `ICClassAndProtocolCast` checks only the class: whether the protocols are variadic arguments is not known |
| `TSD*`, `TSUClamp` | inferred from the name. GUESS: argument order as in the name, `CGFloat` values, y grows downwards, "normalized" means relative to the rect |
| `ICKeyPathFromSelectors` | signature unknown: logs once, returns `NULL` |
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
