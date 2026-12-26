# CloudKitCode.framework Clean-Room Provenance

Swift extensions of two CloudKit operations. Measured on macOS 26.7.3 with public runtime API on hosted runners:
[run 51964334517](https://github.com/cristim/darling/actions/runs/51964334517),
[run 51964829288](https://github.com/cristim/darling/actions/runs/51964829288).

| Fact | Status |
|---|---|
| Private framework, loaded from `/System/Library/PrivateFrameworks` | measured |
| The three exported symbols (two result block setters, one initializer) resolve in it | measured |
| `CKSerializeRecordModificationsOperation` and `CKDeserializeRecordModificationsOperation` are `CKDatabaseOperation` subclasses in CloudKit | measured |
| Their initializers, data properties and completion block property names | measured |
| Completion block signatures: `(NSData, NSError)` and `(NSArray, NSArray, NSError)` | inferred |
| A result block is delivered through the completion block of the same operation | inferred |
| Errors are `CKErrorDomain` errors (invalid arguments for bad data) | inferred |
| Dylib versions `1.0.0` | guess |

Gaps: starting either operation crashes on the hosted Mac, so Apple's data format, errors and block behavior are
unknown. Darling's data is its own keyed archive and is not interchangeable with Apple's. The result block getters
are not exported.
