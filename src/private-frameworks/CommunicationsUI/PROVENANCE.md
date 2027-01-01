# CommunicationsUI.framework provenance

There is no public documentation. The names come from the import records of FaceTime and Phone. Kinds, superclasses and
sizes were measured by name with public runtime functions on macOS 26 (x86_64, hosted runner, Mac Catalyst):
[run 52202890631](https://github.com/cristim/darling/actions/runs/52202890631).

| Fact | Status |
|---|---|
| `GlassDimmingView` is a UIView, `GradientValues` takes 41 bytes | measured |
| Fields and numbers of `GradientValues`, numbers of `videoMatrix` | guess, our own |
| Layout of `CAColorMatrix` | four rows of five floats, as WebKit's open source declares it |
| `PlatformValue` in a Mac Catalyst program (iPad idiom; the Mac idiom is not measured): the macOS value, else the default; the others are not evaluated | [measured](https://github.com/cristim/darling/actions/runs/52204041542) |
| The view does not draw its matrix and gradient | known difference, logged |
| Cases of `FilterMenuViewModel.Action` other than `calls` | unknown, missing |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
