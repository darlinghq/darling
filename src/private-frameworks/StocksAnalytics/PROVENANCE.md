# StocksAnalytics.framework provenance

There is no public documentation. The types and signatures come from the names that an application imports. No Apple
binary was inspected.

| Fact | Status |
|---|---|
| Names of the types, members and protocols | from the imported names |
| Its place in `/System/iOSSupport` | from the import records |
| Settings keys and defaults; analytics are off | guess |
| Enum cases where no name of one is imported | guess |
| `AdState` of a banner state, and its cases `unloaded` and `loaded` after those of `NewsAds` | guess |
| `BannerAdData` keeps the traits as their number | guess |
| The debug menu rows' title, and that a descriptor's row shows its description | guess |
| Events carry no values and use the coarsest times | guess |
| Which protocols are class-bound | guess; if wrong, a client that stores such a value would corrupt memory or crash |
| `SessionObserver` only keeps the window, weakly | guess |
| `backgroundTask` runs the work at once | guess |
| What `Assembly` registers and how it is shared. No `AgreedToTermsAndConditionsProvider`: only the application knows what its user agreed to | guess |
| Dylib versions `1.0.0`, 64-bit only | guess |

Nothing is recorded or sent.

The debug menu rows need `TeaUI`, so a build without it leaves them out.
