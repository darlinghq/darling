# CallHistory.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52057175023](https://github.com/cristim/darling/actions/runs/52057175023),
[run 52057317714](https://github.com/cristim/darling/actions/runs/52057317714).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Texts of 13 constants | guessed from their names; macOS only told that the guesses are equal, [run 52057175023](https://github.com/cristim/darling/actions/runs/52057175023) |
| 12 integers | read with `dlsym` after `getsectiondata` showed that they are in `__TEXT,__const`, [run 52057175023](https://github.com/cristim/darling/actions/runs/52057175023) |
| Width of the integers | inferred: 32 bits for `kCHCallStatus...` and `kCHCallType...`, 64 bits for the other one. The run read 8 bytes at each address: for the first eleven the upper half was not zero, so only the lower 4 bytes are the value |
| `CHSynchronizedLoggable` | the measured superclass of `CHManager` |
| Swift types (`RecentCall`, `CallFetchRequest`, `CallPredicate`, `CallStatus`, `HandleType`, `ServiceProvider`, `EmergencyMediaItem`, `EmergencyMediaType`, `VerificationStatus`, `CallerIDAvailability`, `Handle`, `TTYType`, `MediaType`), 71 imported Swift symbols, linking `libswiftCore` and `libswiftFoundation` | names, signatures, and protocol conformances from demangled application import records (`swift-demangle`); fallback cases (`CallStatus.unknown`, `ServiceProvider.unknown`, `VerificationStatus.unknown`, `CallerIDAvailability.available`), public initializers, value-field `Equatable`/`Hashable` on `Handle`/`RecentCall`, and `description` wording are `guess`, not yet measured on macOS 26 |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
