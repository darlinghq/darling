# CallsAppUI.framework provenance

There is no public documentation. The names come from the import records of FaceTime and Phone. Everything measured was
measured by name with public runtime functions and programs of our own on macOS 26 (x86_64, hosted runner, Mac Catalyst).

| Fact | Status |
|---|---|
| Superclass of `VoicemailDetailViewController`, kinds of the types | [measured](https://github.com/cristim/darling/actions/runs/52202890631) |
| `RecentsViewController` has the superclass UIViewController | guess: on macOS it has another superclass, whose name was not recorded |
| `RecentsDetailProvider` and `LegacyMailboxServiceProtocol` are not limited to classes (existential size 40) | [measured](https://github.com/cristim/darling/actions/runs/52210446898), [measured](https://github.com/cristim/darling/actions/runs/52520751307) |
| Requirements of `RecentsDetailProvider`, and which of them have a default | from the imported names |
| What the defaults return | guess |
| Requirements of `LegacyMailboxServiceProtocol`, cases of `AppType` other than `FaceTime` | unknown, missing |
| `RecentsViewController` empty-list UI (`Recents` header, `All`/`Missed` segmented filter, `UITableView`, `"No Recents"` / `"No Missed Calls"` placeholder) | guess, Darling's own UI |
| `VoicemailDetailViewController` is empty | known difference, logged |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
