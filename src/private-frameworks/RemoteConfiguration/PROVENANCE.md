# RemoteConfiguration.framework provenance

There is no public documentation. The names come from what libraries inside Freeform and Books import, seen as missing in a
start without Apple's dyld cache. No Apple binary, header or metadata of this framework was inspected.

| Name | Imported by |
|---|---|
| `RCConfigurationManager`, `RCConfigurationSettings`, `RCDebugOverrides`, `RCDeviceInfo` | Books (`BookCore`) |
| `RCCachePolicy`, `RCEndpointConfig`, `RCRequestInfo` | Freeform (`TSUtility`) |
| `RCConfigurationManager.fetchSingleConfiguration(settings:networkActivity:)` (Swift) | Freeform (`TSUtility`) |
| `RCEndpointConfigEnvironment.QA` (Swift) | Freeform (`TSUtility`) |
| `RCNetworkActivity` | only a type in the signature of `fetchSingleConfiguration` |

Everything else is a guess or a stub:

| Item | Status |
|---|---|
| Superclass `NSObject` of the classes | guess |
| Methods and properties of the classes | unknown; none are declared, and every message `NSObject` does not have is logged and answers nil, NO or 0, except that an unknown initializer answers an object. Unknown factory methods answer nil |
| `RCEndpointConfigEnvironment` is a struct with one integer, `darlingValue` | guess; the imported name only shows that it is a C struct or an option set. The field name is Darling's own |
| Value 0 of `QA` | guess; the real value is not known. The type may also be a string enumeration, and 0 is then nil to a caller that retains and releases it |
| `fetchSingleConfiguration` | stub: logs once, returns no data and throws an error with the domain `org.darlinghq.RemoteConfiguration` (Darling's own); a cancelled task gets `CancellationError`; `networkActivity` is not called |
| Dylib versions `1.0.0`, 64-bit only | guess |
