# Navigation.framework provenance

There is no public documentation. The names come from the import records of Maps, the only application seen to use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted runner).
No headers, instruction listings, or method or instance variable lists were read.

| Fact | Status |
|---|---|
| Superclasses of the 34 classes, text of the strings with a measured value | measured, [run 52032006205](https://github.com/cristim/darling/actions/runs/52032006205) |
| Results of the state and transport functions | measured for -1 to 13. The log was deleted, because it also held texts of macOS; the cases in `tests/src/navigation.m` were checked again in [run 52035565078](https://github.com/cristim/darling/actions/runs/52035565078) |
| `CLCoordinateEqualToCoordinateEpsilon`, `MNLocaleDidChangeNotification` | measured, [run 52034571341](https://github.com/cristim/darling/actions/runs/52034571341) |
| Signatures of these functions | inferred from the names and confirmed by sensible results |
| Results of `MNInstructionsShortPromptTypeForManeuver` | a stub: it logs the call and gives 0, macOS has other results for most maneuvers |
| Results of the state and transport functions for other numbers | guess: as for the largest measured ones |
| `MNHeadphonesAreInUse` | a stub: NO, as measured on a machine without headphones |
| `MNInstructionsCalculateDistanceUnits` | unknown, a stub that returns 0 |
| Text of `MNErrorDomain` | guess: the name itself |
| Contents and size of the settings (`NavigationConfig_*`) | unknown, two empty pointers |
| `MNRealtimeUpdate`, `MNTransitInstruction` | measured as superclasses, their own superclass is a guess |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have |
| Dylib versions `1.0.0`, 64-bit only | guess |
