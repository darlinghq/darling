# ScreenSharingKit Provenance

Clean-room implementation of `ScreenSharingKit.framework` (`/System/Library/PrivateFrameworks/ScreenSharingKit.framework`).

## Sources
- Symbol names, actor/protocol shapes, and ABI signatures derived solely from dynamic import tables (Rung 5 demand analysis).
- Swift Concurrency (`Actor`, `Clock`, `AsyncSequence`, `AsyncStream`), `Combine`, `Network`, `AppKit`, `QuartzCore`, `LocalAuthentication`, `UniformTypeIdentifiers`, and `FeatureFlags` integration follow public Apple/Swift documentation (Rung 3).
- No proprietary binaries, SDK headers, or `.swiftinterface` files were disassembled, decompiled, or copied.
- Inferred behaviors are marked with `GUESS:` comments in source files.
