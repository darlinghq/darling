# TelephonyUtilities.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed from outside with the public `JSONDecoder` and `FileManager` on macOS 26.7.3 (x86_64, hosted
runners): [run 51998541980](https://github.com/cristim/darling/actions/runs/51998541980),
[run 51998909611](https://github.com/cristim/darling/actions/runs/51998909611),
[run 51999974779](https://github.com/cristim/darling/actions/runs/51999974779) (the test of the Swift API),
[run 52001229247](https://github.com/cristim/darling/actions/runs/52001229247) (classes and constants),
[run 52004685986](https://github.com/cristim/darling/actions/runs/52004685986) and
[run 52008022713](https://github.com/cristim/darling/actions/runs/52008022713) (functions called with public types),
[run 52015658142](https://github.com/cristim/darling/actions/runs/52015658142) (more phone numbers),
[run 52017309401](https://github.com/cristim/darling/actions/runs/52017309401) (other home countries),
[run 52018867866](https://github.com/cristim/darling/actions/runs/52018867866) (the test of the functions).

| Fact | Status |
|---|---|
| Names and types of the three `RecordingMetadata` properties, `Decodable`, `composeRecording(from:)` | from the imported names |
| `RecordingMetadata` needs the keys `locale`, `startTimeStamp`, `localHandle` and `remoteHandle`; null is an error, other keys are ignored | measured |
| `locale` and the handles are strings, `startTimeStamp` is a `Date` | measured |
| `composeRecording(from:)` returns without an error and changes no files for a missing path, an empty directory, a text file, m4a files, directories of m4a files and a web URL | measured |
| `composeRecording(from:)` with a real call recording | unknown, not tried |
| The names of the classes and constants | from the imported names, measured |
| Superclass of each class, text of each string constant | measured |
| Methods of the classes | unknown, they are stubs that log every message |
| When the notifications are posted | unknown, never posted |
| Results of `TUBundle`, `TUHomeCountryCode`, `TUStringKeyForNetworkAndProduct`, `TUCallScreeningRTTEnabled`, `_TUIsInternalInstall`, `_TUAssertShouldCrashApplication` | measured; the last three may depend on the machine |
| `TUBlocklistURL` is a function without arguments that returns an `NSURL` of the scheme `x-apple.systempreferences` | measured ([run 52208269448](https://github.com/cristim/darling/actions/runs/52208269448)) |
| The rest of that address | unknown, left out here |
| `TUAddLocalNSObserver` takes an observer, a selector, a name and an object | measured |
| `TUCountryCodeForIncomingCall` gives the home country for nil and for an object that is not a call | measured; for a real call unknown |
| `TUFormattedPhoneNumber` for the countries `us` and `ca` and for numbers that begin with +1 | measured for the inputs of the test, the rule between them is inferred |
| `TUFormattedPhoneNumber` without a country formats like in the US, also when the home country is another one | measured |
| `TUFormattedPhoneNumber` for other countries, 011 and other service codes | macOS formats many of them; here numbers that begin with + only get single spaces between their groups, the rest lose spaces and punctuation |
| `TUFormattedPhoneNumber` with an empty country only removes spaces and punctuation | measured for one number; the same for an unknown country is inferred |
| `TUFormattedPhoneNumber` gives the formatted text of a `CFPhoneNumber` | inferred, the results are the same for the inputs measured with both |
| Argument of `TUNumberToDial` | unknown, it logs the call and returns nil |
| `TUHandle` keeps a type and a value (`initWithType:value:`, `value`, `type`) | guess, after CallKit's public `CXHandle` |
| Dylib versions `1.0.0` | guess |
