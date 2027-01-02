# MailUI.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 179 `NSString` constants, 13 other symbols, and minimal catch-all forwarding for 63 classes only, not MailUI functionality.

The guest probes below loaded the MailUI of the macOS 26.6.2 (25G83) dyld shared cache in a Darling guest and read exported symbols by name; the superclasses and sizes of the classes come from the Objective-C runtime. They were not repeated on another version of macOS.

| Fact | Rung | Source |
|---|---|---|
| Framework name `MailUI` | Rung 5 | The SDK's `MailUI.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | Rung 5 | The install name in the SDK's `MailUI.tbd` |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime, `NSObject`), `Foundation` (`NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`), `AppKit` (superclasses `NSControl`, `NSMenuItem`, `NSTableCellView`, `NSTableRowView`, `NSTextField`, `NSTokenAttachmentCell`, `NSView`, `NSViewController`, `NSWindowController`), `MailSupport` (superclass `MSAttachmentInfo`), `OnBoardingKit` (superclass `OBTemplateContainerViewController`), `WebKit` (`WKProcessPool`, which gets a category) | Own code | What this stub's source uses |
| Exact 318 exported symbol names (63 classes, 63 metaclasses, 179 `NSString` constants, 13 other symbols, 0 ivars) | Rung 5 | The names in the SDK's `MailUI.tbd`, except those named at the end |
| Values of 178 `NSString` constants | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Text of `MUIMessageListTableCellViewLayoutString` | Own text | A sample for measuring a row, so the exact text does not matter |
| 12 functions without known signature (`EMCategoryTypeForBucket`, `MUIAccessibilityIdentifierForBucket`, `MUIBucketAllowsPriorityMessageDisplay`, `MUIBucketFromEMCategoryType`, `MUILocalizedOnboardingStringPrimaryInformation`, `MUILocalizedStringFromBucket`, `MUIOnboardingTipFromBucket`, `MUIOnboardingTipKeyForTip`, `MUIPlatformTextColorForBucket`, `MUISolariumFeatureEnabled`, `MUIStringFromBucket`, `MUITimeSensitiveImageNameForCategoryType`), returning `NULL` | Rung 4 for the page kind, GUESS for being functions, signatures and results | Darling guest black-box runtime probe: executable page |
| `MUICGRectFromNSDictionary` returns an empty rectangle | Rung 4 for the page kind, GUESS for the signature (by the name) and the result | Darling guest black-box runtime probe: executable page |
| Direct superclass `NSObject` of 39 classes; `MSAttachmentInfo` of 1; `MUIMessageListTableCellView` of 1; `MUIResultSuggestion` of 3; `MUIRichMessageCellBase` of 2; `MUISearchAtomSuggestion` of 2; `MUISearchSuggestion` of 3; `NSControl` of 1; `NSMenuItem` of 1; `NSTableCellView` of 1; `NSTableRowView` of 1; `NSTextField` of 1; `NSTokenAttachmentCell` of 1; `NSView` of 3; `NSViewController` of 1; `NSWindowController` of 1; `OBTemplateContainerViewController` of 1 (`include/MailUI/MailUI.h` declares which) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`8` to `1232` bytes across the 63 classes; 51 classes exceed `8` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| `-[MUICollectionView _tryToEncapsulateSubtreeLayout]` returns `YES` | Rung 4 for the message, GUESS for the `BOOL` and its meaning | Mail sent it in a Darling guest and raised an exception, which names the layout of this view, when it got zero. With `YES` Mail went on. Whether that is true of the subviews that Mail adds is not checked |
| `+[MUIFlagIconFactory iconForFlag:]` returns the system symbol `flag` | Rung 4 for the message, the number and the image, GUESS for the picture | Mail sent it in a Darling guest with the number 1, and an `NSImage` returned by a probe was shown on the flag button of the toolbar. What the number means is not known, so every number gets the same picture |
| `gray`, `purple`, `blue`, `green`, `yellow`, `orange` and `red` of a `MUIFlagIconFactory` return the flag symbol in the system color of that name | Rung 4 for the names, GUESS for the pictures | The names are from the exception text of our own class in a Darling guest run without the shared cache on 2027-01-01. The pictures are our choice. |
| `+[WKProcessPool mui_processPool]` returns one shared pool, `+[WKProcessPool mui_remoteContentProxySchemePrefix]` an own text | Rung 4 for the names, GUESS for the results | Messages that Mail sends in a Darling guest; the results are inferred from the names |
| `+[MUIWKWebViewConfigurationManager sharedInstance]` / `appendCommonStyles:`, `+[MUIiCloudMailCleanupService isFeatureAvailable]`, `+[MUIRichTableRowView reusableIdentifier]`, and `+[MUIRichMessageCellBase reusableIdentifier]` (inherited by `RichMessageCellView` and `RichMessageChildCellView`) | Rung 4 for the messages, GUESS for the implementations | Mail sent them during startup and compose in a Darling guest; shared instance, no-op style appender, `NO` feature availability, and `NSStringFromClass(self)` reuse identifiers are our own implementation |
| `+[NSColor quotingColorList]` and `-[NSColor cssColorString]` in `MailUIAppKit.m` | Rung 4 for the messages, GUESS for the values and formatting | Mail sent them while styling a compose web view in a Darling guest; three sRGB quoting colors (matching `kQuotingColorListExpectedCount = 3`) and standard CSS `rgb()`/`rgba()` formatting are our own implementation |
| Forwarding-stub behavior: an unknown method is logged and leaves zero in the integer result register, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars, properties, protocols, or methods beyond forwarding, the helpers above, and `MailUIAppKit.m` additions are fabricated.
The guest probe saw 6 of the classes conform to `NSCopying`, `NSCoding` or `NSSecureCoding` (`MUIOriginalMessageInfo`, `MUISearchSuggestion`, `MUISearchSuggestionCategory`, `MUITokenAddress`, `MUIWebAttachment`, `MUIWebDocument`); in this stub they do not.
Results in other places are not set: a floating-point result or an `NSRect` on arm64, which come back in floating-point registers, and a structure returned in memory, such as an `NSRect` on x86_64.
Internal layout, properties, protocols, methods of all 63 classes (except the helpers above), and the meaning of the 13 other symbols remain unknown. The other functions return `NULL`, so a caller that expects a structure or a floating-point result gets an undefined value.
The stub has the Objective-C and C names that the Mail app imports, not the rest of the `.tbd`. `MFImageGlyphComposePlainText` and `MFImageGlyphComposeRichText` are not in the `.tbd`; their names come from the imports of the app, and the guest had them.

