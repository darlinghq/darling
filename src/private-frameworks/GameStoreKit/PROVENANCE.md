# GameStoreKit: where each part comes from

GameStoreKit is a private framework that the Games app links. Nothing here comes from Apple's headers, binaries, cache
libraries or disassembly. The only thing read from Apple software is the list of the 294 names that the app's main
executable imports from this framework.

A Swift name gives the declaration: type, member, parameter types and labels, generic constraints. It does not give
bodies, stored layout, superclasses, raw values or the requirements of a protocol. All of these are choices made here.

## Guesses

- Superclasses: `FlowAction` and `BlankAction` from `Action`, `ClickMetricsEvent` from `MetricsEvent`, from their
  names; a hint is that the app imports an `Identifiable` conformance for `Action` only, while the action dispatcher
  asks for one). Where macOS has a relation that is missing here, a member called through the other class runs with the wrong object layout.
- Protocols have no requirements beyond the imported ones and none is class bound. This includes
  `MediaArtworkProtocol`, and `IntentDispatcher`, `IntentKindTable`, `LanguageSource`, `DeepLinkIntentModel` and
  `FlowActionModel` (which refines `ActionModel`) in JetEngine.
- `DeepLink.attributes` (JetEngine) is ours: the referrer kind needs a place to be kept.
- `Action.id` is an `AnyHashable`.
- The two full screen cover implementations perform `FlowAction`, with their type parameter as the object graph.
- The generic types have no constraints on their parameters.

## Our own cases, strings and keys

Cases that no name shows: `GSKBuildType.release` (what `init()` gives), `StoreTab.Identifier.other` (carries
`playNow`, `playTogether` and `library`, which are imported as static members, not cases) and
`NetworkConnectionMonitor.ConnectionState.unknown` (nothing is monitored, so neither online nor offline is claimed).
Raw values, the tabs bag key, the window identifiers, the defaults keys, the metrics field names and every text a
person can see are ours.

## Behaviour

- There is no Games service, account or store behind this framework. With it the app's names resolve; it does not make
  the app work.
- The app's views (`AppView`, `BootstrapView`, `ImpedimentFlowView` and the rest) show one line saying that Games is
  not available. The content closures they are given are never called: there is no `BootstrapResult`, and no one is
  signed in. `BootstrapView` does set `isBootstrapping` to false when it appears.
- The `View` modifiers return the view as it is. The action dispatchers have nothing added, so every action is
  unsupported. No pending deep link, app state or source application is reported.
- `intentDispatcher()` and `postGamesMapEvent` throw our own error.
- `AVAudioSession.set` changes nothing and calls its completion, which carries no result.
- A stub logs its name once.

Test: `tests/gamestorekit.swift`, against this module.
