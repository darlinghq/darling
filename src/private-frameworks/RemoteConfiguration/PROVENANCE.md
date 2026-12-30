# RemoteConfiguration.framework provenance

There is no public documentation. The class names and Swift signatures come from the import records of applications
that link the framework.

| Fact | Status |
|---|---|
| Class names (`RCCachePolicy`, `RCConfigurationManager`, `RCConfigurationSettings`, `RCDebugOverrides`, `RCDeviceInfo`, `RCEndpointConfig`, `RCRequestInfo`, `RCNetworkActivity`) | from application import records (and `RCNetworkActivity` from the demangled Swift signature) |
| Swift extension signatures (`RCConfigurationManager.fetchSingleConfiguration(settings:networkActivity:)`, `RCEndpointConfigEnvironment.QA`) | demangled from application import records |
| Objective-C properties, class factory helpers, and fallback forwarding for unknown selectors | guess (in-memory properties; unknown selectors forward safely to `DarlingStubForwardInvocation`) |
| `fetchSingleConfiguration` offline JSON fallback and segment-ID override propagation | guess (returns `fallbackConfigurationData` or `{}` offline; honors `Task.checkCancellation()`) |
| `RCEndpointConfigEnvironment` as `NS_OPTIONS(NSUInteger, ...)` | guess (matches `__C.RCEndpointConfigEnvironment` Swift struct mangling) |
| Dylib versions `1.0.0`, 64-bit only | guess |
