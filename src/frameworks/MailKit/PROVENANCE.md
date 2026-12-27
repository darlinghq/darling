# MailKit.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 13 `NSString` constants, 1 other symbol, and minimal catch-all forwarding for 30 classes only, not MailKit functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `MailKit` | Rung 5 | The SDK's `MailKit.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | Rung 5 | The install name in the SDK's `MailKit.tbd` |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime, `NSObject`), `Foundation` (`NSString`, `NSInvocation`, superclass `NSExtensionContext`, and the class of constant strings through its re-export of `CoreFoundation`), `AppKit` (superclass `NSViewController`) | Own code | What this stub's source uses |
| Exact 74 exported symbol names (30 classes, 30 metaclasses, 13 `NSString` constants, 1 other symbol, 0 ivars) | Rung 5 | All names in the SDK's `MailKit.tbd` |
| Values of 13 `NSString` constants | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| 1 function without known signature (`MEMailExtensionsLog`), returning `NULL` | Rung 4 for the page kind, GUESS for being a function, signature and result | Darling guest black-box runtime probe: executable page |
| Direct superclass `NSObject` of 27 classes; `NSExtensionContext` of 2; `NSViewController` of 1 (`include/MailKit/MailKit.h` declares which) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`8` to `160` bytes across the 30 classes; 29 classes exceed `8` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
The guest probe saw 19 of the classes conform to `NSCopying`, `NSMutableCopying`, `NSCoding` or `NSSecureCoding` (`MEAddressAnnotation`, `MEComposeContext`, `MEComposeSession`, `MEDecodeContext`, `MEDecodedMessage`, `MEDecodedMessageBanner`, `MEEmailAddress`, `MEEncodedOutgoingMessage`, `MEMessage`, `MEMessageAction`, `MEMessageActionDecision`, `MEMessageActionDestination`, `MEMessageActionFlagChange`, `MEMessageEncodingResult`, `MEMessageRecipients`, `MEMessageSecurityInformation`, `MEMessageSenderMetadata`, `MEMessageSigner`, `MEOutgoingMessageEncodingStatus`); in this stub they do not.
Apple documents much of the public API of this framework (<https://developer.apple.com/documentation/mailkit>). Of its methods, properties and protocols only the two reload methods of `MEExtensionManager` are implemented: they call the completion handler once, asynchronously, with `NSFeatureUnsupportedError` (our choice; the documentation names no error). The internal layout of all 30 classes and the meaning of the other symbol remain unknown. The function returns `NULL`, so a caller that expects a structure or a floating-point result gets an undefined value.
