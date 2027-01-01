# WeatherCore.framework provenance

There is no public documentation. The type, property, method, enum case, and conformance signatures come from the
import records of applications that link `/System/Library/PrivateFrameworks/WeatherCore.framework`.
No Apple binary was inspected.

| Fact | Status |
|---|---|
| Private framework at `/System/Library/PrivateFrameworks/WeatherCore.framework` | measured (import path) |
| Wave 1A core Swift type, initializer, method, property, enum case, extension, and conformance signatures (549 symbols: `Clock`, `SystemClock`, `Debouncer`, `KeyValueStoreType`, `UserDefaults`/`Date`/`Locale.Language`/`Sequence`/`DispatchQueue`/`CLLocationCoordinate2D`/`os.Logger` extensions, `Beaufort`, `UnitConfiguration`, `ConfiguredUnit`, `UnitDefaults`, `UnitManager`/`UnitManagerType`/`UnitSetupManagerType`, `AppConfiguration` and sub-configurations, `TemperatureScaleConfiguration`, `TeaSettings` domain and settings extensions, `CountryCode`, `LocationCoordinate`, `Location`/`Identifier`, `LocationOfInterest`/`LocationOfInterestType`, `LocationDisplayContext`, `CurrentLocation`, `SavedLocation`, `LocationModel`, `CachedCurrentLocation`, and `LocationIndexMapper`) | demangled from application import records |
| `TeaFoundation` `ShortDescribable`, `ShortDescriptionType`, and `ShortDescription<A>` additions | demangled from application import records |
| Library evolution (`-enable-library-evolution`) | inferred from resilient enum case constructor (`FWC`) symbols |
| Default settings keys/values, Beaufort scale bounds, temperature gradient stops, binary wire codec, and deterministic local behaviors | guess |
| Dylib versions `1.0.0`, 64-bit only | guess |
