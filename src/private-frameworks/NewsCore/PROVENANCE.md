# NewsCore.framework provenance

There is no public documentation. The names come from the import records of News and Stocks. Behavior was observed with `dlsym`,
public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted runner). No headers, instruction listings, or
method or instance variable lists were read.

| Fact | Status |
|---|---|
| Superclasses of the 69 imported classes and of the four others | measured, [run 52032006205](https://github.com/cristim/darling/actions/runs/52032006205) and [run 52038952467](https://github.com/cristim/darling/actions/runs/52038952467) |
| Text of the 57 strings | measured, [run 52032006205](https://github.com/cristim/darling/actions/runs/52032006205) and [run 52038655472](https://github.com/cristim/darling/actions/runs/52038655472) |
| The 12 log objects | on macOS they are empty until the framework is used; here they are made at once. Subsystem and categories are guesses |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| `FCOperation` | on macOS an operation of this class finishes without doing anything ([run 52039617340](https://github.com/cristim/darling/actions/runs/52039617340)). What it calls in its subclasses is unknown; here they log that they are stubs and are canceled |
| Two Swift names (`NewsCore.Assembly` and its conformance to `TeaFoundation.BundleType`) | missing, they need TeaFoundation |
| Dylib versions `1.0.0`, 64-bit only | guess |
