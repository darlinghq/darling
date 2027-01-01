# Provenance: `libnfshared.dylib` Forwarding Stub

This stub is a clean-room forwarding implementation of `libnfshared.dylib` for
Darling. No disassembly, decompilation, class dumps, or restricted Apple source
material was consulted.

## Sources

- **Exported symbol names only**: The 153 names (31 Objective-C classes, 31
  metaclasses, 2 constants, and 89 C function symbols).
- **Own code**: The linked libraries, from what this stub's source uses:
  `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`,
  `NSString`, `NSInvocation`) and `CoreFoundation` (the class of constant
  strings).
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
- Versions `1.0.0`/`1.0.0` are Darling's default, not a claim about Apple's
  version (`GUESS`).
