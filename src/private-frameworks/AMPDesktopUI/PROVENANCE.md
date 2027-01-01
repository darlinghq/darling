# AMPDesktopUI.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52057548916](https://github.com/cristim/darling/actions/runs/52057548916),
[run 52057676912](https://github.com/cristim/darling/actions/runs/52057676912),
[run 52057835513](https://github.com/cristim/darling/actions/runs/52057835513),
[run 52058042980](https://github.com/cristim/darling/actions/runs/52058042980),
[run 52058584035](https://github.com/cristim/darling/actions/runs/52058584035),
[run 52059333409](https://github.com/cristim/darling/actions/runs/52059333409),
[run 52059394586](https://github.com/cristim/darling/actions/runs/52059394586).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| `AMPCollectionGridBaseLayout`, `AMPModalSmallHeaderLockup` | the measured superclasses of `AMPCollectionGridLayout` and `AMPModalLargeHeaderLockup` |
| Texts of six constants | guessed from their names; macOS only told that the guesses are equal, [run 52057835513](https://github.com/cristim/darling/actions/runs/52057835513) and [run 52058042980](https://github.com/cristim/darling/actions/runs/52058042980) |
| `kAMPModalSheetMargin` | read as a double with `dlsym`, [run 52059333409](https://github.com/cristim/darling/actions/runs/52059333409). It is not in `__TEXT,__const` |
| The four transformers | measured with public methods for nil, two strings, two arrays and a number, [run 52057676912](https://github.com/cristim/darling/actions/runs/52057676912) |
| `NSAlignmentFromTEJust` | measured from -2 to 4, [run 52057676912](https://github.com/cristim/darling/actions/runs/52057676912) |
| `ConvertTimestampToSeconds` | measured for three integers, [run 52058042980](https://github.com/cristim/darling/actions/runs/52058042980). That they are nanoseconds and not ticks of the host clock is a guess |
| `GlueLayerToSuperLayer` | measured: four constraints replace the old ones; the order of the numbers, [run 52058042980](https://github.com/cristim/darling/actions/runs/52058042980) |
| `KillLayerAnimations` | measured: no animations are left on the layer, those of a sublayer stay, [run 52057676912](https://github.com/cristim/darling/actions/runs/52057676912). Of its 12 actions ten were guessed, [run 52058584035](https://github.com/cristim/darling/actions/runs/52058584035), the other two are unknown. That they replace older actions of the layer is a guess |
| `AssignLayerImageContents` | measured: the contents are the same object, nil removes them, scale and gravity stay, [run 52057676912](https://github.com/cristim/darling/actions/runs/52057676912) and [run 52057835513](https://github.com/cristim/darling/actions/runs/52057835513) |
| `CreateShadowLayer` | frame and place measured, [run 52057835513](https://github.com/cristim/darling/actions/runs/52057835513) and [run 52058042980](https://github.com/cristim/darling/actions/runs/52058042980). That the caller owns the result is a guess |
| `SetShadowLayerContentToRadiosityShadow` | measured: an image in the size of the layer and two filters, [run 52058042980](https://github.com/cristim/darling/actions/runs/52058042980). There are no filters here |
| `SetUndeterminedArtworkStateBackground` | measured, [run 52057835513](https://github.com/cristim/darling/actions/runs/52057835513) |
| `GetContentsPixelDimensions` | 0 x 0 for six kinds of contents, [run 52058042980](https://github.com/cristim/darling/actions/runs/52058042980) |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
