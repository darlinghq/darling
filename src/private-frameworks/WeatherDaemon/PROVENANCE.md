# WeatherDaemon Provenance

Clean-room Wave 1 implementation of `WeatherDaemon.framework` (`/System/Library/PrivateFrameworks/WeatherDaemon.framework`), covering 158/161 target exports (157 Swift + 1 C/ObjC `WDWeatherLibraryDirectory`; 3 symbols referencing unmerged `TeaDB` are deferred to a follow-up wave).

## Sources
- Symbol names, protocol conformances (`TeaFoundation.BundleAssemblyType`, `TeaFoundation.BinaryDecodable`, `TeaFoundation.BinaryEncodable`, `Swift.Codable`, `Swift.Error`, `Swift.Actor`), and `TeaSettings.Settings.Daemon` / `TeaSettings.AppGroup` extensions derived solely from dynamic import tables (Rung 5 demand analysis).
- `Foundation` (`Date`, `Calendar`, `Bundle`, `HTTPURLResponse`, `NSError`) and `CoreLocation` (`CLLocation`, `CLLocationCoordinate2D`) behavior follows public Swift and Apple documentation (Rung 3).
- `MidpointInterpolator` implements standard cubic Hermite and Fritsch-Carlson monotone cubic spline interpolation from published numerical analysis literature.
- No proprietary binaries, SDK headers, or `.swiftinterface` files were disassembled, decompiled, or copied.
- Inferred behaviors are marked with `GUESS:` comments in source files.
