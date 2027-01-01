# BookFoundation Provenance

Clean-room implementation of `BookFoundation.framework` (`/System/Library/PrivateFrameworks/BookFoundation.framework`).

## Sources
- Symbol names and ABI signatures derived solely from dynamic import tables (Rung 5 demand analysis).
- Objective-C/Swift interop conventions (`NS_TYPED_EXTENSIBLE_ENUM`, `_ObjectiveCBridgeable`, `FeatureFlagsKey`) follow public Swift and Foundation documentation (Rung 3).
- No proprietary binaries, SDK headers, or `.swiftinterface` files were disassembled, decompiled, or copied.
- Inferred behaviors are marked with `GUESS:` comments in source files.
