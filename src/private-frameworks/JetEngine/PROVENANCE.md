# JetEngine.framework provenance

Without Swift the framework is a load-only image. With Swift it has the Swift module `JetEngine` (`swift/`), a part of the names that the App Store imports.

| Fact | Source |
|---|---|
| The exported names; the kind of every type, and argument and result types | The App Store's import list, read from the raw mangled names |
| `ImpressionsTracker` is class-bound (an `any ImpressionsTracker` is 16 bytes, which `AnyObject` or a superclass would give; we declare `AnyObject`); `TaskScheduler` is not class-bound; `Promise` has one type parameter without requirements | Probe on a hosted macOS 26 runner: the runtime asked for the types by name (runs 52181769277, 52182978911) |
| `BaseObjectGraph.inject` and `injectIfAvailable` are exported under names that place them in an extension of `_JetEngine_SwiftUI` | The App Store's import list; here ld64 `-alias_list` (`swift/aliases.txt`) |
| `AnyPresenter` and `IntentModel` are protocols, `IntentModel` with `ReturnType`; `JSStack` is a class, `JSStack.Prerequisite` an enum, `JSIncident` a struct | Names that the App Store imports from `AppStoreKit` and that spell these `JetEngine` types; it imports no name of the four themselves |
| `IntentModel` is not class-bound | `ActionIntent` and `ShelvesIntent`, which the App Store imports as conforming to it, are structures |
| `AnyPresenter` is not class-bound | GUESS: the App Store imports only the conformances of four classes to it, and does not import the protocol's descriptor, so the runtime was not asked. Whether a protocol is class-bound changes how its values, and arguments of a generic type bound to it, are passed |
| `JSStack.Prerequisite` has no cases and `JSIncident` no fields; nothing makes either | GUESS; no imported name reads one |
| A metrics request is told apart by a name that its maker gives | forced: signatures use `Set`s of both request types |
| A graph never changes, `adding` returns a new one and a later registration wins | GUESS from the names |
| `inject` of a type that nothing registered stops the program with the type's name; `injectIfAvailable` and `optional` return nil | GUESS; there is no value to return |
| `current` is an empty process-wide graph, so an `inject` from it before the App Store registers anything stops the program | GUESS; no imported name replaces the graph; open |
| The first `resolve` or `reject` of a `Promise` wins; callbacks run once, on the scheduler given | GUESS |
| `OpaqueMetatype` compares and hashes by type and describes itself as the type | GUESS |
| `sensitive` values appear as `<private>`, `traceableSensitive` ones with a per-process hash; lines go to `NSLog` | GUESS |
| `ReplayLogger` keeps nothing | GUESS; no imported name reads it back |
| `LocalPreferences` is the standard user defaults; a group prefixes its name and a dot; a value that is not a property list stays in memory | GUESS |
| Events call each observer on the scheduler it named, `SyncEvent` runs one inline, before `post` returns, only for the main queue on the main thread; an observer removed during a post is not called; a target is not retained and its entry is dropped at the next post | GUESS |
| A transaction holds the store's recursive lock; a lens reads a missing value as `init()`; a path has one component, so `recursively` removes nothing more; when the closure of `updateValue` writes the same state itself (a nested `updateValue`), the inner write is kept and the outer call throws | GUESS |
| `DiffableLens` is equal and hashed by an identifier that its maker gives | forced: a diffable data source needs `Hashable` items |
| Events are built from the data and the context and kept, at most, in the in-memory recorder; nothing is sent; providers are dropped | GUESS |
| Nothing measures impressions or page appearance; the value of `pageEndNotification` is our own name and nothing posts it | GUESS |
| An action uses the implementation of its class, else of the nearest superclass that has one | GUESS |
| An action without an added implementation is `unsupported`; `ActionOutcome` has that case beside the imported `performed` | GUESS |
| The bag is always expired, nobody is signed in, automation semantics carry nothing | GUESS; there is no server or account service |

Declarations that the imported signatures force and that have no imported name: the protocol `TaskScheduler` with `schedule(_:)` (our own requirement), the protocol `Injectable` with `associatedtype MemberObjectGraph: BaseObjectGraph` (the constraint is a GUESS), and an internal designated initializer of `BaseObjectGraph`. `Promise` does not conform to `Future`: the App Store imports no name of it. Also: `Logger.write(_:level:)` and `LogMessage.description`. Also: `Preferences.object(forKey:)`, `Preferences.set(_:forKey:)` and `AnyPreferenceKey.lookupName`. Also: `EventEmitter.observe(on:while:_:)`. Also: `StateStore`'s four requirements and `DiffableLens.init(value:id:)`. Also: `MetricsEventRecorder.record(_:topic:)`, `MetricsData.init(fields:)`, `init(name:)` of the two metrics requests, the initializers of `MetricsFieldsContext`, its `Property` and `MetricsFieldsAggregator`. Also: `Dependency.init(satisfying:resolving:)`, which the alias of PodcastsUI needs, the initializers of `PageMetrics`, `ImpressionMetrics`, its `ID` and `ViewWillDisappearReason`. Also: the case `ActionOutcome.unsupported`. Also: `Bag.init(amsBag:)` and the declarations of `swift/shims`.

`swift/shims` declares `ACAccountStore` itself, so a source client that imports `Accounts` too does not see `activeAccount`.

Tests: `tests/jetengine.swift`, run on a hosted Mac against this module built there. The checks of the presenter, intent, script and exclusion request types are newer and have only been compiled.

## Types that PodcastsUI names

`swift/Podcasts.swift`: `IntentDispatchTimeout`, `PageIntentInstrumentation` and `PageMetrics.Instruction`, from the names
the Podcasts app's main executable imports from PodcastsUI. The cases `IntentDispatchTimeout.none` and
`PageIntentInstrumentation.notInstrumented` are names that the app imports from JetEngine; the members of
`PageMetrics.Instruction` are ours.
