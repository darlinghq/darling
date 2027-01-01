# FindMyBase.framework provenance

There is no public documentation. All 15 Swift symbol names come from the import records of
applications that link `FindMyBase.framework`. No Apple binary was inspected.

| Fact | Status |
|---|---|
| Names of `SystemInfo`, `Feature.FindMy`, `isFeatureEnabled`, `withTimeout`, `OSAllocatedUnfairLock.callAsFunction`, and `Array.uniqued` | from the imported Swift symbol names |
| Built with library evolution | inferred from resilient enum case constructors (`FWC`) and static getters (`vgZ`) |
| `SystemInfo.isKoreaSKU` and `SystemInfo.isInternalBuild` returning `false` | guess |
| `Feature.FindMy` `domain` (`"FindMy"`) and `feature` strings | guess |
| `withTimeout(_:block:)` throwing `FindMyBaseTimeoutError.timedOut` on deadline | guess |
| `OSAllocatedUnfairLock.callAsFunction` delegating to `withLockUnchecked` and `Array.uniqued()` preserving first-occurrence order | guesses |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
