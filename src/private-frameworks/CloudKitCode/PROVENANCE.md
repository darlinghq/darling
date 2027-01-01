# CloudKitCode.framework Clean-Room Provenance

Swift extensions of CloudKit record modification operations and mergeable record values.
Record modification operation facts were measured on macOS 26.7.3 with public runtime API on hosted runners:
[run 51964334517](https://github.com/cristim/darling/actions/runs/51964334517),
[run 51964829288](https://github.com/cristim/darling/actions/runs/51964829288).

| Fact | Status |
|---|---|
| Private framework, loaded from `/System/Library/PrivateFrameworks` | measured |
| The three record-modification symbols (two result block setters, one initializer) resolve in it | measured |
| `CKSerializeRecordModificationsOperation` and `CKDeserializeRecordModificationsOperation` are `CKDatabaseOperation` subclasses in CloudKit | measured |
| Their initializers, data properties and completion block property names | measured |
| Completion block signatures: `(NSData, NSError)` and `(NSArray, NSArray, NSError)` | inferred |
| A result block is delivered through the completion block of the same operation | inferred |
| Errors are `CKErrorDomain` errors (invalid arguments for bad data) | inferred |
| `CloudKitCode.CKMergeable` protocol name and `CKMergeable.merge(_: CKMergeableRecordValue) throws` / `CKMergeableRecordValue.addDeltasToSave(from: any CKMergeable) throws` signatures | measured (import symbol names) |
| `CKMergeableRecordValue` is an Objective-C class in `CloudKit` usable as a `CKRecordValue` (`CKRecordValueProtocol` conformance lives in `CloudKitCode` until `darling-swift` can reference `CKMergeableRecordValue.h`) | inferred |
| `CKMergeableDelta` class, `CKMergeableRecordValue` storage properties, and `CKMergeable` protocol requirements (`mergeableDeltas()`, `merge(deltas:)`) | guess |
| Dylib versions `1.0.0` | guess |

Gaps: starting either modification operation crashes on the hosted Mac, so Apple's data format, errors and block
behavior are unknown. Darling's data is its own keyed archive and is not interchangeable with Apple's. The result
block getters are not exported. Apple's private `CKMergeable` protocol requirements and `CKMergeableDelta` /
`CKMergeableRecordValue` internal storage are undocumented, so Darling provides a self-consistent local delta
container and merge/save round-trip.
