# PhotosUIEdit.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26 (x86_64, hosted
runner).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured, [run 52118250552](https://github.com/cristim/darling/actions/runs/52118250552). Not imported, only measured as superclasses: `PEAdjustmentPreset`, `PEEditAction` |
| Methods of the classes | not implemented: they are stubs that log every message that their superclass does not have |
| Texts of `PEAdjustmentApertureErrorDomain`, `PEAdjustmentApertureMediaTypeErrorKey`, `PEAdjustmentDepthErrorDomain`, `PEAdjustmentFilterErrorDomain`, `PEAdjustmentFilterMediaTypeErrorKey`, `PEAdjustmentStraightenErrorDomain`, `PEAdjustmentStraightenMediaTypeErrorKey` | the name was the guess; macOS only told that it is equal, [run 52118250552](https://github.com/cristim/darling/actions/runs/52118250552) |
| Text of `PEModelDeliveryErrorDomain` | guessed from the name and the length; macOS only told that the guess is equal, [run 52125086905](https://github.com/cristim/darling/actions/runs/52125086905) |
| Texts of `PEAnalyticsEventEditAction`, `PEAnalyticsEventEditSession` | unknown, 44 and 41 characters, [run 52118250552](https://github.com/cristim/darling/actions/runs/52118250552). Here they are the names of the constants |
| `PEEditActionTypeString` | a string for each number, 7 characters for all but 2, 3, 4, 6, 7 and 8, [run 52118250552](https://github.com/cristim/darling/actions/runs/52118250552). Only lengths were recorded. The texts are not known; here all types have a text of our own |
| `PELocalizedString` | an unknown key gives the key, nil gives an empty string, [run 52118250552](https://github.com/cristim/darling/actions/runs/52118250552). The translations are missing |
| `PEAdjustmentCanApplyAdjustments` | aborts when it is called with nil, [run 52118250552](https://github.com/cristim/darling/actions/runs/52118250552). The arguments are not known, here it logs, writes nothing and returns NULL |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
