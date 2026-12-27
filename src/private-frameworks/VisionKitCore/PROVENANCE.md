# VisionKitCore.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (version `A`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not VisionKitCore behavior.

| Fact | Source |
|---|---|
| Install name, and the 107 exported names (34 classes, 34 metaclasses, 39 other symbols) | Static Mach-O export metadata from a macOS dyld shared cache (names only) |
| Superclass chain of each of the 34 classes | Public objc runtime on a hosted macOS 26.7.3 runner (not a Darling guest), run 51956038802 of `cristim/darling` |
| 32 symbols in `__TEXT` and 7 outside it | `dlsym` and segment bounds, same run |
| Values of the 7 `NSString` constants | Same run |
| 20 of the `__TEXT` symbols are functions returning `NULL` with no side effects | GUESS: signatures, behaviors, and whether they are functions or read-only data are unknown. A caller expecting a floating-point or struct return gets an undefined value |
| The other 12 `__TEXT` symbols (`VKCImageRemoveBackground*`, `VKMMininumQuadSideLength`, `VKMMultiplyQuadSideLengthScaler`, `VKMenuTag*`) are `const long` constants equal to 0 | GUESS from the names: types and values are unknown |
| `compatibility_version` and `current_version` `1.0.0` | GUESS: placeholders, the real values are not known |
| Linked libraries | Chosen for what the stub itself needs; not a claim about Apple's load commands |
| Forwarding behavior | Darling repository convention |

Known gap: the original has one more export, a Swift symbol whose name is not known. It is not defined here.

No Apple private headers, disassembly, decompilation, or class dumps were consulted.
No ivars, methods, properties, or protocols beyond forwarding are declared; those of the real classes are unknown.
