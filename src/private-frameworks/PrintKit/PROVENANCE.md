# PrintKit.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52051818330](https://github.com/cristim/darling/actions/runs/52051818330),
[run 52055876176](https://github.com/cristim/darling/actions/runs/52055876176),
[run 52056000184](https://github.com/cristim/darling/actions/runs/52056000184).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured |
| `+[PKDefaults iCloudPrinters]` | inferred from runtime caller; returns empty `NSArray` because Darling has no iCloud printer backend (unverified on macOS) |
| `PKPrinterBrowser` (`+browserWithDelegate:`, `-delegate`, `-setDelegate:`) | inferred from runtime caller; stores non-retaining delegate (including `nil`) without discovering printers (unverified on macOS) |
| Other methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Nine keys and values | guessed from the public keywords of IPP; macOS only told that the guesses are equal, [run 52055876176](https://github.com/cristim/darling/actions/runs/52055876176) |
| `PKPrinterReasonsChangedNotification` | guessed from its name, equal, [run 52055876176](https://github.com/cristim/darling/actions/runs/52055876176) |
| `PKiCloudPrintersChangedNotification` | unknown. It is not equal to our guesses, so here it is the name of the constant |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
