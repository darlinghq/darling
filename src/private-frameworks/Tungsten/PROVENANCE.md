# Tungsten.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905),
[run 52081629082](https://github.com/cristim/darling/actions/runs/52081629082).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured, [run 52079404905](https://github.com/cristim/darling/actions/runs/52079404905). Not imported, only measured as superclasses: `PXGCGImageTextureProvider`, `PXGTextureProvider` |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Functions | unknown, they log and return an empty rectangle or NULL. That the result of `PXGAXElementResolvedFrameInContentCoordinateSpace` is a rectangle is a guess |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
