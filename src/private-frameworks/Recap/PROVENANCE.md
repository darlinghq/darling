# Recap.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (version `A`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not Recap behavior.

| Fact | Source |
|---|---|
| Install name, and the 101 exported names (40 classes, 40 metaclasses, 21 other symbols) | Static Mach-O export metadata from a macOS dyld shared cache (names only) |
| Superclass chain of each of the 40 classes | Public objc runtime on a hosted macOS 26.7.3 runner (not a Darling guest), run 51956038802 of `cristim/darling` |
| 18 symbols in `__TEXT` and 3 outside it | `dlsym` and segment bounds, same run |
| `kRPCEventStreamErrorDomainFile` is `@"ReCapFileErrorDomain"` | Same run |
| `RCPLoggingSubsystem` (reading it as an object crashed) and `_CLTLogLevel` (not an `NSString`) | Same run; types and values unknown. Defined as `""` and `0` (GUESS) |
| The 18 `__TEXT` symbols are functions returning `NULL` with no side effects | GUESS: signatures, behaviors, and whether they are functions or read-only data are unknown. A caller expecting a floating-point or struct return gets an undefined value |
| `compatibility_version` and `current_version` `1.0.0` | GUESS: placeholders, the real values are not known |
| Linked libraries | Chosen for what the stub itself needs; not a claim about Apple's load commands |
| Forwarding behavior | Darling repository convention |

No Apple private headers, disassembly, decompilation, or class dumps were consulted.
No ivars, methods, properties, or protocols beyond forwarding are declared; those of the real classes are unknown.
