# IMCore.framework provenance

The names come from the import records of the Photos app, checked against `IMCore.tbd` of the macOS SDK in
Xcode. No Apple header or binary was read for the methods, types or values, and nothing was observed on macOS.

Everything here is a stub. There is no message daemon in Darling: there is no account, no connection and no sent
message, and the notifications are never posted.

| Fact | Status |
|---|---|
| The three constant names and six class names | imported by Photos; all nine are listed in the SDK `.tbd` |
| Install name and version `A` | from the path Photos imports and the install name in the SDK `.tbd` |
| 64-bit only | the targets of the SDK `.tbd` (x86_64, arm64, arm64e) |
| Constants are `NSString` objects whose text is their own name | GUESS |
| The classes derive from `NSObject` | GUESS |
| Methods of the classes | unknown; every message that `NSObject` does not have is logged and answers nil, NO or 0 |
| Other names of the framework | missing |
| Dylib versions `1.0.0` | Darling's default; the SDK `.tbd` has current version 800, a known difference |
| Re-exports | the SDK `.tbd` re-exports InstantMessage and IMFoundation; this library does not. Photos imports its IMFoundation names from IMFoundation itself |
