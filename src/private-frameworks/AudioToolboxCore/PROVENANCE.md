# AudioToolboxCore.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52046144232](https://github.com/cristim/darling/actions/runs/52046144232),
[run 52047480329](https://github.com/cristim/darling/actions/runs/52047480329).

| Fact | Status |
|---|---|
| The 15 names that Books and VoiceMemos import | on macOS they are defined here, measured |
| Behavior | that of Darling's AudioToolbox, which is re-exported; it therefore also shows names that macOS may not have here |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
