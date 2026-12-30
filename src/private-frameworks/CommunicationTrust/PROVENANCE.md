# CommunicationTrust.framework provenance

There is no public documentation. The names come from the import records of FaceTime and Phone. Kinds, superclasses and
sizes were measured by name with public runtime functions on macOS 26 (x86_64, hosted runner, Mac Catalyst):
[run 52202890631](https://github.com/cristim/darling/actions/runs/52202890631).

| Fact | Status |
|---|---|
| `BlockList` is a Swift class without a superclass, with one shared object | from the imported names, measured |
| Nobody is blocked | own choice: Darling has no list of blocked people |
| Size of `BlockList` | 72 bytes on macOS; ours has no fields, they are unknown |
| i386 slice | load only, and only where the Swift part is not built |
| `areHandlesBlocked` in an ordinary program | throws an XPC error on macOS ([run 52204946371](https://github.com/cristim/darling/actions/runs/52204946371)); ours answers that nobody is blocked |
| Other names of the framework | missing |
| Dylib versions `1.0.0` | guess |
