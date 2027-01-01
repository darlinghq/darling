# Montreal provenance

Clean-room forwarding stub for `Montreal.framework`. No disassembly, decompilation, class dump, or
machine code inside an Apple binary was read. Only exported symbol names and values
from a Darling guest probe were used.

## Sources

- The 199 exported symbols (0 Objective-C classes): exported symbol names only (Rung 5).
- Linked libraries: this stub's source uses `libSystem` (C library, for the diagnostics) and
  `CoreFoundation` (the class of the 117 `CFSTR(...)` constants).
- All 117 `CFStringRef` / `NSString * const` values: verbatim output from a Darling guest probe
  (Rung 4), not run directly on a bare macOS host. Non-obvious verbatim values include
  `kMRLNeuralNetworkOptionModelTypeKey` (`"kMRLNeuralNetworkOptionModelTypeKey"`, retaining its
  leading `k`), `kMRLNeuralNetworkModelTypeE5RT` (`"EspressoE5RT"`),
  `kMRLNeuralNetworkModelTypeEspressoModel` (`"Espresso"`), and `MRLNeuralNetworkErrorDomain`
  (`"com.apple.MRLNeuralNetwork"`).
- Build component (`COMPONENT_gui_stubs`) and CI manifest (`deps: []`): repository convention
  (Rung 6).

## Guesses and risks

- Versions `1.0.0` / `1.0.0` are Darling's default, not a claim about Apple's version (`GUESS`).
- Bundle version `A` and 64-bit-only targeting (`DARLING_LIB_64BIT_ONLY TRUE`) are `GUESS`.
- All 82 unprobed exports are classified as C function stubs as `GUESS` by elimination (not
  probed). Their parameter lists, return types, calling conventions, and ABI structs are unknown.
- Each stub saves `errno`, writes a diagnostic line to `stderr` with `fflush(stderr)`, restores
  `errno`, and returns `NULL`/`0` (`GUESS`).
- **Status-code risk:** returning `0` for status- or error-code-returning APIs may be interpreted
  by callers as success, causing them to read uninitialized out-parameters or proceed on missing
  state.
