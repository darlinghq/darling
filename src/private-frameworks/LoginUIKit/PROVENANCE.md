# LoginUIKit.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner): [run 52029439842](https://github.com/cristim/darling/actions/runs/52029439842), [run 52029892246](https://github.com/cristim/darling/actions/runs/52029892246),
[run 52030740650](https://github.com/cristim/darling/actions/runs/52030740650).

| Fact | Status |
|---|---|
| Name and superclass of `LUI2MultiWindowController` | from the imported names, measured |
| Result of `LUICreateImageOfSizeFromCGImage`: class, size, sizes with one or two zeros, NULL, autoreleased | measured |
| Sizes below zero | macOS gave 50 x 50 for -10 x 10 and 100 x 100 for -200 x 10; not copied |
| Arguments of `LUICopyDesktopPictureForScreenLock` | unknown; with three NULLs macOS returned a `CGImage` of the size of the screen, here it logs the call and returns NULL |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
