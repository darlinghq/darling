# Coherence.framework provenance

There is no public documentation. The install path and Swift type, protocol, property, method, enum case, and conformance signatures come from the load commands and import records of applications that link `/System/Library/PrivateFrameworks/Coherence.framework`. No Apple binary was inspected.

| Fact | Status |
|---|---|
| Install path (`/System/Library/PrivateFrameworks/Coherence.framework`) | observed from application load commands |
| Swift type, protocol, property, method, enum case, and conformance signatures (`CRCodable`, `CRCodableVersion`, `CRType`, `CRMergeable`, `PartialCRDT`, `CRDT`, `CRValue`, `CRBuiltInComparable`, `CRContext`, `CREncoder`/`CRDecoder`, `CRKeyPath`, `AnyCRValue`, `AnyCRDT`, `CRExtensible`, `CRCodingKey`, `IntCaseIterable`, `CRValueStruct`, `CRExtendableValueStruct`, `CRDefaultStateRepresentable`, `CRRegister`, `CRMaxRegister`, `CRSet`, `CROrderedSet`, `CRDictionary`, `CROrderedDictionary`, `CursorRange`, `CRAttributedString`, `Capsule`, `Ref`, `CRStruct_Base`/`CRStruct_Base_1`..`7`, `CRStruct_0`..`7`, `CRStructMergeableDelta_1`..`7`) | demangled from application import records |
| Library evolution (`-enable-library-evolution`) | inferred from dispatch thunk (`Tj`), property descriptor (`vpMV`), and resilient enum case constructor (`FWC`) symbols |
| In-memory deterministic CRDT merge, delta, undo, reference traversal, observable difference, and JSON/binary serialization semantics | guess |
| Dylib versions `1.0.0`, 64-bit only | guess |
| Serialized layout of attributed strings (text and attribute runs) and of a capsule's `Ref` values is this implementation's own, not compatible with data written by macOS | guess |
