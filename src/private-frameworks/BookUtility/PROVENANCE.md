# BookUtility.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52068585964](https://github.com/cristim/darling/actions/runs/52068585964),
[run 52068731639](https://github.com/cristim/darling/actions/runs/52068731639),
[run 52068881204](https://github.com/cristim/darling/actions/runs/52068881204),
[run 52069993875](https://github.com/cristim/darling/actions/runs/52069993875),
[run 52070118699](https://github.com/cristim/darling/actions/runs/52070118699).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Text of `BUBooksGroupContainerIdentifier` | guessed; macOS only told that the guess is equal, [run 52068731639](https://github.com/cristim/darling/actions/runs/52068731639) |
| `BUDynamicCast`, `BUProtocolCast`, `BUIsRunningTests` | measured, [run 52068731639](https://github.com/cristim/darling/actions/runs/52068731639) |
| `BUClassAndProtocolCast` | measured on x86_64, [run 52068881204](https://github.com/cristim/darling/actions/runs/52068881204), with two protocols [run 52070118699](https://github.com/cristim/darling/actions/runs/52070118699). That the protocols are variable arguments, which matters on arm64: guess |
| `BUStoreIdFromObject`, `BUStoreIdStringFromObject` | measured with 22 and 18 objects, [run 52068881204](https://github.com/cristim/darling/actions/runs/52068881204) and [run 52068731639](https://github.com/cristim/darling/actions/runs/52068731639) |
| `BUOnboardingAllBundleIDs` | an array with one text, which is equal to our guess, [run 52068731639](https://github.com/cristim/darling/actions/runs/52068731639) and [run 52068881204](https://github.com/cristim/darling/actions/runs/52068881204) |
| `BUIsGDPRAcknowledgementNeededForBooks` | YES on the runner, [run 52068731639](https://github.com/cristim/darling/actions/runs/52068731639). Always YES here, because nothing records an acknowledgement |
| Geometry functions | measured with sizes and rects of different proportions, [run 52068585964](https://github.com/cristim/darling/actions/runs/52068585964), a negative scale, [run 52068731639](https://github.com/cristim/darling/actions/runs/52068731639), sizes with a zero or negative side, [run 52068881204](https://github.com/cristim/darling/actions/runs/52068881204) and [run 52069993875](https://github.com/cristim/darling/actions/runs/52069993875), centers and empty scales, [run 52069993875](https://github.com/cristim/darling/actions/runs/52069993875). Infinite and NaN input: guess |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
