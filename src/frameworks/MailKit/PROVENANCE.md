# MailKit.framework Clean-Room Provenance

Minimal LP64 Darling implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 13 `NSString` constants, 1 other symbol, catch-all forwarding for 30 classes, and clean-room implementations of `MEExtensionManager` reload handlers and compose model/session classes.

| Fact | Rung | Source |
|---|---|---|
| Framework name `MailKit` | Rung 5 | The SDK's `MailKit.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | Rung 5 | The install name in the SDK's `MailKit.tbd` |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime, `NSObject`), `Foundation` (`NSString`, `NSInvocation`, superclass `NSExtensionContext`, and the class of constant strings through its re-export of `CoreFoundation`), `AppKit` (superclass `NSViewController`), `EmailAddressing` (the address rules of `MEEmailAddress`) | Own code | What this stub's source uses |
| Exact 74 exported symbol names (30 classes, 30 metaclasses, 13 `NSString` constants, 1 other symbol, 0 ivars) | Rung 5 | All names in the SDK's `MailKit.tbd` |
| Values of 13 `NSString` constants | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| 1 function without known signature (`MEMailExtensionsLog`), returning `NULL` | Rung 4 for the page kind, GUESS for being a function, signature and result | Darling guest black-box runtime probe: executable page |
| Direct superclass `NSObject` of 27 classes; `NSExtensionContext` of 2; `NSViewController` of 1 (`include/MailKit/MailKit.h` declares which) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`8` to `160` bytes across the 30 classes; 29 classes exceed `8` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars are added; per-instance state for the implemented model classes is stored via Objective-C associated objects.
The guest probe saw 19 of the classes conform to `NSCopying`, `NSMutableCopying`, `NSCoding` or `NSSecureCoding` (`MEAddressAnnotation`, `MEComposeContext`, `MEComposeSession`, `MEDecodeContext`, `MEDecodedMessage`, `MEDecodedMessageBanner`, `MEEmailAddress`, `MEEncodedOutgoingMessage`, `MEMessage`, `MEMessageAction`, `MEMessageActionDecision`, `MEMessageActionDestination`, `MEMessageActionFlagChange`, `MEMessageEncodingResult`, `MEMessageRecipients`, `MEMessageSecurityInformation`, `MEMessageSenderMetadata`, `MEMessageSigner`, `MEOutgoingMessageEncodingStatus`); of those, only `MEEmailAddress` declares `NSCopying` here.
Apple documents much of the public API of this framework (<https://developer.apple.com/documentation/mailkit>). Implemented methods cover:
- `MEExtensionManager` reload methods (Rung 5 public API; asynchronous `NSFeatureUnsupportedError` choice is `GUESS`).
- `MEEmailAddress` (`initWithRawString:`, `rawString`, `addressString`, `NSCopying`: Rung 5 public API; RFC 5322 extraction rules and `rawString`-based `isEqual:`/`hash` are `GUESS`). A string that is not exactly one address keeps its `rawString` and has a `nil` `addressString`; what may stand around the address is decided by `EmailAddressing`, as for `-[NSString emailAddressValue]` (GUESS).
- `MEMessageRecipients` (`initWithStringsTo:cc:bcc:replyTo:`: Rung 4 Darling guest observation of Mail compose; `to`/`cc`/`bcc`/`replyTo` accessors and array conversion are `GUESS`).
- `MEAppExtensionsController` (`sharedInstance`, `hasSecurityExtensionsEnabled`: Rung 4 selectors from Mail compose; `DarlingStubSharedObject` singleton lifetime and returning `NO` when Darling has no Mail extensions are `GUESS`).
- `MEMessage`, `MEComposeContext`, `MEComposeSession` (documented public accessors: Rung 5 public API; `initWithState:encryptionState:signatureState:subject:recipients:from:dataSent:dateReceived:headers:rawData:senderMetadata:`, `initWithAction:originalMessage:shouldSign:isSigned:shouldEncrypt:isEncrypted:`, and `initWithSessionID:composeContext:mailMessage:` selectors: Rung 4 Darling guest observation of Mail compose; associated-object storage, `recipients`/`signatureState`/`senderMetadata` accessors, `nil` defaults for bare/nil `subject`/`fromAddress`/`sessionID`, `from:` accepting `NSString` or `MEEmailAddress`, and `[to, cc, bcc]` order of `allRecipientAddresses` are `GUESS`).
- `MEComposeExtensionsHelper` (`initWithComposeSession:extensionsController:iconReloader:`) and `MESecureMessageCompositionHandler` (`initWithSMIMEImplementation:extensionsController:`): Rung 4 Darling guest observation of Mail compose; stored collaborator accessors are `GUESS`.

The internal layout of all 30 classes and the meaning of the other symbol remain unknown. The function returns `NULL`, so a caller that expects a structure or a floating-point result gets an undefined value.

- Stub that logs that it is not implemented: `-[MEAppExtensionsController registerMailAppExtensionsObserver:capabilities:includeDisabled:completion:]` returns `nil` and calls the completion once, later, with an `NSError` where its signature takes one and zero elsewhere (`darling-stub-completion.h`) (Rung 4 for the message, GUESS for the types and the result).
- `-[MEMessageRecipients allRecipients]` is To, Cc and Bcc in that order, without Reply-To (Rung 4 for the message, sent while Mail made a compose window on 2027-01-01; GUESS for the result).
