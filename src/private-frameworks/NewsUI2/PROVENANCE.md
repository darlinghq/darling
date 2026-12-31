# NewsUI2.framework provenance

There is no public documentation. The names come from the import records of an application that uses
the framework. No Apple binary was inspected.

| Fact | Status |
|---|---|
| Names of the types, their methods and requirements | from the imported names |
| Its place in `/System/iOSSupport` | the application imports it from there |
| Built with library evolution | inferred from the imported method descriptors (`Tq`) |
| Requirements of `ProxyContainerProvider` beyond the imported ones, and that it is not class-bound | none: guess |
| `AudioAppIntentHandler`: contents, how an application gets one, what its methods do | unknown, they only log; no public initializer |
| Objective-C classes: superclass `NSObject`, `TSAppDelegate` as application delegate | guess |
| Methods of the Objective-C classes | unknown, they are stubs that log every message that `NSObject` does not have |
| `SceneDelegate` class name (`NewsUI2.SceneDelegate`) | from `News.app/Contents/Info.plist` `UIApplicationSceneManifest` |
| `SceneDelegate` startup split view (`Today`, `News+`, `Following` + unavailable placeholder) | guess, Darling's own UI |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
