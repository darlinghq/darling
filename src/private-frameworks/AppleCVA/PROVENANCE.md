# AppleCVA.framework Clean-Room Provenance

Minimal Darling clean-room stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility for the 218 exported symbols only, not face tracking or computer vision semantics.

| Fact | Rung | Source |
| --- | --- | --- |
| Framework name `AppleCVA` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `CoreFoundation` (the class of constant strings) | Own code | What this stub's source uses |
| 218 unique exported symbol names (0 Objective-C classes/metaclasses/ivars, 0 Swift symbols, 0 C++ mangled symbols) | Rung 5 | Exported symbol names only |
| Exact UTF-8 values of 185 `CONST` exports (12 `kCVAFaceTrackingLiteFilterClientAccessibility_*`, 3 `kCVAFaceTrackingLiteFilter_*`, 127 `kCVAFaceTracking_*`, 43 obfuscated `kCVA_*`) | Rung 4 | Clean-room Darling guest probe (`dlsym` string values) |
| `CONST <name> = "..."` exports are strictly `CFStringRef` / `NSString *` instances read via `UTF8String` | Rung 6 | Probe harness specification |
| 33 unprobed exports (`8` Core, `13` Lite, `7` LiteFilter, `5` LiteFilterClientAccessibility) implemented as pure-C stubs returning `intptr_t` `0` with no logging | GUESS | By elimination from the flat 218-name export list; signatures, parameter counts, and return types are unknown |
| `_CVAFaceTrackingMaximumNumberOfTrackedFaces` symbol kind (function vs. data global) | GUESS | Unprobed; lacks both a verb (`Get`/`Create`/`Copy`/`Set`/`Process`) and a `k` prefix; stubbed as a function returning `0` and must be re-probed if a caller reads it as data |

## Preserved Anomalies

- Apple typo: `_kCVAFaceTracking_DebugInitialBoundingBox` exports `"inital_bounding_box"` (missing second `i`).
- 43 obfuscated `kCVA_<24-char-id>[_<index>]` exports resolve to `"e_*"` strings whose domain meaning is unknown.
- Duplicate string values across distinct exported global symbols:
  - `"e_u"` exported by `_kCVA_tmrLADzZUFnL94QtJ4Eb9fgi` and `_kCVA_wl3RU4qwZ9WJc4CWA4sqfmN4`
  - `"landmarks"` exported by `_kCVAFaceTrackingLiteFilterClientAccessibility_Landmarks` and `_kCVAFaceTracking_GeometryLandmarks`
- Mixed casing preserved verbatim: PascalCase (`"RgbMetadata"`, `"AngleInfoRoll"`, `"FaceID"`, `"Rect"`, `"DetectedFacesArray"`, `"ExposureTime"`, `"LuxLevel"`, `"TotalGain"`), camelCase (`"fittingEnabled"`, and all 12 `kCVAFaceTrackingLiteFilterClientAccessibility_*` values), and snake_case (`"depth_source_smpraw"` with no underscore between `smp` and `raw`).

## Known Stub Risks

- All 33 unprobed stubs return `intptr_t` `0` (`GUESS`) with no side effects and no `stderr`/`os_log`/`stdout` logging. Callers may misinterpret `0` as success (for status-returning APIs), `NULL` (for `Create`/`Copy` APIs), `_kCFRuntimeNotATypeID` (for `GetTypeID` APIs), or API version `0` (for `GetAPIVersion` APIs).
- Architectures are not known from the export names; standard Darling `add_framework` defaults apply.
- No disassembly, decompilation, class dumps, or system install paths were used.
