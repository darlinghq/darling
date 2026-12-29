# CalendarLink.framework Clean-Room Provenance

A private framework of macOS. The source is the list of names that applications import from it, demangled.
No Apple binary, header or interface file was read.

| Part | State |
|---|---|
| Names and signatures of `CalendarViewOpener`, `CalendarAppView`, `CalendarLinkError`, `EventEntity.id` | from the imported names |
| `OpenIdiom` | the name is part of a requirement; its cases are not known, so it has none and no value of it can be made |
| Default `list(description:events:)` | GUESS: throws `CocoaError(.featureUnsupported)`, as nothing here shows the list |
| Order of enum cases | GUESS; binaries refer to the cases by name |
| `EventEntity` | only `id` is known; it has no public initializer, and macOS may give it more members |
| `CalLinkREMStoreWrapper`, `CUIKEventActionHandler` | stubs: only the class names are known |
| Install path and version 1.0.0 | GUESS |
