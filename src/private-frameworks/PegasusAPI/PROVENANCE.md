# PegasusAPI.framework provenance

There is no public documentation. Only what Tips imports is here. The names come from its import records and are also
listed in the SDK's `PegasusAPI.tbd`.

| Fact | Status |
|---|---|
| `Apple_Parsec_DeviceExpert_V0alpha_ClientComponent_DeviceExpertResult` is a struct and is `Equatable` | from the imported Swift symbol names |
| `init()` | listed in the `.tbd`, not imported by Tips |
| The fields of the result | stub: none. GUESS, from the names: an Apple search service fills them, which Darling cannot ask |
| All values of the result are equal | follows from having no fields |
| Other names of the `.tbd`, including `Hashable` and the protobuf conformance | missing |
| Dylib versions `1.0.0` | usual in Darling's private frameworks, the `.tbd` gives none |
| 64-bit only | the `.tbd` lists x86_64, arm64 and arm64e |
