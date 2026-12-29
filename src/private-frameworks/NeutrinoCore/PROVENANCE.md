# NeutrinoCore.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905),
[run 52079926638](https://github.com/cristim/darling/actions/runs/52079926638),
[run 52080181132](https://github.com/cristim/darling/actions/runs/52080181132),
[run 52080320697](https://github.com/cristim/darling/actions/runs/52080320697),
[run 52080747455](https://github.com/cristim/darling/actions/runs/52080747455),
[run 52081629082](https://github.com/cristim/darling/actions/runs/52081629082).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured, [run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905). Not imported, only measured as superclasses: `NUAdjustment`, `NUBrushStroke`, `NUColorSampler`, `NUImageExportFormat`, `NUImageRenderRequest` |
| `NUAutoCalculator` | not imported. Superclass of classes in `PhotoImaging`, measured with [run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905) |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Text of `NUErrorDomain` | unknown, 7 characters. It is not equal to our guess, so here it is the name of the constant |
| `NUPixelPointZero`, `NUPixelSizeZero` | guessed; macOS only told that the guesses are equal, [run 52080747455](https://github.com/cristim/darling/actions/runs/52080747455) |
| Conversions, `NUScaleInvert`, `NUPixelSizeIsEmpty`, `NUIsRoughlyEqual` | measured, [run 52079926638](https://github.com/cristim/darling/actions/runs/52079926638) and [run 52080181132](https://github.com/cristim/darling/actions/runs/52080181132) |
| Rounding modes 0 to 4 of rectangles, 0 to 3 of points and sizes | measured, [run 52079926638](https://github.com/cristim/darling/actions/runs/52079926638), [run 52080181132](https://github.com/cristim/darling/actions/runs/52080181132) and [run 52080320697](https://github.com/cristim/darling/actions/runs/52080320697). macOS aborts for mode 5 of rectangles and mode 4 of points and sizes. Here every other mode logs and rounds outward (rectangles) or to the nearest |
| `NUScaleToDouble` | measured, [run 52080320697](https://github.com/cristim/darling/actions/runs/52080320697). macOS aborts if a part is not positive, here it logs and gives 0 |
| `NUOrientationConcat`, `NUOrientationFromClockwiseRotation`, `NUOrientationTransformRect` | measured, [run 52079926638](https://github.com/cristim/darling/actions/runs/52079926638) and [run 52080181132](https://github.com/cristim/darling/actions/runs/52080181132). `NUOrientationConcat` aborts for 0 on macOS. Here a number that is no orientation is logged and changes nothing |
| `NUOrientationTransformPoint` | orientations 1 and 7 measured, [run 52079926638](https://github.com/cristim/darling/actions/runs/52079926638). The others need the size of the image, and how it is passed is not known: they log and change nothing |
| `NUIsAppleInternal` | NO, [run 52079926638](https://github.com/cristim/darling/actions/runs/52079926638) |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
