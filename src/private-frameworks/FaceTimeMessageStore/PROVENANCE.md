# FaceTimeMessageStore.framework provenance

There is no public documentation. The names come from the import records of FaceTime and Phone. Everything measured was
measured by name with public runtime functions and programs of our own on macOS 26 (x86_64, hosted runner, Mac Catalyst).

| Fact | Status |
|---|---|
| `Message` is a class with the superclass NSObject; `MessageStoreQuery` has size 8 bytes (modeled as `indirect enum` to match) | [measured](https://github.com/cristim/darling/actions/runs/52202890631), [measured](https://github.com/cristim/darling/actions/runs/52520751307) |
| `MessageType` is a 2-byte `@objc` `Int16` enumeration (`rawValue` imported); `MailboxType` (2 bytes) and `MessageStoreProvider` (8 bytes) modeled as `@objc` `Int16`/`Int` to match measured sizes | [measured](https://github.com/cristim/darling/actions/runs/52210446898), [measured](https://github.com/cristim/darling/actions/runs/52520751307) and imported names |
| Cases of `MessageStoreQuery` and their values, operator `&&` | from the imported names |
| That `&&` gives the case `and` | guess |
| Cases and raw values of `MessageType`, `MailboxType` and `MessageStoreProvider` | guess |
| `Message` properties, `SandboxExtendedURL`, `TranscriptionStatus`, `MessageFetchOptions`, `MessageKey`, `MessageSortOrder`, `MessageUpdate`, `MessageStoreFetchRequest`, `MessageStoreController`, `MessageStoreControllerDelegate`, `Transcript`, `HistoryItem`, `ParticipantKey`, `Person`, `GroupedHistoryItem`, `HistoryChangeEvent`, `VersionedChange`, `HistoryCoalescingManager` (109 imported Swift symbols, linking `libswiftCore`, `libswift_Concurrency`, `libswiftFoundation`, `CallHistory`; `Contacts` compile-time type signatures only) | names, signatures, and protocol conformances from demangled application import records (`swift-demangle`); `SandboxExtendedURL: NSObject`, `MessageFetchOptions.includeProtectedApps` bit (`1 << 0`), fallback cases (`TranscriptionStatus`, `MessageSortOrder.ascending`), `MessageStoreController` `final`, `MessageStoreControllerDelegate: AnyObject` (16-byte vs 40-byte existential layout), `HistoryItem.handles` `.message` mapping and `HistoryItem.==` (`recordUUID` identity for `.message`), `GroupedHistoryItem.filtered(matching:)` date-based selection, public initializers, value-field `Person` `Equatable`/`Hashable`, `description` wording, and empty-store `HistoryCoalescingManager` defaults are `guess`, not yet measured on macOS 26 |
| There are no messages, so `MessageStoreController` and `HistoryCoalescingManager` return empty history | known difference |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
