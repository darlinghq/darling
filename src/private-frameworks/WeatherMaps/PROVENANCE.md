# WeatherMaps.framework provenance

There is no public documentation. The type, property, method, enum case and conformance signatures come from the
names that Apple's Weather application imports from
`/System/iOSSupport/System/Library/PrivateFrameworks/WeatherMaps.framework`.
No Apple binary was inspected. The SDK used here has no `.tbd` file for this framework.

## Partial scope

210 of the 218 imported names are exported. Missing:

- both `WeatherMap.init` overloads (2 names);
- the `WeatherMapNetworkActivityProvider` protocol (5 names);
- `WeatherDataModel.rainExpectation` (1 name).

Darling's WeatherKit has neither `WeatherDataModel` nor `WeatherNetworkActivity`, which these need.
**The Weather application does not start with this framework.**

## Stubs

- `WeatherMap` draws a clear colour and logs once that it is a stub. The button, delegate, suspend and test
  condition values of the view modifiers are stored in the environment and never read. No delegate event is sent.
- `resetLocalStoragePreset` and `resetTransparentOverlaysPreset` log once and change nothing.

## Facts

| Fact | Status |
|---|---|
| Private Mac Catalyst framework in `/System/iOSSupport` | measured (import path) |
| Signatures of the 210 exported names | demangled from the application's import records |
| Library evolution (`-enable-library-evolution`) | inferred from resilient enum case symbols |
| Logger subsystem `com.apple.weather.maps`, categories `Map` and `MapNetwork` | GUESS |
| Setting keys, default values, domain and access level | GUESS |
| `windOverlayEnabled` is always true | GUESS |
| `numberOfHoursWithPrecipitation`: an hour counts if it has not ended (3600 s after its date), starts before the window ends and has at least the given chance; a window of 0 or less counts none | GUESS |
| `resetZoomLevelsPreset` sets the zoom override settings to 0 | GUESS |
| Raw type `UInt8` and raw values of `WeatherMapPrecipitationOverlayKind` | GUESS |
| `write(to:)` and `read(from:)` wire format, and that a failed read consumes nothing | GUESS |
| `description` strings of the overlay kind and `description()` text of the statistics | GUESS |
| Overlay background colours | GUESS |
| `WeatherMapPerformanceTestConditions.with` keeps the current value for nil | GUESS |
| `WeatherMapPreviewProviderType`, `WeatherMapZoomControllerDelegate` and `WeatherMapZoomControllerType` are class-bound | GUESS (riskiest: it changes the calling convention) |
| `WeatherMapOverlayMetaDataRefresherType` and `WeatherMapDelegate` are not class-bound | GUESS (riskiest, as above) |
| Default implementations of `WeatherMapDelegate` return false or nil and ignore actions | GUESS |
| `preferredMapSize` is nil by default | GUESS |
| `WeatherMap.Options` cases and their order in the array initializer | GUESS |
| `OverlayKind` of WeatherCore conforms to `TeaSettings.Settable` | confirmed by `WeatherCore.tbd` |
| Dylib versions `1.0.0`, 64-bit only | GUESS |

Public here but not imported by the application: the initializers of the statistics types and of
`Settings.Maps`, `Requests` and `Overrides`; the getters `WeatherMap.displayMode` and `overlayKind`,
`ButtonGroup.alignment` and `buttons`, `Button.accessibilityLabelText`, and `location` and `zoomLevel` of the
test conditions; and, for the test only (`@_spi(Testing)`), `numberOfHoursWithPrecipitation` with a `now`
argument.
