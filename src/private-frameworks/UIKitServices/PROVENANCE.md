# UIKitServices.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26 (x86_64, hosted
runner).

| Fact | Status |
|---|---|
| `UISColorLuminance` | Y of XYZ with the white point D50: 0.2225, 0.7169 and 0.0606 for red, green and blue of sRGB, alpha is ignored, at most 1, [run 52118576416](https://github.com/cristim/darling/actions/runs/52118576416) and [run 52121118617](https://github.com/cristim/darling/actions/runs/52121118617). It traps for NULL, here it logs and gives 0. CMYK depends on the profile: macOS gave 0.1698 for magenta, which was not compared |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
