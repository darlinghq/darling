# FindMyLocate.framework provenance

There is no public documentation. All 62 Swift symbol names come from the import records of
applications that link `FindMyLocate.framework`. No Apple binary was inspected.

| Fact | Status |
|---|---|
| Names of types, cases, properties, initializers, `Session` async methods, and protocol conformances | from the imported Swift symbol names |
| Built with library evolution | inferred from resilient enum case constructors (`FWC`), static getters (`vgZ`), and property getters (`vg`) |
| `Fence.MonitorRegion` bounds (`100.0` m, `100000.0` m) and `Fence.Error` raw values / `errorDomain` | guesses |
| `Handle` equality/hashing by `identifier` and `description` | guesses |
| `Session` async methods returning empty collections and `startUpdatingFriends` / `stopUpdatingFriends` stream lifecycle | guesses (Darling has no Find My daemon) |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
