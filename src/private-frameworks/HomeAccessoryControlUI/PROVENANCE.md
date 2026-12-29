# HomeAccessoryControlUI.framework provenance

A private framework of macOS for Mac Catalyst. It has the 27 names that the Home application imports. All are Swift names.

| Fact | Status |
|---|---|
| 27 Swift names: types, labels and result types | from the imported names, demangled with `swift-demangle`, [run 52165081243](https://github.com/cristim/darling/actions/runs/52165081243) |
| The Swift names are exported | a build of these sources with Xcode on x86_64 and arm64 (`nm`), and `dlsym` on x86_64 for Apple's library and ours, [run 52172281756](https://github.com/cristim/darling/actions/runs/52172281756). The hosted build for Darling has them too, on x86_64 and arm64, [run 52174806124](https://github.com/cristim/darling/actions/runs/52174806124) |
| `AccessoryControlViewController` is generic | from the class names of subclasses in HomeUI, [run 52165081243](https://github.com/cristim/darling/actions/runs/52165081243). Its constraints are not known, here it has none. `UIViewController` as its superclass is our simplification: macOS has a hosting controller between them |
| What the types do | nothing, they log. `allows` gives false, lists are empty, optional results are nil. The other cases of the enums and the returned values: guess |
| `CGRect.center` | the middle of the rectangle, guess from the name |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
