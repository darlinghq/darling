# PhotoFoundationLegacy.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52073643792](https://github.com/cristim/darling/actions/runs/52073643792),
[run 52073796695](https://github.com/cristim/darling/actions/runs/52073796695),
[run 52073904060](https://github.com/cristim/darling/actions/runs/52073904060),
[run 52074686645](https://github.com/cristim/darling/actions/runs/52074686645).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured, [run 52073643792](https://github.com/cristim/darling/actions/runs/52073643792). Not imported, only measured as superclasses: `PFCachePolicy`, `PFDispatchQueueExtension`, `PFInitializationWorkItemTrigger`, `PFMulticaster`, `PFWeakContainer` |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Texts of the constants | guessed; macOS only told that the guesses are equal, [run 52073643792](https://github.com/cristim/darling/actions/runs/52073643792) |
| `PFDateRangeStringRepresentationControllerNonExpiringTimeInterval` | read with `dlsym` in the read-only constants, [run 52073796695](https://github.com/cristim/darling/actions/runs/52073796695) |
| `pf_dispatch_seconds`, `PF_runOnce` | measured, [run 52073796695](https://github.com/cristim/darling/actions/runs/52073796695). Very long times count as never, a guess |
| `PFMainRunLoopPerformAsync`, `PFMainRunLoopPerformAfter` | run later on the main thread, [run 52073796695](https://github.com/cristim/darling/actions/runs/52073796695). The run loop modes are a guess |
| `PFCMTimeRangeDescription` | the text of a valid range is equal to that of the public `CMTimeRangeCopyDescription`, [run 52073796695](https://github.com/cristim/darling/actions/runs/52073796695). Other ranges: guess |
| `PFInitializationSetAdditionalClasses` | arguments and result are not known. It logs and returns NULL |
| `_PFThreadName` | crashed without arguments, [run 52073796695](https://github.com/cristim/darling/actions/runs/52073796695), and with an `NSThread` or a `pthread_t`. With a buffer and its size it returned and the buffer was empty, [run 52073904060](https://github.com/cristim/darling/actions/runs/52073904060). So it may write into a buffer. Here it logs, writes nothing and returns NULL |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
