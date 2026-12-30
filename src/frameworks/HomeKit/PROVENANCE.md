# HomeKit.framework provenance

Apple documents this framework. Here it has the 51 names that the Home application imports, in the version for Mac
Catalyst. Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26 (x86_64,
hosted runner, a Mac Catalyst program without the entitlement for HomeKit).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured, [run 52122466971](https://github.com/cristim/darling/actions/runs/52122466971). Not imported, only measured as superclasses: `HMAccessoryProfile`, `HMHomeInvitation` |
| `HMHomeManager` without homes: `homes` is empty, `primaryHome` is nil, `authorizationStatus` is 0, the delegate is not called within 7 seconds | measured, [run 52123034373](https://github.com/cristim/darling/actions/runs/52123034373) |
| `HMHomeManager` keeps its delegate weakly | measured, [run 52124785565](https://github.com/cristim/darling/actions/runs/52124785565) |
| `addHomeWithName:completionHandler:` gives `HMErrorDomain` 47, or 20 without a name, on the main thread when called there | measured, [run 52123034373](https://github.com/cristim/darling/actions/runs/52123034373); before it returns, [run 52124426662](https://github.com/cristim/darling/actions/runs/52124426662) |
| `init` of `HMActionSet`, `HMHome` and `HMRoom` gives nil | measured, [run 52123034373](https://github.com/cristim/darling/actions/runs/52123034373) |
| Other methods | not implemented: the classes log every message that their superclass does not have |
| Service types | numbers from the HomeKit Accessory Protocol; macOS told that the texts are equal, [run 52122466971](https://github.com/cristim/darling/actions/runs/52122466971) |
| Text of `HMServiceSubtypeShowerheadValve` | unknown, 36 characters, [run 52122466971](https://github.com/cristim/darling/actions/runs/52122466971). Here it is the name of the constant |
| `HMHomeManagerStatusToString`, `HMHomeManagerDataSyncStateToString` | a text for every number from 0 to 8, [run 52122466971](https://github.com/cristim/darling/actions/runs/52122466971). Only lengths were recorded, the texts here are our own |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
