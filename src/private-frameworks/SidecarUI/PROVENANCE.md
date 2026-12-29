# SidecarUI.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not Apple Sidecar UI semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework name `SidecarUI` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Exact 11 exported symbol names (4 Objective-C classes, 4 metaclasses, 1 notification string constant, 2 globals, 0 ivars) | Rung 5 | Exported symbol names only |
| Direct superclasses: `SidecarAlertController : NSWindowController`, `SidecarDisplayMenuController : NSObject`, `SidecarMenuController : NSObject`, `SidecarPopover : NSPopover` | Rung 4 | Darling guest black-box runtime probe |
| Observed LP64 `instanceSize` values (`176`, `104`, `56`, `192`) | Rung 4 | Darling guest black-box runtime probe (reference note only; not padded or mimicked) |
| `SidecarDisplayMenuControllerMenuItemsChangedNotification` value `"SidecarDisplayMenuControllerMenuItemsChangedNotification"` | Rung 4 | Darling guest black-box runtime probe |
| Presence of `_SidecarLocalizedWirelessString` and `_SidecarRequestFromRepresentedObject` | Rung 4 / Rung 5 | Exported symbol names and Darling guest black-box runtime probe |
| Minimal `GUESS` C stubs returning `NULL` with zero side effects for `_SidecarLocalizedWirelessString` and `_SidecarRequestFromRepresentedObject` | GUESS | True kind (function vs. data global), parameter types, return types, and behavior unknown |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`), `CoreFoundation` (the class of constant strings; linked implicitly through the re-export in `Foundation`), `AppKit` (superclasses `NSWindowController` and `NSPopover`) | Own code | What this stub's source uses, with the superclasses from the guest probe |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:`, `errno` saved/restored across `forwardInvocation:`) | Rung 6 | Darling repository convention |

No ivars, properties, protocols, or unverified methods are fabricated.
Trigger conditions and `userInfo` contents for `SidecarDisplayMenuControllerMenuItemsChangedNotification` remain unknown (`GUESS`).
