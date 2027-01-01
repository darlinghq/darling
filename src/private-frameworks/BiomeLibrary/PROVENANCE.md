# BiomeLibrary.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner): [run 52028147248](https://github.com/cristim/darling/actions/runs/52028147248).

| Fact | Status |
|---|---|
| Names and superclass of the six event classes | from the imported names, measured |
| Superclass and methods of `BMEventBase`, methods of the event classes | unknown, they are stubs that log every message that `NSObject` does not have |
| `BiomeLibrary()` gives the same object of the class `_BMRootLibraryNode` each time | measured |
| Superclass and methods of `_BMRootLibraryNode` | unknown, a stub like the others |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
