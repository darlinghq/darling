# NetAppsUtilities: where the facts about NAScheduler come from

Clean-room: no Apple code, header or disassembly was read. The other parts of this framework state their source in the
header.

| Fact | Source |
|---|---|
| `+globalAsyncScheduler` | The Home application sent it when it ran in Darling |
| `+mainThreadScheduler`, `+immediateScheduler`, `-performBlock:`, `-afterDelay:performBlock:`, `cancel` | Our guesses, which exist on macOS 26 ([run](https://github.com/cristim/darling/actions/runs/52210445692)) |
| Each class method returns the same object every time, which is not an `NAScheduler` | The same run |
| On which thread a block runs, whether it ran before the method returned, and that a delayed block can be canceled except with the immediate scheduler | The same run |
| A delayed block of the immediate scheduler has run when the method returns; the main thread's scheduler does not wait on another thread; blocks of the global scheduler run at the same time; all three from another thread | [Test on macOS 26](https://github.com/cristim/darling/actions/runs/52216495243) |
| That the global scheduler uses the shared global queue, and its priority | guess, marked `GUESS:` |
| `-[NSMutableArray na_safeAddObject:]` | selector name observed at runtime; `NetAppsUtilities` ownership (inferred from `na_` prefix), category name, and nil-ignoring behavior are unmeasured guesses |

`performCancelableBlock:` exists on macOS too. It is missing here, because the block's parameters are not known.
