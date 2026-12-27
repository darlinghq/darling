# CalendarWeatherKit.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 30 `NSString` constants, and minimal catch-all forwarding for 6 classes only, not CalendarWeatherKit functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `CalendarWeatherKit` | Rung 5 | The SDK's `CalendarWeatherKit.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | Rung 5 | The install name in the SDK's `CalendarWeatherKit.tbd` |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime, `NSObject`), `Foundation` (`NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`) | Own code | What this stub's source uses |
| Exact 42 exported symbol names (6 classes, 6 metaclasses, 30 `NSString` constants, 0 ivars) | Rung 5 | All names in the SDK's `CalendarWeatherKit.tbd` |
| Values of 30 `NSString` constants | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Direct superclass `NSObject` of 4 classes; `WMLocation` derives from `WMObject`, `WMWeatherData` derives from `WMObject` | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`8` to `168` bytes across the 6 classes; 3 classes exceed `8` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
The guest probe saw some of the classes conform to `NSCopying`, `NSCoding` or `NSSecureCoding`; in this stub they do not.
Internal layout, properties, protocols, methods of all 6 classes remain unknown.
