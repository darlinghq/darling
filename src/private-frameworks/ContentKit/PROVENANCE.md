# ContentKit.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52065557733](https://github.com/cristim/darling/actions/runs/52065557733),
[run 52065744552](https://github.com/cristim/darling/actions/runs/52065744552).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Protocols | several of these classes conform to `NSSecureCoding` or `NSCopying` on macOS, [run 52065557733](https://github.com/cristim/darling/actions/runs/52065557733). The stubs do not, because they have no contents to copy |
| Texts of five constants | guessed; macOS only told that the guesses are equal, [run 52065557733](https://github.com/cristim/darling/actions/runs/52065557733) |
| Text of `WFHandoffContinueWorkflowActivityType` | not taken from macOS, where it is another one with 35 characters. Here it is the name of the constant |
| `WFLocalizedDisplayNameForContentCategory` | measured: it gives the constant itself back, and an empty text for an unknown category, [run 52065557733](https://github.com/cristim/darling/actions/runs/52065557733). The names of the other categories are unknown |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
