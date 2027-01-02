# StocksCore.framework provenance

There is no public documentation. The types and signatures come from the names that an application imports. No Apple
binary was inspected.

| Fact | Status |
|---|---|
| Names of the types, members and protocols | from the imported names |
| Settings keys (the names of the properties) and defaults: off, empty or zero | guess |
| Enum cases where no name of one is imported, and raw values | guess |
| A widget's entry interval of 900 s | guess |
| Cache and group directories under the home `Library`, and their names | guess, the names taken from the symbols |
| Empty storefront and denylists, as there is no store account or configuration service | guess |
| Logger subsystem and category, and the notification's value | guess |
| The intents' titles; their parameters are not declared to the system | guess |
| Which protocols are class-bound | guess; if wrong, a client that stores such a value would corrupt memory or crash |
| The three manager protocols are `Sendable`, so that they can be dependencies of intents | guess |
| Which services `addStocksDependencies` adds; one that the resolver lacks stops the application | guess |
| Which objects `Assembly` registers as the services, and that containers of a pool share them | guess |
| `pollForChangesIfNeeded()` | from the imported names |
| A poll for private data succeeds at once, as there are no changes | guess |
| Dylib versions `1.0.0`, 64-bit only | guess |

There is no stock service: there is no data, the watchlist never changes and the intents' `perform()` throws.

Missing: the names that need `TeaDB`.
