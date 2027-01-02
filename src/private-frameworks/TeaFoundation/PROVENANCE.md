# TeaFoundation.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior of the C names and facts about types were observed with `dlsym`, public types, the public Swift and
Objective-C runtimes on macOS 26.7.3 (x86_64, hosted runner):
[run 52059600122](https://github.com/cristim/darling/actions/runs/52059600122),
[run 52059689975](https://github.com/cristim/darling/actions/runs/52059689975),
[run 52060279524](https://github.com/cristim/darling/actions/runs/52060279524).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured |
| Methods of the Objective-C classes and protocols | unknown; the classes are stubs that log every message that their superclass does not have |
| `TFAmIBeingDebugged` | measured: NO, and YES after `PT_TRACE_ME`, [run 52059689975](https://github.com/cristim/darling/actions/runs/52059689975). Darling's `sysctl` does not report tracing yet, so the answer there is always NO |
| `TFCallbackScopeAny` | measured: a new object for each call, no string, number or block, [run 52059689975](https://github.com/cristim/darling/actions/runs/52059689975). Its class is unknown, here it is a stub class of Darling. That the caller does not own it is a guess |
| `TFSetupCrashDetector` | measured: four signal handlers and an exception handler, [run 52059689975](https://github.com/cristim/darling/actions/runs/52059689975). It does nothing here |
| `TFCompletedStartup` | it only returned, [run 52059689975](https://github.com/cristim/darling/actions/runs/52059689975). It does nothing here |
| Dylib versions `1.0.0`, 64-bit only | guess |

## Swift names

The declarations follow the mangled names that applications import. Which Swift protocols are class-bound is
measured: `SceneStateMonitor`, `ApplicationStateMonitor` and `ScenePhaseObserver` are, the others are not (sizes of
their existential containers through the public Swift runtime,
[run 52182153330](https://github.com/cristim/darling/actions/runs/52182153330)).
`Lock` is not class-bound either
([run 52190221848](https://github.com/cristim/darling/actions/runs/52190221848), where the 4 tests also pass with
these sources built on the Mac as a module of another name).

Behaviour is guessed; the source comments say where. Models, used through their public documentation only, without
copying code: [Swinject](https://github.com/Swinject/Swinject) (MIT) for dependency injection,
[PromiseKit](https://github.com/mxcl/PromiseKit) (MIT) for promises and `zalgo`, and
[swift-nonempty](https://github.com/pointfreeco/swift-nonempty) (MIT) for `NonEmpty`.

Containers follow what Swinject documents about
[object scopes](https://github.com/Swinject/Swinject/blob/master/Documentation/ObjectScopes.md) (the default "graph"
scope) and [circular dependencies](https://github.com/Swinject/Swinject/blob/master/Documentation/CircularDependencies.md)
(back references are set after the object is stored; a cycle of factories alone is not possible, and here ends the
program with the names of the types). One difference: Swinject never shares value types, and here one resolve shares
them too.

`BackgroundTaskManagerType` is imported but `FrameworkAssembly` registers nothing for it.

Stubs: `EventManager` never runs a block, `StateMachine.fire` always throws, `BridgedAssembly` and
`BridgedBundleAssembly` load nothing. Background fetches and remote notifications answer that there is no data.

Binary coding uses a format of Darling's own, so data written by macOS cannot be read and the reverse. Numbers are
little-endian with a fixed width, strings and collections have their length or count in front as an `Int`, optionals
have a `Bool` in front. `Set` and `Dictionary` are written in no fixed order. For the built-in types a decoder refuses
input that is short, too long or impossible. A trivial type of a client is made from its bytes as they are: an enum or
`Bool` in it with invalid bytes is not detected, and padding bytes are written as they are.

The syntax of URL patterns (`:name` and a last `*`), the order in which processors and handlers are called, and the
layout of descriptions are guesses, as is that descriptions stop 4 deep. A pattern is written decoded, since it is
compared with the decoded parts of a URL. The port of a URL is ignored, and a query item without a value (`?q`) counts
as missing. `URLHandlerPattern.Condition` has no case, since none is imported. `JSON` has
the two cases `array` and `null` beyond the imported ones. `JSONDeserializer` is an empty type with one generic
parameter, both guessed.

More stubs: `NetworkOperation` and the two diagnostic file classes only log, `MockServer` has no port,
`Capabilities.isInternalBuild` is false, `simulateCrash` only logs, `DebugCacheRegistry` registers and removes
nothing, and `AsyncURLHandlerType` has no requirement.

Missing: no imported name. Methods that no imported name shows are not there.
