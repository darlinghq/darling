# CoreRecents.framework Clean-Room Provenance

Minimal Darling LP64 forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 53 `NSString` constants, 2 non-string placeholder globals, 11 presence-only placeholder globals, and `<darling-stub-forwarding.h>` forwarding only, not CoreRecents functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `CoreRecents` | Rung 4 | Loaded by its path in the Darling guest probe |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`) | Own code | What this stub's source uses |
| Exact 98 exported symbol names (53 `NSString` constants, 2 non-string objects, 11 presence-only globals, 16 classes, 16 metaclasses, 0 ivars) | Rung 5 | Exported symbol names only |
| Values of 53 `NSString` constants (including duplicate string literals across distinct exported slots) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Non-NSString classification (`__NSGlobalBlock__`) of `sCRRecentRecentIdentifier` and `sCRRecentSyncKeyDict` | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Placeholder `NULL` data definitions for `sCRRecentRecentIdentifier` and `sCRRecentSyncKeyDict` | GUESS | Block signatures and behaviors unknown |
| Types, constness, and placeholder `NULL` values of 11 presence-only globals (`CRIsInternalDevice`, 8 `CRRecentWeight*` symbols, `kCRRecentContactMaxDateEvents`, `sCRSQLite3MPrintTransform`) | GUESS | Presence observed in Darling guest black-box runtime probe (not dereferenced) |
| Direct superclasses of all 16 classes (12 `NSObject` subclasses; 4 intra-framework `CRSearchPredicate` subclasses: `_CRAndConjunctionPredicate`, `_CRMatchTextPredicate`, `_CROrConjunctionPredicate`, `_CRSearchCollectionPredicate`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`8` to `136` bytes across the 16 classes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub) |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of all 16 classes remain unknown.
