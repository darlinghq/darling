# PhoneKit.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52046144232](https://github.com/cristim/darling/actions/runs/52046144232),
[run 52046289378](https://github.com/cristim/darling/actions/runs/52046289378),
[run 52046408473](https://github.com/cristim/darling/actions/runs/52046408473),
[run 52047480329](https://github.com/cristim/darling/actions/runs/52047480329).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| `PKRecentsItem` | the measured superclass of `PKMutableRecentsItem` |
| `PHPreferencesGetValueInDomain`, `PHPreferencesSetValueInDomain` | measured, also from another process and with nil |
| `PHDeviceSupportsDualSim`, `PHIsInAirplaneMode` | macOS gave YES and NO on the runner, here they are constant |
| `PHPreferencesGetValue`, `PHPreferencesSetValue` | on macOS a value that was set could not be read back; where it goes is unknown. They log the call |
| `PHFormatDialerLCDViewText` | arguments unknown; macOS gave an empty text for 15 numbers. It logs the call and returns that |
| The same calls to the functions that are not stubs, built on the Mac | gave the same results as macOS, [run 52047480329](https://github.com/cristim/darling/actions/runs/52047480329) |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
