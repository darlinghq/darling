# FindMyCore.framework provenance

There is no public documentation. The type, property, method, and conformance signatures come from the import records of
applications that link the framework. No Apple binary was inspected.

| Fact | Status |
|---|---|
| Swift type, method, property, and conformance signatures (`FindMyBase.Feature.FindMyUI`, `FeatureFlagsKey.isEnabled()`, `FindMyRelativeDate`, `FindMyRelativeDate.RecencyKey`, `FindMyUserDefaults`, `FindMyUserDefaults.Key`, `FindMyUserDefaultsValue`, `FindMyLocalizationTable`, `String.nilIfEmpty`, `String.fmLocalized(replacements:table:)`, `PersonModel.Handle`, `PersonModel.Handle.Kind`, `PublishedLocation.Label`, `PublishedLocation.Constants`, `Symbol`, `Symbol.Color`) | demangled from application import records |
| Library evolution (`-enable-library-evolution`) | inferred from resilient enum case constructor (`FWC`) symbols |
| Recency threshold durations, handle email/phone classification heuristics, label selection precedence, SF Symbol names, and `noLocationLabel` text | guess (deterministic local implementations) |
| Dylib versions `1.0.0`, 64-bit only | guess |
