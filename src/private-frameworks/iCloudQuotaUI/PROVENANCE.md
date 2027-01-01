# iCloudQuotaUI.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (version `A`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not iCloudQuotaUI behavior.

| Fact | Source |
|---|---|
| Install name, and the 116 exported names (23 classes, 23 metaclasses, 70 other symbols) | Static Mach-O export metadata from a macOS dyld shared cache (names only) |
| Superclass chain of each of the 23 classes | Public objc runtime on a hosted macOS 26.7.3 runner (not a Darling guest), run 51956038802 of `cristim/darling` |
| 5 symbols in `__TEXT` and 65 outside it | `dlsym` and segment bounds, same run |
| Values of the 65 `NSString` constants | Same run |
| `ICQInternetPrivacyViewModelStatusDescription` and the two `NSPPrivacyProxy*` symbols are functions returning `NULL` | GUESS: signatures, behaviors, and whether they are functions or read-only data are unknown |
| The two `ICQUIBRCellularConstraintState*` symbols are `const long` constants equal to 0 | GUESS from the names: types and values are unknown |
| `compatibility_version` and `current_version` `1.0.0` | GUESS: placeholders, the real values are not known |
| Linked libraries | Chosen for what the stub itself needs; not a claim about Apple's load commands |
| Forwarding behavior | Darling repository convention |

Known gaps:
- The original has 328 more exports, Swift symbols whose names are not recorded here. They are not defined.
- The three `_TtC13iCloudQuotaUI*` classes are plain Objective-C classes with those runtime names, without Swift metadata or behavior. `NSStringFromClass` returns the mangled name for them, where a real Swift class gives `iCloudQuotaUI.Name`; lookup by either name works.
- On macOS `AAQuotaInfoResponse` derives from `AAResponse`; Darling's derives from `NSObject`.

No Apple private headers, disassembly, decompilation, or class dumps were consulted.
No ivars, methods, properties, or protocols beyond forwarding are declared; those of the real classes are unknown.
