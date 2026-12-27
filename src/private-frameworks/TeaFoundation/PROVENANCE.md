# TeaFoundation.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52059600122](https://github.com/cristim/darling/actions/runs/52059600122),
[run 52059689975](https://github.com/cristim/darling/actions/runs/52059689975),
[run 52060279524](https://github.com/cristim/darling/actions/runs/52060279524).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| `TFAmIBeingDebugged` | measured: NO, and YES after `PT_TRACE_ME`, [run 52059689975](https://github.com/cristim/darling/actions/runs/52059689975). Darling's `sysctl` does not report tracing yet, so the answer there is always NO |
| `TFCallbackScopeAny` | measured: a new object for each call, no string, number or block, [run 52059689975](https://github.com/cristim/darling/actions/runs/52059689975). Its class is unknown, here it is a stub class of Darling. That the caller does not own it is a guess |
| `TFSetupCrashDetector` | measured: four signal handlers and an exception handler, [run 52059689975](https://github.com/cristim/darling/actions/runs/52059689975). It does nothing here |
| `TFCompletedStartup` | it only returned, [run 52059689975](https://github.com/cristim/darling/actions/runs/52059689975). It does nothing here |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
