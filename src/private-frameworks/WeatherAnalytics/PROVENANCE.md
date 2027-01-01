# WeatherAnalytics Provenance

Clean-room Wave 1 implementation of `WeatherAnalytics.framework` (`/System/Library/PrivateFrameworks/WeatherAnalytics.framework`), covering 411/416 target Swift symbols (excluding 5 symbols that depend on unmerged `WeatherCore`).

## Sources
- Symbol names, protocol conformances (`AppAnalytics.DataEventType`, `AppAnalytics.EventType`, `TeaFoundation.BundleAssemblyType`), and `TeaSettings.Settings` extensions derived solely from dynamic import tables (Rung 5 demand analysis).
- Foundation (`UnitTemperature`), `CoreLocation` (`CLLocationCoordinate2D`), and `Codable` behavior follow public Swift and Apple documentation (Rung 3).
- No proprietary binaries, SDK headers, or `.swiftinterface` files were disassembled, decompiled, or copied.
- Inferred behaviors are marked with `GUESS:` comments in source files.
