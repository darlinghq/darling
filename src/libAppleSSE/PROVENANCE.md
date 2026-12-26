# libAppleSSE.dylib Clean-Room Provenance

Minimal Darling stub implementation (`compatibility_version 1.0.0`, `current_version 1.0.0`, sole runtime dependency `libSystem.B.dylib`, no `libc++`). Provides link/load compatibility and fail-safe no-op behaviour only, not macOS Secure Element semantics.

| Fact | Rung | Source |
|---|---|---|
| Library name, `LC_ID_DYLIB` `1.0.0`/`1.0.0` | Rung 5 | Export trie / load command metadata |
| 50 exported function symbol names (16 `_SSE*`, 2 `__sse*`, 32 Itanium-mangled overloads) | Rung 5 | Export trie (names only) |
| `__Z35SSESetEffacementNotificationHandlerU13block_pointerFv19SSEEffacementReasonE` bound by Notes (`PassKitCore.framework`) | Rung 5 | dyld bind table |
| Parameter types of the 32 overloaded exports | Rung 5 | Itanium C++ name mangling (`llvm-cxxfilt` / `c++filt`) |
| Return types (`int`), return values (`0` query/version/flags/handlers, `-1` operational), enum widths, plain-C parameter lists | GUESS | Unknown at Rung 5; documented in specification |
| Out-pointer zeroing (`NULL`/`0`), non-invocation of notification blocks, single-line `stderr` diagnostic | Rung 6 | Minimal stub safety contract |
