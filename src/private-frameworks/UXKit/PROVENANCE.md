# UXKit.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52073643792](https://github.com/cristim/darling/actions/runs/52073643792),
[run 52073796695](https://github.com/cristim/darling/actions/runs/52073796695),
[run 52073904060](https://github.com/cristim/darling/actions/runs/52073904060),
[run 52074686645](https://github.com/cristim/darling/actions/runs/52074686645).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured, [run 52073643792](https://github.com/cristim/darling/actions/runs/52073643792). Not imported, only measured as superclasses: `UXBarItem`, `UXCollectionReusableView` |
| `UXCollectionViewLayout` | not imported. Superclass of a class in `Mondrian`, measured with [run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905) |
| `UXCollectionViewController` | not imported. Superclass of classes in `PhotoPrintProduct`, measured with [run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905) |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Texts of the constants | guessed; macOS only told that the guesses are equal, [run 52073643792](https://github.com/cristim/darling/actions/runs/52073643792) and [run 52073796695](https://github.com/cristim/darling/actions/runs/52073796695) |
| `UXEdgeInsetsZero` | not read, type and value are guesses from the name |
| `UXNavigationDestinationIsEqualToDestination` | YES for the same object and for two nil, [run 52073904060](https://github.com/cristim/darling/actions/runs/52073904060). An object that is not a destination aborts the process on macOS, here `isEqual:` decides, a guess |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
