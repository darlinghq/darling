# ExchangeSyncExpress.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not macOS Exchange sync semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework name `ExchangeSyncExpress` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`), `CoreFoundation` (the class of constant strings) | Own code | What this stub's source uses |
| 36 exported symbol names (11 classes, 11 metaclasses, 10 string constants, 1 non-ObjC constant, 1 C function, 2 version symbols; 0 `_OBJC_IVAR_$_*`) | Rung 5 | Exported symbol names only |
| Direct superclass `NSObject` for all 11 classes and exact UTF-8 values of 10 `NSString * const` exports | Rung 4 | Clean-room guest probe (`G-batch3-consts`, Order `04z`) |
| `ExchangeSyncDaemonShutdownRequestNoteName` (`const char *const`), `ESECalendarAvailabilityTypeAsString` (`NULL`, errno-preserving `stderr` stub), version symbol values | GUESS | Probe reported `NON_OBJC_OR_FAULT` for note name; exact types/values unknown |
| Forwarding-stub behaviour (`DarlingStubMethodSignature` / `DarlingStubForwardInvocation`, MRC) | Rung 6 | Darling contract (`src/include/darling-stub-forwarding.h`) |

Zero ivars, properties, or selectors beyond forwarding are fabricated.
