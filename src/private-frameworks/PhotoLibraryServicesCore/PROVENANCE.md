# PhotoLibraryServicesCore.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52073643792](https://github.com/cristim/darling/actions/runs/52073643792),
[run 52073796695](https://github.com/cristim/darling/actions/runs/52073796695),
[run 52074686645](https://github.com/cristim/darling/actions/runs/52074686645).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured, [run 52073643792](https://github.com/cristim/darling/actions/runs/52073643792) |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Texts of the constants | guessed; macOS only told that the guesses are equal, [run 52073796695](https://github.com/cristim/darling/actions/runs/52073796695) |
| The 22 functions `PL...GetLog` | each gives its own log, the same at each call, [run 52073796695](https://github.com/cristim/darling/actions/runs/52073796695). Subsystem and categories are guesses |
| `PLHasInternalUI`, `PLIsLockdownMode`, `PLDebugEnableCoreDataMultithreadedAsserts` | NO on the runner, [run 52073796695](https://github.com/cristim/darling/actions/runs/52073796695). Always NO here |
| `PLDeviceSupportsEnhancedVisualSearch` | YES on the runner, [run 52073796695](https://github.com/cristim/darling/actions/runs/52073796695). Here NO, as there is no server for it |
| The three settings (`PLSet...` and what reads them) | the values of a new user and that a change is read back, [run 52073796695](https://github.com/cristim/darling/actions/runs/52073796695). Where they are kept is a guess |
| `pl_dispatch_on_main_queue` | at once on the main thread, without waiting on another one, [run 52073796695](https://github.com/cristim/darling/actions/runs/52073796695) |
| `PLMakeIndicatorFileExistAtPath`, `PLDoesIndicatorFileExistAtPath` | an empty file, [run 52073796695](https://github.com/cristim/darling/actions/runs/52073796695). That the first one has no result is a guess |
| The four `...LocalizedFrameworkString...` | give a key back that macOS does not know, [run 52073796695](https://github.com/cristim/darling/actions/runs/52073796695). Here all keys. The second argument is a guess |
| `PLGetSandboxExtensionToken`, `PLLocalizedCountDescription`, `PLLocalizedKeyForAssetType` | arguments and results are not known. They log and return NULL |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
