# Provenance: `libnfshared.dylib` Forwarding Stub

This stub is a clean-room forwarding implementation of `libnfshared.dylib` for
Darling. No disassembly, decompilation, class dumps, or restricted Apple source
material was consulted.

## Sources

- **Mach-O interface metadata**: The 153 exported symbol names (31 Objective-C
  classes, 31 metaclasses, 2 constants, and 89 C function symbols), the
  `LC_ID_DYLIB` install-name suffix `"/libnfshared.dylib"` and versions
  `1.0.0`/`1.0.0`, the dependency list, and the 18 static client bindings from
  `NearField` were obtained from dyld export-trie, load-command, and bind-table
  metadata.
- **Darling guest runtime probe**: The Objective-C superclass hierarchy
  (`NFCTKPollConfig` and `NFCoreNFCPollConfig` inheriting from
  `NFReaderSessionPollConfig`, and the remaining 29 classes inheriting from
  `NSObject`), the `NFReaderPurposeStringKey` string value
  (`"NFCReaderUsageDescription"`), the `kNFLOG_DISPATCH_SPECIFIC_KEY` probe
  status (non-Objective-C/unreadable), and observed LP64 `instanceSize` values
  were collected in a Darling guest run, not on bare macOS.

## Design Notes and `GUESS` Items

- Observed LP64 `instanceSize` values are recorded only as probe observations
  and are not mimicked; all 31 stub classes declare 0 ivars and use Manual
  Reference Counting (MRC) superclass-first forwarding through
  `<darling-stub-forwarding.h>`.
- `kNFLOG_DISPATCH_SPECIFIC_KEY` is exported as a zero-initialized `NULL`
  placeholder (`GUESS`); its true runtime type and value are unknown.
- Signatures, parameter lists, return types, and behaviors of all 89 C function
  stubs are unknown (`GUESS`). Each logs its call to `stderr`, preserves
  `errno`, and returns `NULL`/`0`.
- Only the 4 core dependencies (`libSystem.B.dylib`, `libobjc.A.dylib`,
  `Foundation.framework`, `CoreFoundation.framework`) are linked. Non-core
  dependencies (`CoreAnalytics`, `IOKit`, `Security`, `libMobileGestalt.dylib`)
  and `libsystem_trace.dylib` are omitted (`GUESS`: internal `os_log` /
  `os_activity` usage). Zero `os_log` or `os_activity` calls are present.
