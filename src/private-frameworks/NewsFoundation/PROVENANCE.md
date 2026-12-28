# NewsFoundation.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52069649297](https://github.com/cristim/darling/actions/runs/52069649297),
[run 52069755725](https://github.com/cristim/darling/actions/runs/52069755725),
[run 52070887191](https://github.com/cristim/darling/actions/runs/52070887191).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured |
| Methods of the classes | unknown, except for `NFUnfairLock` they are stubs that log every message that their superclass does not have |
| `NFUnfairLock` | conforms to `NSLocking`, [run 52069755725](https://github.com/cristim/darling/actions/runs/52069755725). That it wraps an `os_unfair_lock`, and that it has no other methods, are guesses from the name |
| `NFInternalBuild` | NO, [run 52069755725](https://github.com/cristim/darling/actions/runs/52069755725) |
| `NFDeviceHasExtendedColorDisplay` | YES on the runner, [run 52069755725](https://github.com/cristim/darling/actions/runs/52069755725). Here NO, a stub that does not ask the displays |
| `NFDevicePlatform` | the same text at each call, [run 52069755725](https://github.com/cristim/darling/actions/runs/52069755725), equal to `hw.machine`, [run 52070887191](https://github.com/cristim/darling/actions/runs/52070887191) |
| `zalgo` | the same dispatch queue at each call, not the main one, [run 52069755725](https://github.com/cristim/darling/actions/runs/52069755725). Blocks on it run one after the other, [run 52070887191](https://github.com/cristim/darling/actions/runs/52070887191). On macOS promises may treat it in a special way, which is not known |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
