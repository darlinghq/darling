# TSReading.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26 (x86_64, hosted
runner, as a Mac Catalyst program).

| Fact | Status |
|---|---|
| `TSDBitmapContextCreate` | arguments, format, padding of the rows to 32 bytes and origin for the options 0 to 15, [run 52121118617](https://github.com/cristim/darling/actions/runs/52121118617); sizes that are not whole numbers (rounded up), 0 and negative ones (no context), and the option 16, [run 52125086905](https://github.com/cristim/darling/actions/runs/52125086905) |
| 16 bits (options 5 and 13) | missing: CoreGraphics of Darling has no such bitmap context, so they give NULL and a message in the log |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