## Swift API

| Fact | Rung | Source |
|---|---|---|
| Names and signatures of the 195 Swift symbols that the Mail app imports | Rung 5 | The imports of the app, demangled; all but nine are also in the SDK's `MailUI.tbd`. The nine are seven errors of `AppIntentError` and the two symbols of `performCategoryChangeAction` of `BucketsViewControllerDelegate` |
| `isNilOrEmpty`, `capitalizedIfDesirable`, `toString`, `htmlString`, and the empty query of an empty builder | Rung 4 | A guest probe called the functions with made-up input; it recorded only nil or not, lengths, and whether a text came back unchanged |
| Texts of redacted strings and of queries | Own text | The queries use the documented syntax of metadata queries |
| Titles, headings and labels | Own text | A person can see them |
| Three protocols are bound to classes | Rung 4 | A guest probe printed the size of their types: 16 bytes, not 40 |
| `final` classes, and methods in extensions | Rung 5 | The `.tbd` has no dispatch thunks for them, and Mail calls the methods directly |
| Linked libraries: the Swift overlays that the code imports, `AppIntents`, `CoreGraphics`, `CoreLocation`, `CoreSpotlight`, `EmailCore`, `EmailDaemon`, `EmailFoundation` | Own code | What the Swift source uses |
| Superclass `NSObject` of `CatchUpFeedbackController` and `MUILastSeenBucketHelper` | GUESS | Inferred from which symbols of the classes the `.tbd` has |
| The name shown for a person is the title of its `displayRepresentation`; the message and the unique part of a text are those of `MailMessageEntityID`, and other text is both | GUESS | Inferred from the names |
| A search item whose identifier is not an entity's: the identifier is the message, the unique part is empty, and the protection is the one that EmailDaemon takes for an unknown number. Such an identifier with `%` in it cannot be read back from the encoded form | Own choice | EmailDaemon's `PROVENANCE.md` has the format |
| A search item has no sender and no recipients, no message is found, and an address cannot be read | Darling's own behavior | The classes behind them are stubs or have no such fields |
| Raw types of the enumerations, further requirements of the protocols, the general errors behind Mail's errors | GUESS | |

