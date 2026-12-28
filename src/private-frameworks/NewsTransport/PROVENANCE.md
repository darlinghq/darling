# NewsTransport.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52069649297](https://github.com/cristim/darling/actions/runs/52069649297),
[run 52070887191](https://github.com/cristim/darling/actions/runs/52070887191).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Reading and writing | the fields are not known. Reading fails and writing gives nothing, both are logged. This is not what macOS does |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
