# Restore.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52051818330](https://github.com/cristim/darling/actions/runs/52051818330),
[run 52053635272](https://github.com/cristim/darling/actions/runs/52053635272).

| Fact | Status |
|---|---|
| `RestoreOperation` | never called on macOS. Arguments and result are unknown, it ends the program |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
