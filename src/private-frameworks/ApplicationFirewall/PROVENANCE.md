# ApplicationFirewall.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner): [run 52028147248](https://github.com/cristim/darling/actions/runs/52028147248).

| Fact | Status |
|---|---|
| Name of the function | from the imported names |
| Argument and result of `AFGetAppStateByBundleID` | it takes the bundle identifier as a string. The result was 0 for Music, TV, Finder, an unknown and an empty identifier; the type of the result and its other values are unknown |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
