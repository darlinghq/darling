# AccountsUI.framework Clean-Room Provenance

Minimal Darling implementation (version `A`). Provides link/load compatibility, `<darling-stub-forwarding.h>` forwarding, and `ACUISetupManagerViewController` setup state accessors, not full AccountsUI behavior.

| Fact | Source |
|---|---|
| Install name, and the 54 exported names (21 classes, 21 metaclasses, 12 other symbols) | Static Mach-O export metadata from a macOS dyld shared cache (names only) |
| Superclass chain of each of the 21 classes | Public objc runtime on a hosted macOS 26.7.3 runner (not a Darling guest), run 51956038802 of `cristim/darling` |
| 11 symbols in `__TEXT` and `ACUIUID` outside it, and the value of `ACUIUID` | `dlsym` and segment bounds, same run |
| The 9 `ACUI*` symbols in `__TEXT` are functions returning `NULL` with no side effects | GUESS: signatures, behaviors, and whether they are functions or read-only data are unknown. A caller expecting a floating-point or struct return gets an undefined value |
| `AccountsUIVersionNumber` (`double`, 0) and `AccountsUIVersionString` (`unsigned char[]`, empty) | GUESS: the names and types Xcode generates for a framework; the values are unknown |
| `compatibility_version` and `current_version` `1.0.0` | GUESS: placeholders, the real values are not known |
| Linked libraries | Chosen for what the stub itself needs; not a claim about Apple's load commands |
| Forwarding behavior | Darling repository convention |

No Apple private headers, disassembly, decompilation, or class dumps were consulted.
Zero ivars are added. `ACUISetupManagerViewController` implements `setCancelWillQuit:`/`cancelWillQuit` and `setDataclassFilter:`/`dataclassFilter` (setter selectors observed in Darling guest Mail startup; associated-object state storage and getters are GUESS). No other methods, properties, or protocols beyond forwarding are declared.
