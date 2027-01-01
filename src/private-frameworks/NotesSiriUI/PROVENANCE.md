# NotesSiriUI.framework provenance

New code for Darling. No Apple library was inspected or run, and no private header was read.

| Fact | Source |
|---|---|
| Framework name, the five exported names | Notes' import list |
| `NotesSiriSingleNoteView(identifier:)` and `NotesSiriListView(noteIdentifier:headerText:)` (optional result) are structs | read from the mangled names |
| Both are SwiftUI views with an empty body | GUESS: the names end in `View`; their content is not known |
| `NotesSiriListView.init` never returns `nil` | GUESS: when it fails is not known |
| Bundle version `A`, versions `1.0.0`, `Info.plist` values | GUESS: Darling's defaults |

## Values we chose

None.
