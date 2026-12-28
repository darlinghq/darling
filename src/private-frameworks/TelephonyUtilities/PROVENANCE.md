# TelephonyUtilities.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed from outside with the public `JSONDecoder` and `FileManager` on macOS 26.7.3 (x86_64, hosted
runners): [run 51998541980](https://github.com/cristim/darling/actions/runs/51998541980),
[run 51998909611](https://github.com/cristim/darling/actions/runs/51998909611),
[run 51999974779](https://github.com/cristim/darling/actions/runs/51999974779) (the test of the Swift API),
[run 52001229247](https://github.com/cristim/darling/actions/runs/52001229247) (classes and constants).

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
| `TUBlocklistURL` is a function without arguments that returns an `NSURL` of the scheme `x-apple.systempreferences` | measured ([run 52208269448](https://github.com/cristim/darling/actions/runs/52208269448)) |
| The rest of that address | unknown, left out here |
| 10 other functions that programs import | missing here |
| Dylib versions `1.0.0` | guess |
