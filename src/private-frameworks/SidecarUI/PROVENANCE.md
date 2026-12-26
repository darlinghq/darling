# SidecarUI.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 384.1.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not Apple Sidecar UI semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework identity `SidecarUI.framework`, `LC_ID_DYLIB` `compatibility_version 1.0.0`, `current_version 384.1.0` | Rung 5 | Static Mach-O metadata |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Exact 11 exported symbol names (4 Objective-C classes, 4 metaclasses, 1 notification string constant, 2 globals, 0 ivars) | Rung 5 | Static Mach-O export list (names only) |
| Direct superclasses: `SidecarAlertController : NSWindowController`, `SidecarDisplayMenuController : NSObject`, `SidecarMenuController : NSObject`, `SidecarPopover : NSPopover` | Rung 4 | Darling guest black-box runtime probe |
| Observed LP64 `instanceSize` values (`176`, `104`, `56`, `192`) | Rung 4 | Darling guest black-box runtime probe (reference note only; not padded or mimicked) |
| `SidecarDisplayMenuControllerMenuItemsChangedNotification` value `"SidecarDisplayMenuControllerMenuItemsChangedNotification"` | Rung 4 | Darling guest black-box runtime probe |
| Presence of `_SidecarLocalizedWirelessString` and `_SidecarRequestFromRepresentedObject` | Rung 4 / Rung 5 | Static Mach-O export list and Darling guest black-box runtime probe |
| Minimal `GUESS` C stubs returning `NULL` with zero side effects for `_SidecarLocalizedWirelessString` and `_SidecarRequestFromRepresentedObject` | GUESS | True kind (function vs. data global), parameter types, return types, and behavior unknown |
| Minimal `LC_LOAD_DYLIB` set: `libSystem.B.dylib`, `libobjc.A.dylib`, `Foundation.framework`, `CoreFoundation.framework`, `AppKit.framework` | Rung 5 / Rung 6 | `AppKit.framework` provides observed superclasses; `CoreFoundation.framework` is recorded implicitly via `Foundation.framework` re-export for `___CFConstantStringClassReference` and `_OBJC_CLASS_$_NSMethodSignature`; baseline runtime libs required to link |
| Omitted `ApplicationServices.framework`, `Carbon.framework`, `CoreGraphics.framework`, `CoreServices.framework`, `CoreUtils.framework`, `IconServices.framework`, `SidecarCore.framework`, `UniformTypeIdentifiers.framework`, `libMobileGestalt.dylib` | Rung 5 / GUESS | Listed in static metadata; omitted as unneeded for minimal stub |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:`, `errno` saved/restored across `forwardInvocation:`) | Rung 6 | Darling repository convention |

No ivars, properties, protocols, or unverified methods are fabricated.
Trigger conditions and `userInfo` contents for `SidecarDisplayMenuControllerMenuItemsChangedNotification` remain unknown (`GUESS`).
