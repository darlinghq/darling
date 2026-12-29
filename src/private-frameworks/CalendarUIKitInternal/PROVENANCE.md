# CalendarUIKitInternal.framework Clean-Room Provenance

A private framework of macOS. The source is the list of names that applications import from it, demangled, and
Apple's public documentation of `EKRecurrenceRule`. No Apple binary, header or interface file was read.

In Darling the classes `EKEvent`, `EKRecurrenceRule`, `REMReminder`, `REMReminderChangeItem`, `REMRecurrenceRule`
and `REMObjectID` are placeholders without data. Nothing here calls them or adds a method to them.

| Part | State |
|---|---|
| Names and signatures of the Swift entry points | from the imported names |
| `EKRecurrenceRule.convert(_:)`, `REMRecurrenceRule.convert(_:account:reminder:)` | stub: `nil` and an empty array come back as they are; any other input gives `nil` and is logged once |
| `EKEvent.update(from:updateDates:forSavingIntegrationEvent:)` | stub: the event is not changed, logged once |
| `EKEvent.recurrentReminderOccurrenceDate` | stub: `nil`, logged once |
| `EKEvent.ReminderConvertable` | requirements unknown, so it has none. GUESS: not limited to classes. If macOS limits it, a caller's value has another shape, which `update` does not read |
| Values of `reminderEventDeleted` and `reminderEventCompleted` | GUESS: the Swift names. Darling posts neither |
| `CUIKITriggerReminderSync` | stub, logged once. The signature is not known; GUESS: no arguments, no result |
| `CUIKIReminderDragProvider` | stub: only the class name is known |
| `-[CUIKIPendingReminderTracker initWithEventStore:]`, `-[CUIKIReminderEditor initWithEventStore:undoManager:alertDisplayer:pendingReminderTracker:]` | Rung 4 for the selectors and classes (observed in a Darling guest run); GUESS for ownership, readonly getters (`eventStore`, `undoManager`, `alertDisplayer`, `pendingReminderTracker`) and no-op behavior |
| Install path and version 1.0.0 | GUESS |
