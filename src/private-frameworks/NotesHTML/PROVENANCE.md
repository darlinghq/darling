# NotesHTML.framework provenance

New code with only the names that Notes imports from NotesHTML, the older HTML-based notes store. There are no accounts and no network activity.

| Fact | Source |
|---|---|
| Framework name, the 43 exported names | Notes' import list |
| 14 constants are `NSString *const` | inferred from the name |
| `NFEntityNameFolder` is `Folder`, entity class `NFFolder` | measured in a guest run |
| `NFEntityNameAccount`, `...Note`, `...IMAPNote`, `...OfflineAction` are `Account`, `Note`, `IMAPNote`, `OfflineAction` | inferred from the measured `Folder` pattern |
| `NFInAppExchangeSyncEnabled`, `NFNewIMAPSyncEnabled` are `BOOL (void)` functions that return `NO` | inferred from the name (feature switches). Both are about sync, so `NO` does not disable note editing |
| `ICNFMCDebugLog` is a function; it logs once that it is not implemented and returns `NULL` | GUESS: the signature is not known |
| Entity classes have no accessors: Core Data adds them from the model | public `NSManagedObject` behaviour. |
| Bundle version `A`, `compatibility_version` and `current_version` `1.0.0`, `Info.plist` values | GUESS: Darling's defaults |

No Apple binary, private header or cache was read or inspected.

## Inferred superclasses

| Class | Superclass | Reason |
|---|---|---|
| `NFAccount` | `NSManagedObject` | stored model object, named by `NFEntityNameAccount` |
| `NFEWSAccount` | `NFAccount` | family `NF*Account` |
| `NFIMAPAccount` | `NFAccount` | family `NF*Account` |
| `NFLocalAccount` | `NFAccount` | family `NF*Account` |
| `NFNote` | `NSManagedObject` | stored model object, named by `NFEntityNameNote` |
| `NFEWSNote` | `NFNote` | family `NF*Note` |
| `NFIMAPNote` | `NFNote` | family `NF*Note` |
| `NFFolder` | `NSManagedObject` | measured: entity `Folder`, class `NFFolder` |
| `NFEWSFolder` | `NFFolder` | family `NF*Folder` |
| `NFTrashFolder` | `NFFolder` | family `NF*Folder` |
| `NFNoteBody` | `NSManagedObject` | GUESS: stored model object |
| `NFAttachment` | `NSManagedObject` | GUESS: stored model object |
| `NFIMAPAccountProxy` | `ICNFMCAccountProxy` | family `*AccountProxy` |
| `NFEWSAccountProxy` | `ICNFMCAccountProxy` | family `*AccountProxy` |
| `NFAosImapAccountProxy` | `NFIMAPAccountProxy` | GUESS: an IMAP account proxy for one provider |

`ICHTMLSearchIndexerDataSource`, `ICNFMCAccountProxy`, `ICNFMCActivityMonitor`, `ICNFMCKeychainManager`, `ICNFMCManagedObjectContextManager`, `ICNFMCNetworkController`, `NFCrossProcessChangeCoordinator`, `NFOfflineActionManager`, `NFOfflineCoordinator`, `NFPersistenceManager`, `NotesFramework` derive from `NSObject`.

## Values we chose

The real values are not known. Each of these constants holds its own name:

- `ICNFMCErrorKeySSLTrust`
- `ICNFMCMimeCompleteTypeAttachment`
- `ICNFMCNetworkConfigurationDidChangeNotification`
- `NFACAccountPropertyLegacyUID`
- `NFAccountsDefaultAccountDidChangeNotification`
- `NFActivityPayloadKeyNoteBodyHash`
- `NFActivityPayloadKeyNoteIdentifier`
- `NFStringKeyInvalidFolderNameError`
- `NFStringKeyNewNoteTitle`

The entity names hold the values in the table above.

## Methods

Added from the list of methods that Notes was seen to call in a guest run. The names and the receiving classes come from that list; every argument and return type not spelled out by a name is a GUESS.

| Method | Behaviour |
|---|---|
| `persistentStoreCoordinator`, `managedObjectContext` | GUESS: `nil`, there is no HTML store |
| `sharedInstance`, `networkStatus` | GUESS: one instance, made on first use; status 0 |
| `allAccountsWithContext:`, `allEnabledAccountsWithContext:` (`NFAccount`) | GUESS: return an empty array (no legacy HTML accounts) |
| `containsUnduplicatableNotes:` (`NFNote`) | GUESS: returns `NO` |
