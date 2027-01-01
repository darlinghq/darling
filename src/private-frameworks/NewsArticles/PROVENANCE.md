# NewsArticles.framework provenance

There is no public documentation. The names come from the import records of applications that use
the framework. No Apple binary was inspected.

| Fact | Status |
|---|---|
| Names of the types, their initializers, properties, and conformances | from the imported names |
| Its place in `/System/iOSSupport` | the applications import it from there |
| Built with library evolution | guess (required for `TeaSettings` static property getters; empty struct ABI is unaffected) |
| Services that `CookingAssembly` and `Assembly` register | unknown, none: guess |
| Requirements of `NowPlayingPresenting` and `HeadlineProviderFactoryType`, and that they are not class-bound | unknown: guess |
| `Settings.NewsArticlesModules.EndOfArticleFeed.ConfigOverrides.url` storage key and default value | guess |
| `NAAssembly` | superclass `NSObject` is a guess; methods unknown, a stub that logs them |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
