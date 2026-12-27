# Provenance: `src/desktop-integration/darlinghost/`

All files here are Darling-authored and GPL-3.0-only. The rules and accepted licences of
`src/startup/mldr/macos/PROVENANCE.md` apply. No Apple source, binary or disassembly was used or copied.

| Part | Basis |
|---|---|
| `include/`, `client/`, `provider/dh_provider.c`, `provider/dh_run.c`, `tools/`, `tests/` | Written for this port from public SDK headers (`<mach/*.h>`, dispatch, spawn) and our own tests on macOS 26.1 arm64 |
| `provider/dh_bootstrap_raw.c` | The bootstrap request layout recorded in `src/startup/mldr/macos/PROVENANCE.md`: bytes that public API calls sent to a port we served, checked by the machsrv tests |
| Use of `machsrv` and the private libSystem | Darling code from `src/startup/mldr/macos/`, linked or called, not copied |

Facts found by our own tests, not taken from documentation:

- Fields 5 and 7 of the audit token in a received message's trailer are the sender's pid and pidversion. The provider,
  `dh-run` and the client rely on this, and the identity cases in `tests/` check it.
- When a send times out, the kernel hands the message's rights back in its header (the `pingfull` case).
- Under Rosetta 2, the port of an exited thread stays behind as a dead name until a later thread starts (`known-issues.md`).

Frameworks linked by the host tools: none beyond the host's libSystem, which includes libdispatch.
