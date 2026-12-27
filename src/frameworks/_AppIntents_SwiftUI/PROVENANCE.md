# Where the facts come from

No Apple binary, SDK header or Swift interface was read.

| What | Source |
| --- | --- |
| `View.appEntityIdentifier(_:)`, `View.appEntityIdentifier(forSelectionType:identifier:)` | Apple's public documentation. Their behavior has not been compared with Apple's: the macOS 26.5 SDK of Xcode 26.6 does not have them, for macOS or Mac Catalyst ([run](https://github.com/cristim/darling/actions/runs/52051383965)). |
| `View.appEntity(_:state:)`, `View.appEntity(entityType:identifier:state:)`, `AppEntityVisualState` in AppIntents | Only their names and types, from the symbols that applications import. They are not public API. |

Marked GUESS in the source, all about the names in the last row: what they do, the versions they are available from, that
the two methods are nonisolated, and that the state is a `Sendable` `OptionSet` with these default and raw values. Also a
guess is the identifier in `Info.plist`.

The modifiers return the view as it is: Darling has no Siri and no Apple Intelligence that would ask for the entity.
