# ScreenSharing.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52073643792](https://github.com/cristim/darling/actions/runs/52073643792),
[run 52076985716](https://github.com/cristim/darling/actions/runs/52076985716),
[run 52077520581](https://github.com/cristim/darling/actions/runs/52077520581).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured, [run 52073643792](https://github.com/cristim/darling/actions/runs/52073643792). Not imported, only measured as superclasses: `SSCredentials`, `SSInputEvent` |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Texts of `kSSDeviceInfoDeviceEnclosureColor`, `kSSDeviceInfoDeviceHousingColor`, `kSSDeviceInfoDeviceIdentifier` | guessed; macOS only told that the guesses are equal, [run 52076985716](https://github.com/cristim/darling/actions/runs/52076985716) |
| Text of `kSSDeviceInfoDeviceEnclosureRGBColor` | unknown, 23 characters. It is not equal to our guess, so here it is the name of the constant |
| `gSSZoomTable` | not in the read-only constants and not a string, [run 52073643792](https://github.com/cristim/darling/actions/runs/52073643792). Its type, size and values are not known and were not asked, here it is 256 bytes of zeros |
| `SSIsInternalBuild` | NO, [run 52076985716](https://github.com/cristim/darling/actions/runs/52076985716) |
| `SSGetScreenSharingApplicationSupportFolder` | a string that is not equal to the one here, [run 52076985716](https://github.com/cristim/darling/actions/runs/52076985716), and an absolute path, [run 52077520581](https://github.com/cristim/darling/actions/runs/52077520581). The folder here is our own choice |
| `setupTimebase` | returns, [run 52076985716](https://github.com/cristim/darling/actions/runs/52076985716). What it does is not known, here it only logs its first call |
| `TSPreferencesCopyAppValue`, `TSPreferencesCopyValue` | abort with the arguments of the `CFPreferences` functions of similar name, [run 52076985716](https://github.com/cristim/darling/actions/runs/52076985716). They log and return NULL |
| The `ardlog` functions, `SSSetRFBPacketLogging`, `AskToCancelFileActiveFileTransfers` | not called on macOS, arguments and results are not known. They log, those that may be called often only once, and return NULL |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
