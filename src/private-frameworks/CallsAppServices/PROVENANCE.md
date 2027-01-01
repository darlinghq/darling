# CallsAppServices.framework provenance

There is no public documentation. The names come from the import records of FaceTime and Phone. Everything measured was
measured by name with public runtime functions and programs of our own on macOS 26 (x86_64, hosted runner, Mac Catalyst).

| Fact | Status |
|---|---|
| Superclass of each class, which types are structures and enumerations | [measured](https://github.com/cristim/darling/actions/runs/52202890631) |
| `RecentsControllable` is limited to classes | [measured](https://github.com/cristim/darling/actions/runs/52210446898); its requirements are unknown |
| Names and types of the parameters | from the imported names |
| Fields of `RecentsItem` and the data sources | guess, our own; the module is resilient, so applications do not depend on them |
| Cases of `CoalescingStrategy` other than `recents` | unknown, missing |
| There are no recent calls and favourites | known difference, logged |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
