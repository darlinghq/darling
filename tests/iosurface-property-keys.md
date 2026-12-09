# IOSurfacePropertyKey string constants and initWithProperties regression

Compile `iosurface-property-keys.m` as a Darwin Objective-C executable linked against `Foundation`, `CoreFoundation`, and `IOSurface`, then run inside Darling.

The test verifies:

- All 21 `IOSurfacePropertyKey*` symbols and the deprecated `IOSurfacePropertyAllocSizeKey` alias declared in `IOSurfaceObjC.h` match their corresponding `(NSString *)kIOSurface*` keys by `isEqualToString:` and interchangeable `NSDictionary` lookup.
- Single-plane `-[IOSurface initWithProperties:]` with `IOSurfacePropertyKeyWidth`, `Height`, `BytesPerElement`, `BytesPerRow`, `ElementWidth`, `ElementHeight`, `Offset`, `AllocSize`, `PixelFormat`, and `PixelSizeCastingAllowed` configures the surface geometry, allocation size, and casting flag (and `Offset` expands `allocationSize` when `AllocSize` is omitted).
- Multi-plane `-[IOSurface initWithProperties:]` with `IOSurfacePropertyKeyPlaneInfo` and per-plane `PlaneWidth`, `PlaneHeight`, `PlaneBytesPerElement`, `PlaneBytesPerRow`, `PlaneElementWidth`, `PlaneElementHeight`, `PlaneOffset`, and `PlaneSize` configures plane geometry, offsets, and allocation size.
- Negative control: `IOSurfacePropertyKeyWidth` set to `0` returns `nil`.

On baseline `darling`, the 21 `IOSurfacePropertyKey*` globals hold `"IOSurfacePropertyKey*"` literals instead of `"IOSurface*"`, so constant comparisons fail and `-[IOSurface initWithProperties:]` ignores the keys and returns `nil`.

Scope: `elementWidth` and `elementHeight` (and their per-plane accessors) currently return `1` in Darling's `IOSurface`, so this fixture checks acceptance of those keys and the hardcoded `1` return rather than custom element dimensions.
