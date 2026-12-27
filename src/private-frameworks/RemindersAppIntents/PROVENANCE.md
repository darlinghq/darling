# RemindersAppIntents clean-room provenance

A private, undocumented framework. Only the names that applications import are provided.

| Fact | Source |
|---|---|
| Types, signatures, protocol requirements | Demangled import names |
| `REMSmartListType` is a typed string | The mangled form of the imported names; values are those of ReminderKit |
| Behaviour (no reminders: editors say so and save nothing, queries find nothing) | GUESS |
| Entity identifiers are the object's description, so they do not outlive the object | GUESS |
| Module interfaces and delegates are for classes only | GUESS |
| Title and message text | Own text |

Not provided: `ColorEntity.init(list:)` and `ListBadgeEntity.init(list:)` need `RemindersUICore.TTRListProtocol`,
and the conformance of `AppIntents.IntentDonationManager` to `IntentDonationPublishing` needs
`IntentDonationManager`; Darling has neither.
