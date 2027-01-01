# AppStoreKit: where each part comes from

AppStoreKit is a private framework that the App Store links. Nothing here comes from Apple's headers, binaries, cache
libraries or disassembly, and nothing was read from the application except the names its main executable imports.

## What was read

| What | Where it is used |
|---|---|
| The names that the App Store's own main executable imports from AppStoreKit (all 4451 checked against that executable's import table with `llvm-nm -um`, arm64e) | `generator/names.txt`, and through it every declaration |
| Darling's own code: JetEngine, JetUI, GameCenterUI, AppleMediaServicesUI, FeatureFlags and the AppState overlay | types that the declarations name |
| A run on a hosted Mac that asked the runtime, by name, for the size of `any P` (darling CI run 53081395573, macOS 26.6) | `generator/protocol-sizes.txt` |
| The layout of Swift class metadata, as Swift's public sources give it | `src/ASKGuard.c` |
| Runs of our own stub builds of AppStoreKit under Darling, watched from outside (runs b121 to b142 of lane cl-macos-apps) | below |

From our runs: `+[ASKRebootstrapCoordinator sharedCoordinator]` was seen in our crash log of run b137, and
`registerAppBootstrapHandler:` in the log of our stub in run b138. The argument registers of the `ASKCommerce*` and
`ASKBuildType*` C functions were seen in our logging stub in runs b130 to b138; C names carry no types, so their
argument and result types are our reading of that. The runs stopped at `localizedString(_:comment:)`,
`BootstrapPendingClosuresHandler.init`, `ManagedRestriction.isEnabled`, `RenderPipelineDiagnostics.Recorder.init` and
`CGSize.aspectRatio`, which is why those have bodies.

## What the names give, and what they don't

A Swift name gives the declaration: type, member, parameter types and labels, generic constraints. It does not give
bodies, stored layout, default arguments, raw values, the order of enumeration cases, superclasses or whether a member
is final. The generator chooses those, and writes every choice to `UNDECIDED.tsv` next to the generated source.
One imported name is spelled differently by the compiler here; `generator/aliases.txt` exports it under both.
`generator/show.py` prints that source.

Protocols: the run above measured the 111 protocols whose descriptor the App Store imports (110 of AppStoreKit and
`JetEngine.ImpressionsTracker`): 68 are class bound and 43 are not. A size of 16 does not tell `AnyObject` from a
superclass bound; `AnyObject` is declared, which is a guess for the protocols that a view or view controller adopts.
For the 14 AppStoreKit protocols that were not asked, `generator/tables.py` gives the guess and its reason.

## Superclasses

The imported names give the class that declares each member, and for seven classes, through an imported Objective-C
metaclass, that there is an Objective-C ancestor. We found nothing in them that shows one class of AppStoreKit to
inherit from another. One such relation is declared all the same, a guess from the two names:
`EventIgnoringBackgroundView` from `BackgroundView`. The Objective-C superclasses in `generator/tables.py` are guesses
too.

Where macOS has a relation that is missing here, the application calls a member of one class on an object of another.
The compiled member would use that object's method table and fields as its own. `generator/guard.py` therefore makes
every exported function of a class that takes an object or a class as self check it, and stop with the function's name
unless it is of the declaring class or a subclass. The witnesses of a class's protocol conformances check the class the
conformance is used for. The framework is compiled without the merging of equal functions, which would send a correct
call of one class to the check of another; `guard.py` fails the build on such a jump, and on an imported member of a
class that takes self and has no check.

Several cases are not caught (the first four seen on small test libraries):

- overrides. An application class that overrides a method of an ancestor we don't declare can have its override run,
  with no message, when another method is called: one of the declared superclass, or one the application class adds;
- `super` calls to an ancestor we don't declare, which can crash or run another method;
- protocol witnesses used on an object that the caller holds as the declared class: the witness is given that class,
  not the object's;
- objects passed as arguments, which are not checked;
- casts (`as?`, `is`), which answer no without a message.

## What we chose

- All strings are our own: user-visible texts, notification names, the build types, the resource and system image URL
  schemes (`darling-resource`, `darling-system-image`). Preference and payload keys equal to the name of their constant
  are guesses.
- The bits of `RectCorner`, layout numbers and the defaults of the bag are our own.
- Questions about restrictions take the answer that claims least, and log: no managed restriction is reported (Darling
  has no device management that could set one), there is no shop demonstration mode, and changing the account is
  restricted (there is no account).

## Behaviour

- A member that has no body stops the program and says that it is not implemented in Darling.
- A body that does nothing or answers "nothing" logs once that it is a stub.
- Nothing reports a sign-in, a purchase or a licence as successful. `ASKBootstrapV2.start` fails with our own error.
- There is no store behind this framework. With it the App Store's names resolve; it does not make the App Store work.