## Additions to AppKit classes

`src/MailUIAppKit.m` adds the methods that programs send to `NSFont`, `NSColor`, `NSImage` and `NSView` and that AppKit does not have. The entries below were observed on macOS 26 on a hosted Mac: `respondsToSelector:` for each name after loading one framework at a time (only MailUI answers), the type encoding of each method, and calls to it. No method was listed and no binary was read. Point sizes, weights, traits, color components and constraints are numbers; font names were not recorded. Those additions are tested in `tests/src/mailui_appkit.m`; `quotingColorList` and `cssColorString` (listed in the main table above as `GUESS`) are tested in `tests/src/mailui.m`.

| Fact | Rung | Source |
|---|---|---|
| The six fonts: the subheadline and body text styles with or without bold, and the system font | Rung 4 | `isEqual:` against public fonts |
| `messageListSenderFont` is the bold body font | GUESS | Same size, weight, traits and line height, but not equal to it |
| Components of `mailTertiaryLabelVibrantColor` in four appearances | Rung 4 | Conversion to sRGB; Increase Contrast was not set |
| `mf_imageWithSystemSymbolName:` is the public symbol image; the hint font gives point size and weight, the hint scale gives the scale, -1 none (public AppKit ends the process for a scale of 0) | Rung 4 | Sizes and `symbolConfiguration` against public configurations |
| Apple returns one image object for the same name; here each call makes one | Difference | |
| Hint scales 0 and above 3 end Apple's process; here they leave the scale unset | Difference | |
| `mf_pinToView:` returns nothing and adds four equal edge constraints; it raises for a nil or unrelated view | Rung 4 | The constraints of both views and of the superview |

Messages that stock Mail sends at start (Rung 4 for the messages):

- `-[NSColor cssColorStringForAppearance:]` is `cssColorString` with the appearance as the drawing appearance: GUESS.
- Stubs that log that they are not implemented, GUESS for the types and results: the factories of `MUISearchResultsSuggester` (links and documents), `MUISearchRecentSuggester` and `MUISearchRankedSuggester` return a new object that suggests nothing. `+[MUIRichMessageCellBase _calculateRowHeightUsingTextField:]` returns only the height of the text field, not that of a row.

## Messages of a compose window

In a run of stock Mail that loaded nothing from the shared cache, on 2027-01-01, Mail sent these while it made a compose window (Rung 4 for the messages). The types and values are GUESS.

- `MUIAddressField` keeps what `setAddresses:` sets (an array), and `addresses` and `isEmpty` answer from it. It shows nothing of it.
- Left to the forwarder, which logs them and answers zero: `setTokenAddressDelegate:`, `setStyle:`, `setDelegate:`, `setAddressChangeDelegate:`, `setSenderAddressHandler:`, `tokenField`, `setAccountIdentifier:`, `setSenderAddress:` and `setSenderDomain:` of `MUIAddressField`, and `selectionIndexes` of `MUICollectionView`.
