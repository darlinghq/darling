# PhotosUICore.framework provenance

A private framework of macOS, here the one for Mac Catalyst, with the ten classes that the Journal application imports. Names and superclasses
were observed with `dlsym` and the public Objective-C runtime on macOS 26 (x86_64, hosted runner).

| Fact | Status |
|---|---|
| Ten classes and their superclasses | from the imported names, measured, [run 52157732363](https://github.com/cristim/darling/actions/runs/52157732363) |
| `PXPlacesMapLayout`, which the application does not import | name and superclass given by the runtime, [run 52157732363](https://github.com/cristim/darling/actions/runs/52157732363) |
| Two Swift names that Journal imports | missing |
| Methods of the classes | not known: they log every message that their superclass does not have |
| Dylib versions `1.0.0`, 64-bit only | guess |
