# EmailCore.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 237 `NSString` constants, 26 other symbols, and minimal catch-all forwarding for 102 classes only, not EmailCore functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `EmailCore` | Rung 5 | The SDK's `EmailCore.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | Rung 5 | The install name in the SDK's `EmailCore.tbd` |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime, `NSObject`), `Foundation` (`NSString`, `NSInvocation`, superclass `NSFormatter`, and the class of constant strings through its re-export of `CoreFoundation`), `EmailFoundation` (superclass `EFStringHash`) | Own code | What this stub's source uses |
| Exact 467 exported symbol names (102 classes, 102 metaclasses, 237 `NSString` constants, 26 other symbols, 0 ivars) | Rung 5 | The names in the SDK's `EmailCore.tbd`, except those named at the end |
| Values of 237 `NSString` constants | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| 24 functions without known signature (`ECAllowNetworkActivityButLog`, `ECAssertNetworkActivityAllowed`, `ECBeginDisallowingNetworkActivity`, `ECBytesInEncodingCanBeConcatenated`, `ECConvertCharacterSetNameToEncoding`, `ECConvertEncodingToCharacterSetName`, `ECEncodingIsASCIISuperset`, `ECEndDisallowingNetworkActivity`, `ECFindHTMLEntity`, `ECGetNextHeaderFromData`, `ECGetNextHeaderFromDataInRange`, `ECNSStringFromMailboxMailboxType`, `ECNetworkAllowedLog`, `ECPrettyDescriptionFromMailboxType`, `ECSMIMELog`, `_ECBeginAllowingMainThreadNetworking`, `_ECEndAllowingMainThreadNetworking`, `_ECIsNetworkActivityAllowed`, `_ef_log_ECCMSEncoder`, `_ef_log_ECDKIMCryptoUtil`, `_ef_log_ECDKIMVerifier`, `_ef_log_ECHeaderAuthenticationResults`, `_ef_log_ECMessageBodyParser`, `_ef_log_ECTagValueList`), returning `NULL` | Rung 4 for the page kind, GUESS for being functions, signatures and results | Darling guest black-box runtime probe: executable page |
| 2 constants (`ECDefaultNumberOfDaysToKeepJunk`, `ECDefaultNumberOfDaysToKeepTrash`), data in `__TEXT,__const` with the bytes of macOS | Measured for the section and the bytes; the C type is inferred from the size up to the next export and the value; arm64 not measured | macOS 26.7.3 (x86_64): `dlsym`, the section of the address, the value read, and the offsets of `dyld_info -exports` |
| Direct superclass `NSObject` of 65 classes; `ECAccount` of 4; `ECAuthScheme` of 10; `ECLocalActionReplayer` of 5; `ECLocalMessageAction` of 5; `ECLocalMessageActionResults` of 2; `ECMessageBodyElement` of 1; `ECMessageBodyParser` of 1; `ECMessageBodyParserObject` of 2; `ECMessageBodySubparser` of 1; `ECTransferActionReplayer` of 1; `EFStringHash` of 1; `NSFormatter` of 2; `_ECParsedHTMLNode` of 2 (`include/EmailCore/EmailCore.h` declares which) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`8` to `176` bytes across the 102 classes; 76 classes exceed `8` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
The guest probe saw 9 of the classes conform to `NSCopying`, `NSMutableCopying`, `NSCoding` or `NSSecureCoding` (`ECEmailAddress`, `ECEmailAddressComponents`, `ECLocalMessageActionID`, `ECMessageFlagChange`, `ECMessageFlags`, `ECSecureMIMETrustEvaluation`, `ECServerMessage`, `ECSubject`, `ECTransferMessageActionItem`); in this stub they do not.
Internal layout, properties, protocols, methods of all 102 classes, and the meaning of the 26 other symbols remain unknown. The functions return `NULL`, so a caller that expects a structure or a floating-point result gets an undefined value.
Left out: the 23 instance variable offsets and the 17 Swift names of the `.tbd`.
