# LibraryRepair.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905),
[run 52080831115](https://github.com/cristim/darling/actions/runs/52080831115),
[run 52081629082](https://github.com/cristim/darling/actions/runs/52081629082).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured, [run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905) |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Text of `LRErrorDomain` | unknown, 30 characters. It is not equal to our guess, so here it is the name of the constant |
| `LRRepairNeededCode` | read by its symbol from the read-only constants, [run 52080831115](https://github.com/cristim/darling/actions/runs/52080831115). That it is an `NSInteger` is a guess |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
