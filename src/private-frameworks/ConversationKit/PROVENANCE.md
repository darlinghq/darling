# ConversationKit.framework provenance

There is no public documentation. The names come from the import records of FaceTime and Phone. Everything measured was
measured by name with public runtime functions and programs of our own on macOS 26 (x86_64, hosted runner, Mac Catalyst).

| Fact | Status |
|---|---|
| `PowerSaverManaging` is limited to classes, `PowerSaverObserver` is not | [measured](https://github.com/cristim/darling/actions/runs/52210446898) |
| `update(with:)` of `PowerSaverObserver` | from the imported names |
| `ReportSpamManager` is a Swift class without a superclass, 56 bytes large | [measured](https://github.com/cristim/darling/actions/runs/52211948496) |
| The field of `ReportSpamManager`, requirements of `PowerSaverManaging` and `SpamModelable` | guess |
| `reportFaceTimeCallSpam(call:)` reports nothing | known difference, logged |
| Text of the notification name `showAddPeople` | guess, our own |
| Other names of the framework, some of which FaceTime imports | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
