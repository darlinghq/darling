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
| There are no messages, so nothing makes a `Message` | known difference |
| Other names of the framework, some of which FaceTime imports | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
