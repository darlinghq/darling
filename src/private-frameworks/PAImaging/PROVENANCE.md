# PAImaging.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905),
[run 52079926638](https://github.com/cristim/darling/actions/runs/52079926638),
[run 52082252281](https://github.com/cristim/darling/actions/runs/52082252281).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured, [run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905). Not imported, only measured as superclasses: `PAImageItemViewMode`, `PAItemView`, `PAItemViewController` |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Texts of `ImageItemViewControllerDidLoadImageNotificationFinalQualityKey`, `ImageItemViewControllerDidLoadImageNotificationName`, `ImageItemViewControllerDidLoadImageNotificationQualityKey`, `ImageItemViewControllerDidUpdateImageNotificationName`, `ImageItemViewControllerStatusChangedNotificationName`, `ImageItemViewControllerStatusChangedNotificationStatusKey`, `kPAImageKeyRender`, `PAImageItemViewDidChangeDisplayNotification`, `PAImageItemViewOldBackingScaleFactorUserInfoKey` | guessed; macOS only told that the guesses are equal, [run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905) |
| `kPAHistogramDefaultCount`, `kPAHistogramExtendedRange` | read by their symbols from the read-only constants, [run 52082252281](https://github.com/cristim/darling/actions/runs/52082252281). Their types are guesses |
| `PAAnimationDuration` | 0.25, [run 52079926638](https://github.com/cristim/darling/actions/runs/52079926638) |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
