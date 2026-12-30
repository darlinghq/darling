# NetAppsUtilitiesUI.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52051818330](https://github.com/cristim/darling/actions/runs/52051818330),
[run 52055702641](https://github.com/cristim/darling/actions/runs/52055702641).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| `+[UIView _naui_beginDebuggingAutolayout]` | zero-colon selector name observed from an unresolved Objective-C send at runtime; `NetAppsUtilitiesUI` ownership (inferred from `_naui_`), `NAUIAutolayoutDebugging` category name, `void` return type, and no-op behavior are guesses not yet measured on macOS |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
