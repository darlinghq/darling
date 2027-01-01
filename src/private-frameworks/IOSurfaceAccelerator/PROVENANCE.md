# IOSurfaceAccelerator.framework provenance

Fail-loud placeholder for the four `kIOSurfaceAccelerator*` keys and four `IOSurfaceAccelerator*`
functions that stock Xcode 26 imports when running without Apple's dyld shared cache.

| Fact | Source |
|---|---|
| Framework name, private install path, bundle version `A` | demand analysis (rung 5) of stock Xcode 26 no-cache run `73t` |
| The eight imported symbol names | demand analysis (rung 5) of stock Xcode 26 no-cache run `73t` |
| Dylib versions `1.0.0`, 64-bit only | GUESS |
| `CFStringRef` type and string values of the four `kIOSurfaceAccelerator*` constants | GUESS |
| Function behaviour on call | fail loud (`stderr` + `abort()`); no permitted source documents parameters or return values |
