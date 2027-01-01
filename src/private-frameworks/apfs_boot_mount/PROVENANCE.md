# apfs_boot_mount.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52051818330](https://github.com/cristim/darling/actions/runs/52051818330),
[run 52052651707](https://github.com/cristim/darling/actions/runs/52052651707),
[run 52053635272](https://github.com/cristim/darling/actions/runs/52053635272).

| Fact | Status |
|---|---|
| Results of the two functions | macOS gave `ENOTSUP` on the runner, an Intel Mac, for 14 calls of each with names of disks, a name that is no disk, `/` or nothing, and changed no buffer |
| Their arguments, and results on a Mac with Apple silicon | unknown |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
