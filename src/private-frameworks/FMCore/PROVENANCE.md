# FMCore.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52066011198](https://github.com/cristim/darling/actions/runs/52066011198),
[run 52067196507](https://github.com/cristim/darling/actions/runs/52067196507).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Text of `FMLocalNetworkStatusChangedNotification` | unknown, 48 characters. It is not equal to our guesses, so here it is the name of the constant |
| `FMRelativeDateFormatter` | the inherited methods of `NSDateFormatter` work, so its texts are not relative and nothing is logged |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
