# CoreSDB provenance

Clean-room minimal forwarding stub for `CoreSDB.framework` (run `20261225-2235-coresdb-2b3c`).
No disassembly, decompilation, private headers, or machine code were read.

## Sources

- Export surface (213 symbols, 0 ObjC classes): Rung 5, exported symbol names only.
- Linked libraries: this stub's source uses `libSystem` (C library) and `CoreFoundation` (the
  class of constant strings).
- Exact string constant values (`kCSDBRecordErrorDomain = "CSDBRecord"`,
  `kCSDBRecordSQLiteErrorDomain = "CSDBRecordSQLite"`) and presence of the 3 method-table
  globals (`CSDBDataMethods`, `CSDBIntegerMethods`, `CSDBStringMethods`):
  Rung 4 probe `06b`, executed in a Darling guest (not on a bare macOS host).

## Guesses and placeholders

- Bundle version `A` is `GUESS`. Versions `1.0.0` / `1.0.0` are Darling's default, not a claim
  about Apple's version.
- Internal field layouts, sizes, alignments, and callback signatures of `CSDBDataMethods`,
  `CSDBIntegerMethods`, and `CSDBStringMethods` are unknown. All 3 are exported as
  zero-initialized placeholder structs (`GUESS`). Do not dereference their fields.
- Parameter lists, return types, and behaviors of all 208 C functions are unknown (none were
  probed in probe `06b`). All 208 are pure-C stubs that save and restore `errno`, log a short
  diagnostic to `stderr` while ignoring write errors, ignore caller arguments, and return
  `NULL` (`0` in the return register, `GUESS`).
