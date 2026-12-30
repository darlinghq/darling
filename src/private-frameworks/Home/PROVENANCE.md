# Home.framework provenance

A private framework of macOS. Here it has all 120 names that the Home application imports, in the version for Mac
Catalyst. Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26 (x86_64, hosted
runner).

| Fact | Status |
|---|---|
| Names, kinds and superclasses of the classes | from the imported names, measured, [run 52131187722](https://github.com/cristim/darling/actions/runs/52131187722). Not imported, only measured as superclasses: `HFItemBuilder`, `HFAbstractBaseActionSetBuilder`, `HFStatusItem`, `HFAccessoryProfileItem`, `HFItemProvider`, `HFEventBuilder`, `HFTriggerBuilder` |
| `HFStaticItem`, not imported by Home | superclass of a class of HomeUI, measured, [run 52132355761](https://github.com/cristim/darling/actions/runs/52132355761) |
| Methods of the classes | not known: they log every message that their superclass does not have |
| 49 texts | guessed from the names; macOS only told that the guesses are equal, [run 52131187722](https://github.com/cristim/darling/actions/runs/52131187722), [run 52131900787](https://github.com/cristim/darling/actions/runs/52131900787) |
| 14 texts, `NAME(...)` in `Home.m` | unknown, only the lengths were recorded, [run 52131187722](https://github.com/cristim/darling/actions/runs/52131187722). One guess for each of 7 was not equal, [run 52131900787](https://github.com/cristim/darling/actions/runs/52131900787): `HFHomeAppTabIdentifierDiscover`, `HFHomeAppTabIdentifierHome`, `HFHomeAppTabIdentifierTriggers`, `HFHomePreferencesChangedNotification`, `HFHomePrivateURLScheme`, `HFHomeURLScheme`, `HFURLComponentsHomeID`. Here the texts are the names of the constants |
| `HFForce...`, `HFStoreStagingURLString` | called without arguments on a new hosted Mac: no and nil, [run 52131900787](https://github.com/cristim/darling/actions/runs/52131900787). What they are for: guess |
| `HFLocalizedString` | an unknown key gives itself, nil an empty text, [run 52131900787](https://github.com/cristim/darling/actions/runs/52131900787). Translations are missing |
| `HFLogForCategory` | 0 to 78 each have a log of their own, always the same one, [run 52132814951](https://github.com/cristim/darling/actions/runs/52132814951). 79 gives an object that is not a log, 1000 crashes, so macOS does not check the range, [run 52132573760](https://github.com/cristim/darling/actions/runs/52132573760). Here the others give NULL. Names of the logs: guess |
| `NSStringFromHMHomeManagerDataSyncState` | a text for every number from 0 to 9, [run 52131900787](https://github.com/cristim/darling/actions/runs/52131900787). Only lengths were recorded, the texts here are our own |
| Five Swift names: types, labels and result types | from the imported names, demangled with `swift-demangle`, [run 52165081243](https://github.com/cristim/darling/actions/runs/52165081243) |
| The Swift names are exported | a build of these sources with Xcode on x86_64 and arm64 (`nm`), and `dlsym` on x86_64 for Apple's library and ours, [run 52172281756](https://github.com/cristim/darling/actions/runs/52172281756). The hosted build for Darling has them too, on x86_64 and arm64, [run 52174806124](https://github.com/cristim/darling/actions/runs/52174806124) |
| What the Swift functions do | nothing, they log. `continuation` throws, the future of `futureOnMainActor` never completes. `containedServices` is empty. macOS behavior is not known |
| The Objective-C types in `swift/shims` | our own declarations, only the names come from the Swift names. That `HFHomeAppTabIdentifier` is a string type: guess |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
