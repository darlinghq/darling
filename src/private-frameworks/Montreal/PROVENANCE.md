# Montreal provenance

Clean-room forwarding stub for `Montreal.framework`. No disassembly, decompilation, class dump, or
machine code inside an Apple binary was read. Only symbol names, Mach-O metadata, and values from a
Darling guest probe were used.

## Sources

- Framework identity, dylib versions (`1.0.0` / `178.0.0`), the 199 exported symbols (0 Objective-C
  classes), the 10-entry dependency list, 22 static `CVNLP` client bindings (a lower bound only;
  static bind tables omit `dlopen`/`dlsym`/`objc_msgSend`/`NSClassFromString`), and 74 omitted
  static imports (71 `Espresso`, 3 `libsystem_trace.dylib`): Mach-O metadata (Rung 5).
- All 117 `CFStringRef` / `NSString * const` values: verbatim output from a Darling guest probe
  (Rung 4), not run directly on a bare macOS host. Non-obvious verbatim values include
  `kMRLNeuralNetworkOptionModelTypeKey` (`"kMRLNeuralNetworkOptionModelTypeKey"`, retaining its
  leading `k`), `kMRLNeuralNetworkModelTypeE5RT` (`"EspressoE5RT"`),
  `kMRLNeuralNetworkModelTypeEspressoModel` (`"Espresso"`), and `MRLNeuralNetworkErrorDomain`
  (`"com.apple.MRLNeuralNetwork"`).
- Build component (`COMPONENT_gui_stubs`) and CI manifest (`deps: []`): repository convention
  (Rung 6).

## Guesses and risks

- Bundle version `A` and 64-bit-only targeting (`DARLING_LIB_64BIT_ONLY TRUE`) are `GUESS`.
- Omission of `Accelerate`, `Espresso`, `Foundation`, `Metal`, `MetalPerformanceShaders`,
  `libMobileGestalt.dylib`, `libc++.1.dylib`, `libobjc.A.dylib`, and `libsystem_trace.dylib` is
  `GUESS` (only `libSystem.B.dylib` and `CoreFoundation.framework` are needed for the 117
  toll-free-bridged `CFSTR(...)` constants and stub diagnostics).
- All 82 unprobed exports are classified as C function stubs as `GUESS` by elimination (not
  probed). Their parameter lists, return types, calling conventions, and ABI structs are unknown.
- Each stub saves `errno`, writes a diagnostic line to `stderr` with `fflush(stderr)`, restores
  `errno`, and returns `NULL`/`0` (`GUESS`).
- **Status-code risk:** returning `0` for status- or error-code-returning APIs may be interpreted
  by callers as success, causing them to read uninitialized out-parameters or proceed on missing
  state.
