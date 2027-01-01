# PhotoFoundation.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905),
[run 52079926638](https://github.com/cristim/darling/actions/runs/52079926638),
[run 52080181132](https://github.com/cristim/darling/actions/runs/52080181132),
[run 52080747455](https://github.com/cristim/darling/actions/runs/52080747455),
[run 52081629082](https://github.com/cristim/darling/actions/runs/52081629082).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured, [run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905) |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| `PFRectUnit` | guessed; macOS only told that the guess is equal, [run 52080747455](https://github.com/cristim/darling/actions/runs/52080747455) |
| `PFMap`, `PFFilter`, `PFFind`, `PFExists`, `PFCount`, `PFMapIndexes` | measured, [run 52079926638](https://github.com/cristim/darling/actions/runs/52079926638) and [run 52080181132](https://github.com/cristim/darling/actions/runs/52080181132). `PFMapIndexes(nil)` does not return on macOS, here it gives an empty array |
| `PFReduce` | measured, [run 52079926638](https://github.com/cristim/darling/actions/runs/52079926638) and [run 52080181132](https://github.com/cristim/darling/actions/runs/52080181132). That a nil result is passed on is a guess |
| `PFStringWithValidatedFormat` | with a matching format measured, [run 52079926638](https://github.com/cristim/darling/actions/runs/52079926638). What macOS compares, and its text for a wrong format, are not known: here the format itself is the result |
| `PFOSVariantHasInternalUI` | NO, [run 52079926638](https://github.com/cristim/darling/actions/runs/52079926638) |
| `PFUIGetLog` | one log object, [run 52079926638](https://github.com/cristim/darling/actions/runs/52079926638). Its names are our own |
| `_PFAssertFailHandler` | not called on macOS. That it does not return is a guess |
| The other functions | unknown, they log and return NULL |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
