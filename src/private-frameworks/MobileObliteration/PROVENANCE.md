# MobileObliteration.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52051818330](https://github.com/cristim/darling/actions/runs/52051818330),
[run 52051978351](https://github.com/cristim/darling/actions/runs/52051978351),
[run 52053635272](https://github.com/cristim/darling/actions/runs/52053635272).

| Fact | Status |
|---|---|
| Texts of the three constants | guessed from their names; macOS only told whether a guess is equal, [run 52051978351](https://github.com/cristim/darling/actions/runs/52051978351) |
| `Mobile_Obliterate_IsSupported` | macOS gave 0 on the runner, here it is always 0 |
| `Mobile_Obliterate` | never called on macOS. Arguments and result are unknown, it ends the program |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
