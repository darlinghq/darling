# UIAccessibility.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52046144232](https://github.com/cristim/darling/actions/runs/52046144232),
[run 52046289378](https://github.com/cristim/darling/actions/runs/52046289378),
[run 52046408473](https://github.com/cristim/darling/actions/runs/52046408473),
[run 52046447752](https://github.com/cristim/darling/actions/runs/52046447752),
[run 52047480329](https://github.com/cristim/darling/actions/runs/52047480329).

| Fact | Status |
|---|---|
| `UIAXTimeStringForDuration` | measured with 24 durations; not measured for infinity or more than 277 hours |
| Class of its result | macOS returns an `AXAttributedString`, a subclass of `NSMutableString`; here it is a plain mutable string |
| `UIAccessibilityTraitTextEntry` | 0 when a process starts, read as a value, [run 52046447752](https://github.com/cristim/darling/actions/runs/52046447752). Whether macOS changes it later is unknown |
| `UIAccessibilitySpeakAndDoNotBeInterrupted` | takes an object or nil without a visible result; here it logs the call |
| The same calls to the functions that are not stubs, built on the Mac | gave the same results as macOS, [run 52047480329](https://github.com/cristim/darling/actions/runs/52047480329) |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
