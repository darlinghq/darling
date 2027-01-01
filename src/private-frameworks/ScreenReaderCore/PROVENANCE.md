# ScreenReaderCore.framework provenance

A private framework of macOS. Here it has the 175 names that VoiceOver Utility imports. Names, kinds, lengths of the texts and
whether a guess is equal were observed with `dlsym`, public types and the public Objective-C runtime on macOS 26 (x86_64, hosted runner).

| Fact | Status |
|---|---|
| Eight classes and their superclasses, two of which the application does not import | names imported by the application or given by the runtime, [run 52152195207](https://github.com/cristim/darling/actions/runs/52152195207) |
| Methods of the classes | not known: they log every message that `NSObject` does not have |
| 111 texts | guessed from the names; macOS only told that the guesses are equal, [run 52152195207](https://github.com/cristim/darling/actions/runs/52152195207), [run 52152721706](https://github.com/cristim/darling/actions/runs/52152721706) |
| 54 texts, `NAME(...)` in `ScreenReaderCore.m` | unknown, only the lengths were recorded, [run 52152195207](https://github.com/cristim/darling/actions/runs/52152195207). For 22 of them one guess was not equal, [run 52152721706](https://github.com/cristim/darling/actions/runs/52152721706). Here the texts are the names of the constants |
| `SCRCSharedConfiguration` is null until the first message to `SCRCConfiguration`, which sets it | measured, [run 52152721706](https://github.com/cristim/darling/actions/runs/52152721706) |
| It is a `SCRCConfiguration` | measured, [run 52153734257](https://github.com/cristim/darling/actions/runs/52153734257) |
| `SCRCDebugPrint` is a function | measured, [run 52152195207](https://github.com/cristim/darling/actions/runs/52152195207); its arguments are not known, here it only logs |
| Dylib versions `1.0.0`, 64-bit only | guess |
