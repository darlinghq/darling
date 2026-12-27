# CoreSuggestionsUI.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 14 `NSString` constants, 13 other symbols, and minimal catch-all forwarding for 24 classes only, not CoreSuggestionsUI functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `CoreSuggestionsUI` | Rung 5 | The SDK's `CoreSuggestionsUI.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | Rung 5 | The install name in the SDK's `CoreSuggestionsUI.tbd` |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime, `NSObject`), `Foundation` (`NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`), `AppKit` (superclasses `NSImageRep`, `NSView`, `NSViewController`) | Own code | What this stub's source uses |
| Exact 75 exported symbol names (24 classes, 24 metaclasses, 14 `NSString` constants, 13 other symbols, 0 ivars) | Rung 5 | The names in the SDK's `CoreSuggestionsUI.tbd`, except those named at the end |
| Values of 14 `NSString` constants | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| 9 functions without known signature (`SGClearSuggestionViewControllerPresenter`, `currentUIContext`, `dateStringForDate`, `dispatchInContext`, `getContactSuggestion`, `getRealtimeSuggestion`, `getReminderSuggestion`, `isMultiDayEvent`, `timeStringForDate`), returning `NULL` | Rung 4 for the page kind, GUESS for being functions, signatures and results | Darling guest black-box runtime probe: executable page |
| 2 placeholder data symbols (`SGSuggestionEventTrailingComparator`, `_suggestionViewControllerPresenter`) | Rung 4 for the page kind, GUESS for being data (where the page is executable), type and value | Darling guest black-box runtime probe: a data page without a string, or an executable page, which also holds constants, and a name that reads like a constant's. The placeholders are zero unless the end of this file says otherwise |
| Version symbols (`CoreSuggestionsUIVersionNumber`, `CoreSuggestionsUIVersionString`) | GUESS | Placeholders matching this stub's version 1.0.0 |
| Direct superclass `NSObject` of 13 classes; `NSImageRep` of 1; `NSValueTransformer` of 2; `NSView` of 1; `NSViewController` of 3; `SGEventSuggestionBase` of 1; `SGList` of 2; `SGSuggestionPresenter` of 1 (`include/CoreSuggestionsUI/CoreSuggestionsUI.h` declares which) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`8` to `856` bytes across the 24 classes; 17 classes exceed `8` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, methods of all 24 classes, and the meaning of the 13 other symbols remain unknown. The functions return `NULL`, so a caller that expects a structure or a floating-point result gets an undefined value.
The Swift names, the Swift classes and the 8 instance variable offsets (`OBJC_IVAR_$_...`, of `SGEventSuggestionBase` and `SGFoundInSuggestionGuardedData`) of the `.tbd` are not provided. Neither is `SGUISuggestedEventDayViewAppearanceDelegate`: its superclass is in CalendarUI, which every user of this framework would then load too. None of the apps that were checked imports one of these names.
`SGSuggestionEventTrailingComparator` was a block in the guest. Here it is a block that returns zero, which says that two events are equal (GUESS). `_suggestionViewControllerPresenter` was a null pointer in the guest, as it is here.
`dispatchInContext` may be meant to run a block; this stub runs nothing.
The subclasses of `NSView`, `NSViewController`, `NSImageRep` and `NSValueTransformer` inherit the working methods of those classes; calls to these are not logged.
