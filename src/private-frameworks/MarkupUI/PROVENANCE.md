# MarkupUI.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not markup annotation editing, PDF rendering, or image manipulation.

| Fact | Rung | Source |
|---|---|---|
| Framework name `MarkupUI` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`), `AppKit` (superclass `NSViewController`), `PDFKit` (superclass `PDFView`), `ImageKit` (superclass `IKImageView2`) | Own code | What this stub's source uses, with the superclasses from the guest probe |
| Exact 16 exported symbol names (7 Objective-C classes, 7 metaclasses, 2 stub globals `MUCropToolEnabled` and `MUEncryptPrivateMetadata`, 0 ivars) | Rung 5 | Exported symbol names only |
| Kinds, signatures, and behavior of `MUCropToolEnabled` and `MUEncryptPrivateMetadata` (stubs returning `NULL`) | GUESS | Presence observed in Darling guest black-box probe (not dereferenced or called) |
| Direct superclasses (`NSObject` for `MUCGPDFAnnotationAdaptor`, `MUImageDownsamplingUtilities`, `MUImageReader`; `NSViewController` for `MUContentViewController`, `MarkupViewController`; `IKImageView2` for `MUImageView`; `PDFView` for `MUPDFViewBase`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` (`MUCGPDFAnnotationAdaptor`: `8`, `MUContentViewController`: `176`, `MUImageDownsamplingUtilities`: `8`, `MUImageReader`: `8`, `MUImageView`: `672`, `MUPDFViewBase`: `624`, `MarkupViewController`: `288`) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub) |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of all 7 classes remain unknown.
