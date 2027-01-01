# PodcastsUI: where each part comes from

PodcastsUI is a private Mac Catalyst framework that the Podcasts app links. Nothing here comes from Apple's headers,
binaries, cache libraries or disassembly. Read from Apple software: the names that the app's main executable imports
(223 from this framework, those it imports from PodcastsFoundation, to tell the kind of a type this framework
names, and the two case names it imports from JetEngine), and the sizes below. No other source gave a name: no run of the app and no bundled library.

A Swift name gives the declaration: type, member, parameter types and labels, generic constraints. It does not give
bodies, stored layout, superclasses, raw values or the requirements of a protocol. A C name gives not even a type.
All of these are choices made here.

## Measured

A run on a hosted Mac asked the runtime, by name, for the size of `any P` (`cristim/darling` Actions run 53097664611,
branch `ci-proof/podcastsui-protocol-sizes`, macOS 26, a Mac Catalyst program): 16 bytes is a class bound protocol, 40
one that is not.

All nine are 40: `ImageProvider`, `SettingsBridge`, `EpisodeTextInfoProviderProtocol`,
`RecommendationsMetadataProviderProtocol` and `ImageStore` of PodcastsUI; `StorePurchaseDelegate`,
`DownloadedAssetIssueIdentifier`, `Trace` and `NamedDependency` of PodcastsFoundation. Four of the five controls gave
the expected sizes; `Swift.Actor` was not found by name, as in the run made for GameStoreKit.

## Guesses

- Superclasses. `ModalSheet.Action`, `ForegroundSessionPreconnecter` and `ModalSheetWrapper` are Objective-C objects,
  because the app imports only the initializer that runs on an allocated object: `NSObject` for the first two,
  `UIViewController` for the third, from its name and its `contentViewController`.
- Superclasses of the Objective-C classes: `IMExpandingLabel` from `UILabel`, `MTNowPlayingIndicatorView` from
  `UIView`, `MTUIFocusedTouchGestureRecognizer` from `UIGestureRecognizer`, from their names; the others `NSObject`.
- `isMac`, `isPad`, `isTV` and `isTouch` are taken to be functions without arguments that return `BOOL`. If the app
  reads them as variables, it reads code.
- The arguments of `CGRectCenterRectInRect`, `IMRectCenteredXInRectScale`, `IMRectCenteredYInRectScale` and
  `IMRoundToPixel`, and what they do, are taken from their names. A C name gives no signature: if a real one
  differs, the function reads the wrong registers or leaves the caller's result unset, and nothing reports it. At worst,
  on x86_64, where a rectangle is returned through a pointer from the caller, a wrong return type makes the function
  write through a bad address.
- The `kMTCollectionView...` constants are taken to be `CGFloat`, and the other constants to be `NSString *`.
- `preconnect(objectGraph:)` is final because the app calls it directly and not through a dispatch thunk.
- The generic types have no constraints on their parameters.

## Open: layout of value types

Some value types are probably of fixed layout on macOS, because the app imports no metadata accessor for them; ours
are resilient, so calls that pass them by value can fail. Open. The missing accessor is a hint, not proof: a value that
is only passed on needs none either.

- Probably fixed: `ShelfIDBuilder`, `InteractionContext.View`, `MetricsDataConfiguration`, and `MetricsTargetID` of
  PodcastsFoundation.
- Undecided: `SearchResultsGroupID`, `PageRenderContentTypes`.

## Our own cases, strings and values

Each string constant is the name of its symbol; the three spacing values are 10, 10 and 20. Cases that no name shows:
the `unspecified` cases of `InteractionContext` and `GlobalSettingsDeepLinkState.Destination`, and the cases of the
enumerations in `PodcastsUIShims.h`. Some enum cases have one labelled value whose label the symbol does not show:
`flag` and `item` are ours. Raw values, the format of a shelf id, the names of metrics fields, the order in which
`EpisodeTextInfoProvider` picks a text, and every text a person can see are ours.

## Behaviour

- There is no Podcasts service, account, library or player behind this framework. With it the app's names resolve; it
  does not make the app work.
- The Objective-C classes are stubs: the names show no method. A message beyond what the superclass answers gives nil,
  NO or 0 and is logged with its selector. A floating-point or structure result is not set by this.
- The views (`AutoDownloadPicker`, `DownloadPickerLoadingOverlay`) show one line saying that Podcasts is not available.
- `ModalSheetWrapper` shows its content controller and makes no buttons for its actions.
- No artwork is loaded or cached, no episode has an id, no restriction is asked for, `inject(_:named:)` ignores the name,
  metrics events are values that nothing sends, and a `Promise` made with a signpost is never settled by this framework.
- A stub logs its name once.
- A dependency alias resolves the source type from the asking graph and applies the key path (GUESS). An alias on
  itself, or a cycle of aliases, recurses without end.
- An unknown `initWith...:` sent to one of the Objective-C classes returns nil, which Swift may have imported as
  non-optional.
- Real: shelf ids, the content types, the text of a library episode, metrics values, dependency registration, the
  responder chain, view controller containment and presentation.

## Types added to other frameworks

Signatures here name types that Darling did not have yet. JetEngine: `IntentDispatchTimeout`,
`PageIntentInstrumentation`, `PageMetrics.Instruction`. JetUI: `LanguageAwareString`. PodcastsFoundation:
`swift/TypesForPodcastsUI.swift`. Their kind and nesting come from the names; what they hold is ours or nothing.

Test: `tests/podcastsui.swift`, against this module.
