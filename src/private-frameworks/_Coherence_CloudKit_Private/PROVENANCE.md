# _Coherence_CloudKit_Private Provenance

Clean-room implementation of `_Coherence_CloudKit_Private.framework` (`/System/Library/PrivateFrameworks/_Coherence_CloudKit_Private.framework`), covering 5/5 target Swift exports (`CRCKMergeable.init(crdt:context:)`, `CRCKMergeable.crdt`, metadata/nominal descriptors, and `CRCKMergeable: CloudKitCode.CKMergeable` conformance).

## Sources
- Symbol names and protocol conformance (`CloudKitCode.CKMergeable`) derived solely from dynamic import tables (Rung 5 demand analysis).
- Serialization and merge integration builds on Darling's merged `Coherence` (`CRDT`, `CRContext`) and `CloudKit`/`CloudKitCode` (`CKMergeable`, `CKMergeableDelta`, `CKMergeableRecordValue`) frameworks.
- No proprietary binaries, SDK headers, or `.swiftinterface` files were disassembled, decompiled, or copied.
- Inferred behaviors are marked with `GUESS:` comments in source files.
