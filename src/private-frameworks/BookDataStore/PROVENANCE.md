# BookDataStore Provenance

Clean-room Wave 1 implementation of `BookDataStore.framework` (`/System/Library/PrivateFrameworks/BookDataStore.framework`), covering 296/299 target exports (39 ObjC classes + 21 C symbols + 236 Swift symbols; 3 conformance descriptors referencing unmerged `BookFoundation.Notificationable` are deferred to a follow-up wave).

## Sources
- Symbol names, class names, protocol conformances (`Coherence.CRStruct_Base`, `InternalSwiftProtobuf.Message`, `Swift.CustomStringConvertible`, `Swift.Equatable`), and initializer signatures derived solely from dynamic import tables (Rung 5 demand analysis).
- `Foundation`, `os` (`OSLog`), `Coherence` (`CRStruct_0`, `CRStruct_Base`, `CRContext`), and `InternalSwiftProtobuf` (`Message`, `Enum`, `Google_Protobuf_Timestamp`) behavior follows public Apple/Swift and Darling open-source documentation (Rung 3).
- No proprietary binaries, SDK headers, or `.swiftinterface` files were disassembled, decompiled, or copied.
- Inferred behaviors and wire field numbers are marked with `GUESS:` comments in source files.
