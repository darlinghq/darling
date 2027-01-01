# CalendarDraw.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 0 `NSString` constants, 12 other symbols, and minimal catch-all forwarding for 10 classes only, not CalendarDraw functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `CalendarDraw` | Rung 5 | The SDK's `CalendarDraw.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | Rung 5 | The install name in the SDK's `CalendarDraw.tbd` |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime, `NSObject`), `Foundation` (`NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`) | Own code | What this stub's source uses |
| Exact 32 exported symbol names (10 classes, 10 metaclasses, 0 `NSString` constants, 12 other symbols, 0 ivars) | Rung 5 | The names in the SDK's `CalendarDraw.tbd`, except those named at the end |
| 11 functions without known signature (`CalCGColorConvertToRGBCopy`, `CalCGColorSpaceGetRGB`, `CalUICurrentContext`, `CalUIImageScaleForUserRect`, `CalUIUseiPadStyle`, `CalendarTileGetTentativeDotColor`, `CalendarUIBundle`, `CreateBackgroundImage`, `CreateCalendarDotImageInContext`, `GetRGBAComponents`, `colorNeedsTransform`), returning `NULL` | Rung 4 for the page kind, GUESS for being functions, signatures and results | Darling guest black-box runtime probe: executable page |
| Direct superclass `NSObject` of 9 classes; `CalDrawMonthOccurrence` derives from `CalDrawOccurrence` | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`8` to `240` bytes across the 10 classes; 6 classes exceed `8` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
The guest probe saw some of the classes conform to `NSCopying`, `NSCoding` or `NSSecureCoding`; in this stub they do not.
Internal layout, properties, protocols, methods of all 10 classes, and the meaning of the 11 functions without known signature remain unknown. Those functions return `NULL`, so a caller that expects a structure or a floating-point result gets an undefined value.
The 31 instance variable offsets (`OBJC_IVAR_$_...`) of the `.tbd` are not provided. None of the apps that were checked imports one.
`CalUICalendarOccurrenceItemDefaultFontSize`, which Calendar imports, returns 11, the small system font size. Its signature and value are a GUESS from its name: the guest probe crashed when it called the function outside of Calendar.
